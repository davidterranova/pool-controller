#include "log_history.h"

#include <ctime>
#include <memory>
#include <new>

#include <esp_heap_caps.h>
#include <esp_http_server.h>
#include <esp_random.h>

#include "esphome/components/logger/logger.h"
#include "esphome/core/hal.h"
#include "esphome/core/log.h"

namespace esphome::log_history {

using web_server_idf::AsyncWebServerRequest;

static const char *const TAG = "log_history";

// One chunk of the response, in internal RAM: a whole JSON line fits, and the
// buffer is never copied whole (it is up to hundreds of KB, in PSRAM).
static constexpr size_t CHUNK = 4096;
static_assert(CHUNK >= MAX_JSON_LINE, "a chunk must hold the biggest line");

// ------------------------------------------------------------------ handler

bool HistoryHandler::canHandle(AsyncWebServerRequest *request) const {
  if (request->method() != HTTP_GET)
    return false;
  char buf[AsyncWebServerRequest::URL_BUF_SIZE];
  const StringRef url = request->url_to(buf);
  return std::string_view(url.c_str(), url.size()) == "/log/history";
}

void HistoryHandler::handleRequest(AsyncWebServerRequest *request) { this->parent_->serve_(request); }

// ---------------------------------------------------------------- lifecycle

void LogHistory::setup() {
  if (logger::global_logger == nullptr) {
    ESP_LOGE(TAG, "No logger: the log history is off");
    this->mark_failed();
    return;
  }
  // PSRAM only: 512 KB won't fit the internal heap, and taking it from there
  // would starve the controller. A board whose PSRAM didn't start (the
  // psram: component logs it) keeps no history.
  this->storage_ = static_cast<uint8_t *>(heap_caps_malloc(this->max_size_, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
  if (this->storage_ == nullptr) {
    ESP_LOGE(TAG, "No PSRAM for %u bytes: the log history is off (the page shows the live log only)",
             static_cast<unsigned>(this->max_size_));
    this->mark_failed();
    return;
  }
  // Each boot numbers its lines from another base (below 2^30, so a seq never wraps): a page holding a seq
  // from before a restart then gets the whole history rather than a wrong slice of it.
  const uint32_t seq_base = esp_random() & 0x3FFFFFFFu;
  this->ring_ = new Ring(this->storage_, this->max_size_, this->max_age_ms_, seq_base);  // NOLINT(cppcoreguidelines-owning-memory)
  logger::global_logger->add_log_callback(this, &LogHistory::on_log_);
  web_server_base::global_web_server_base->add_handler(&this->handler_);
}

void LogHistory::dump_config() {
  ESP_LOGCONFIG(TAG,
                "Log history:\n"
                "  Keeps: %u min, at most %u KB in PSRAM%s",
                static_cast<unsigned>(this->max_age_ms_ / 60000), static_cast<unsigned>(this->max_size_ / 1024),
                this->is_failed() ? "\n  OFF: PSRAM not available" : "");
}

void LogHistory::on_log_(void *self, uint8_t level, const char *, const char *message, size_t message_len) {
  auto *me = static_cast<LogHistory *>(self);
  const uint32_t up = millis();  // the number web_server sends as the live line's event id
  const uint32_t utc = utc_or_unset(static_cast<int64_t>(::time(nullptr)));
  LockGuard guard(me->mutex_);
  me->ring_->push(up, utc, level, message, message_len);
}

// ------------------------------------------------------------------ the route

void LogHistory::serve_(AsyncWebServerRequest *request) {
  httpd_req_t *req = *request;
  const uint32_t after = parse_after(request->arg("after"));
  std::unique_ptr<char[]> chunk(new (std::nothrow) char[CHUNK]);
  if (!chunk) {
    request->send(503, "text/plain", "Out of memory");
    return;
  }
  Ring::Cursor cursor;
  {
    LockGuard guard(this->mutex_);
    this->ring_->expire(millis());
    cursor = this->ring_->after(after);
  }
  httpd_resp_set_type(req, "application/x-ndjson");
  httpd_resp_set_hdr(req, "Cache-Control", "no-store");
  // The lock is held for one chunk's copy at a time, never while sending: the
  // logger's callers (any task) wait at most that long, and lines logged
  // meanwhile are simply the next ones (or, with `after=`, the next fetch's).
  size_t sent = 0;
  for (;;) {
    size_t n;
    {
      LockGuard guard(this->mutex_);
      n = this->ring_->read(cursor, chunk.get(), CHUNK);
    }
    if (n == 0)
      break;
    sent += n;
    if (httpd_resp_send_chunk(req, chunk.get(), n) != ESP_OK) {
      ESP_LOGD(TAG, "History cut short: the client went away after %u bytes", static_cast<unsigned>(sent));
      return;  // httpd closes the socket
    }
  }
  httpd_resp_send_chunk(req, nullptr, 0);
  ESP_LOGD(TAG, "History sent: %u bytes after seq %u", static_cast<unsigned>(sent), static_cast<unsigned>(after));
}

}  // namespace esphome::log_history
