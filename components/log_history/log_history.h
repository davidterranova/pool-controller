#pragma once
// See __init__.py: the last hour of logs in PSRAM, and GET /log/history.
// The ring buffer and the JSON lines are in log_history_core.h.

#include "esphome/components/web_server_base/web_server_base.h"
#include "esphome/core/component.h"
#include "esphome/core/helpers.h"

#include "log_history_core.h"

namespace esphome::log_history {

class LogHistory;

/// GET /log/history. Added to web_server_base after page_login's gate, which
/// has already refused a request without a session when a password is set.
class HistoryHandler : public web_server_idf::AsyncWebHandler {
 public:
  explicit HistoryHandler(LogHistory *parent) : parent_(parent) {}
  bool canHandle(web_server_idf::AsyncWebServerRequest *request) const override;
  void handleRequest(web_server_idf::AsyncWebServerRequest *request) override;

 protected:
  LogHistory *parent_;
};

class LogHistory : public Component {
 public:
  // After page_login (WIFI), before web_server starts listening (WIFI - 1).
  float get_setup_priority() const override { return setup_priority::WIFI - 0.5f; }
  void setup() override;
  void dump_config() override;

  void set_max_age(uint32_t ms) { this->max_age_ms_ = ms; }
  void set_max_size(size_t bytes) { this->max_size_ = bytes; }

 protected:
  friend class HistoryHandler;

  /// The logger's callback: any task, with the logger's own locks held, so it
  /// takes only mutex_ and never logs.
  static void on_log_(void *self, uint8_t level, const char *tag, const char *message, size_t message_len);

  /// The HTTP task: the history, in chunks.
  void serve_(web_server_idf::AsyncWebServerRequest *request);

  HistoryHandler handler_{this};
  uint32_t max_age_ms_{3600 * 1000};
  size_t max_size_{512 * 1024};
  uint8_t *storage_{nullptr};
  Ring *ring_{nullptr};
  Mutex mutex_;  // guards ring_: the logger's callers (any task) push, the HTTP task reads
};

}  // namespace esphome::log_history
