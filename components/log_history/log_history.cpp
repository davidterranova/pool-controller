#include "log_history.h"

#include <algorithm>
#include <ctime>
#include <memory>
#include <new>

#include <esp_heap_caps.h>
#include <esp_http_server.h>
#include <esp_timer.h>

#include "esphome/components/logger/logger.h"
#include "esphome/core/hal.h"
#include "esphome/core/log.h"

namespace esphome::log_history {

using web_server_idf::AsyncWebServerRequest;

static const char *const TAG = "log_history";

// One chunk of the response, in internal RAM: a whole JSON line fits, and the history (hundreds of KB, in flash) is
// never copied whole.
static constexpr size_t CHUNK = 4096;
static_assert(CHUNK >= MAX_JSON_LINE, "a chunk must hold the biggest line");

// The stage: two buffers of this size, in PSRAM when the board has it. A flush is due once 4 KB are staged (or every
// flush_interval); lines arriving while a flush runs go to the other buffer, and are dropped only if that one fills
// too.
static constexpr size_t STAGE_CAP = 8192;
static constexpr size_t FLUSH_AT = 4096;

// The partition must hold a ring worth the name.
static constexpr size_t MIN_SECTORS = 8;

// A custom data subtype of ESP-IDF's, which no other component uses: see the partition table (partitions-s3.csv).
static constexpr esp_partition_subtype_t LOGHIST_SUBTYPE = static_cast<esp_partition_subtype_t>(0x40);

// ----------------------------------------------------------------- the flash

static uint32_t elapsed_us(int64_t since) { return static_cast<uint32_t>(esp_timer_get_time() - since); }

bool PartitionFlash::read(size_t offset, uint8_t *buf, size_t n) {
  return esp_partition_read(this->partition_, offset, buf, n) == ESP_OK;
}

bool PartitionFlash::program(size_t offset, const uint8_t *buf, size_t n) {
  const int64_t start = esp_timer_get_time();
  const bool ok = esp_partition_write(this->partition_, offset, buf, n) == ESP_OK;
  this->programs++;
  this->max_program_us = std::max(this->max_program_us, elapsed_us(start));
  return ok;
}

bool PartitionFlash::erase_sector(size_t offset) {
  const int64_t start = esp_timer_get_time();
  const bool ok = esp_partition_erase_range(this->partition_, offset, SECTOR) == ESP_OK;
  this->erases++;
  this->max_erase_us = std::max(this->max_erase_us, elapsed_us(start));
  return ok;
}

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
  const esp_partition_t *partition =
      esp_partition_find_first(ESP_PARTITION_TYPE_DATA, LOGHIST_SUBTYPE, this->partition_name_.c_str());
  if (partition == nullptr || partition->size / SECTOR < MIN_SECTORS) {
    ESP_LOGE(TAG,
             "No '%s' partition (data, subtype 0x40, at least %u KB): the log history is off (the page shows the live "
             "log only). It needs the S3's partition table, flashed over USB",
             this->partition_name_.c_str(), static_cast<unsigned>(MIN_SECTORS * SECTOR / 1024));
    this->mark_failed();
    return;
  }
  this->flash_ = std::make_unique<PartitionFlash>(partition);
  this->journal_ = std::make_unique<Journal>(*this->flash_);
  if (!this->journal_->recover()) {
    ESP_LOGE(TAG, "The '%s' partition can't be read or erased: the log history is off", this->partition_name_.c_str());
    this->mark_failed();
    return;
  }
  // PSRAM for the stage when there is some, else internal RAM.
  this->stage_mem_ = static_cast<uint8_t *>(heap_caps_malloc(2 * STAGE_CAP, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
  if (this->stage_mem_ == nullptr)
    this->stage_mem_ = static_cast<uint8_t *>(heap_caps_malloc(2 * STAGE_CAP, MALLOC_CAP_8BIT));
  if (this->stage_mem_ == nullptr) {
    ESP_LOGE(TAG, "No memory for the log history's stage: it is off");
    this->mark_failed();
    return;
  }
  this->stage_ = std::make_unique<Stage>(this->stage_mem_, this->stage_mem_ + STAGE_CAP, STAGE_CAP,
                                         this->journal_->next_seq(), this->journal_->boot());
  this->last_flush_ = millis();
  logger::global_logger->add_log_callback(this, &LogHistory::on_log_);
  web_server_base::global_web_server_base->add_handler(&this->handler_);
  // Recorded in the history itself, as the boot's first line: how much the partition holds.
  ESP_LOGI(TAG, "Boot %u: %u of %u sectors of the history partition hold lines, the newest is #%u; keeps %u h",
           static_cast<unsigned>(this->journal_->boot()), static_cast<unsigned>(this->journal_->sectors_in_use()),
           static_cast<unsigned>(this->journal_->sectors()), static_cast<unsigned>(this->journal_->last_seq()),
           static_cast<unsigned>(this->max_age_ms_ / 3600000));
}

void LogHistory::dump_config() {
  ESP_LOGCONFIG(TAG,
                "Log history:\n"
                "  Keeps: %u h, in the '%s' partition%s\n"
                "  Flushes: every %u s, or when %u bytes are staged",
                static_cast<unsigned>(this->max_age_ms_ / 3600000), this->partition_name_.c_str(),
                this->is_failed() ? " (OFF: no partition)" : "", static_cast<unsigned>(this->flush_interval_ms_ / 1000),
                static_cast<unsigned>(FLUSH_AT));
}

void LogHistory::loop() {
  if (this->stage_ == nullptr)
    return;
  if (!this->want_flush_.exchange(false) && millis() - this->last_flush_.load() < this->flush_interval_ms_)
    return;
  this->flush_();
  this->report_();
}

void LogHistory::on_shutdown() {
  if (this->journal_ != nullptr)
    this->flush_();
}

void LogHistory::on_log_(void *self, uint8_t level, const char *, const char *message, size_t message_len) {
  auto *me = static_cast<LogHistory *>(self);
  if (me->failed_.load(std::memory_order_relaxed))
    return;
  const uint32_t up = millis();  // the number web_server sends as the live line's event id
  const uint32_t utc = utc_or_unset(static_cast<int64_t>(::time(nullptr)));
  bool flush_due;
  {
    LockGuard guard(me->stage_mutex_);
    me->stage_->push(up, utc, level, message, message_len);
    flush_due = me->stage_->staged() >= FLUSH_AT;
  }
  if (flush_due)
    me->want_flush_.store(true);  // loop() flushes: never from here
}

// ------------------------------------------------------------- the flash path
// Nothing from here to the end of flush_() logs: a log message would come back into on_log_().

void LogHistory::flush_() {
  LockGuard flush_guard(this->flush_mutex_);
  this->last_flush_.store(millis());
  size_t n;
  const uint8_t *batch;
  {
    LockGuard guard(this->stage_mutex_);
    batch = this->stage_->seal(n);
  }
  if (this->journal_->failed()) {
    this->failed_.store(true);
    return;  // what was staged is dropped: the flash is no longer written
  }
  if (n > 0 && !this->journal_->append(batch, n)) {
    this->failed_.store(true);
    return;
  }
  this->journal_->prepare();  // erase ahead, so that a later flush needn't
  if (this->journal_->failed())
    this->failed_.store(true);
}

/// What the flash path noted, logged now that no lock is held: failures, dropped lines, and the stalls (DEBUG).
void LogHistory::report_() {
  uint32_t programs, erases, max_program_us, max_erase_us, dropped;
  {
    LockGuard guard(this->flush_mutex_);
    programs = this->flash_->programs;
    erases = this->flash_->erases;
    max_program_us = this->flash_->max_program_us;
    max_erase_us = this->flash_->max_erase_us;
  }
  {
    LockGuard guard(this->stage_mutex_);
    dropped = this->stage_->take_dropped();
  }
  if (this->failed_.load() && !this->failure_reported_) {
    this->failure_reported_ = true;
    ESP_LOGE(TAG, "The history partition failed on a write or an erase: no more lines are kept until a restart");
  }
  if (dropped > 0)
    ESP_LOGW(TAG, "%u lines not kept: they came faster than the flash took them", static_cast<unsigned>(dropped));
  if (programs != this->reported_programs_ || erases != this->reported_erases_) {
    ESP_LOGD(TAG, "Flash: %u writes (longest %u us), %u erases (longest %u us)", static_cast<unsigned>(programs),
             static_cast<unsigned>(max_program_us), static_cast<unsigned>(erases), static_cast<unsigned>(max_erase_us));
    this->reported_programs_ = programs;
    this->reported_erases_ = erases;
  }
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
  if (!this->failed_.load())
    this->flush_();  // the lines of the last seconds are in the history too
  // The retention: lines logged before this are left out (none while the clock isn't set).
  const uint32_t now_utc = utc_or_unset(static_cast<int64_t>(::time(nullptr)));
  const uint32_t max_age_s = this->max_age_ms_ / 1000;
  const uint32_t cutoff = now_utc > max_age_s ? now_utc - max_age_s : 0;
  uint32_t last;
  {
    LockGuard guard(this->flush_mutex_);
    last = this->journal_->clamp_after(after);
  }
  httpd_resp_set_type(req, "application/x-ndjson");
  httpd_resp_set_hdr(req, "Cache-Control", "no-store");
  // The lock is held for one chunk's read at a time, never while sending: a flush (any task) waits at most that
  // long, and lines logged meanwhile are simply the next fetch's.
  size_t sent = 0;
  for (;;) {
    size_t n;
    {
      LockGuard guard(this->flush_mutex_);
      n = this->journal_->read(last, cutoff, chunk.get(), CHUNK);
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
