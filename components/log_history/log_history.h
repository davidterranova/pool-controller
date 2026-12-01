#pragma once
// See __init__.py: the last 24 h of logs in a flash partition, and GET /log/history.
// The records, the stage, the journal and the JSON lines are in log_history_core.h.

#include <atomic>
#include <memory>
#include <string>

#include <esp_partition.h>

#include "esphome/components/web_server_base/web_server_base.h"
#include "esphome/core/component.h"
#include "esphome/core/helpers.h"

#include "log_history_core.h"

namespace esphome::log_history {

class LogHistory;

/// The journal's flash: a data partition, written with esp_partition_*.
class PartitionFlash : public FlashDevice {
 public:
  explicit PartitionFlash(const esp_partition_t *partition) : partition_(partition) {}
  size_t size() const override { return this->partition_->size; }
  bool read(size_t offset, uint8_t *buf, size_t n) override;
  bool program(size_t offset, const uint8_t *buf, size_t n) override;
  bool erase_sector(size_t offset) override;

  // Timings of the flash work, in µs, noted by whoever holds LogHistory's flush lock and reported by its loop().
  uint32_t programs{0}, erases{0}, max_program_us{0}, max_erase_us{0};

 protected:
  const esp_partition_t *partition_;
};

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
  void loop() override;
  void dump_config() override;
  /// Safe reboots and forced ones: what is staged goes to the flash first.
  void on_shutdown() override;

  void set_max_age(uint32_t ms) { this->max_age_ms_ = ms; }
  void set_partition(const std::string &name) { this->partition_name_ = name; }
  void set_flush_interval(uint32_t ms) { this->flush_interval_ms_ = ms; }

 protected:
  friend class HistoryHandler;

  /// The logger's callback: any task, with the logger's own locks held. It only copies the line into the stage,
  /// under a lock held for that copy: never any flash work, never a log message.
  static void on_log_(void *self, uint8_t level, const char *tag, const char *message, size_t message_len);

  /// Programs what is staged (and erases ahead when due). The main loop, the HTTP task and the shutdown call it, one
  /// at a time. Flash work is timed here and reported by loop(): nothing in the flash path logs.
  void flush_();
  void report_();

  /// The HTTP task: flushes, then streams the history in chunks.
  void serve_(web_server_idf::AsyncWebServerRequest *request);

  HistoryHandler handler_{this};
  uint32_t max_age_ms_{24u * 3600 * 1000};
  uint32_t flush_interval_ms_{10 * 1000};
  std::string partition_name_{"loghist"};

  std::unique_ptr<PartitionFlash> flash_;
  std::unique_ptr<Journal> journal_;
  std::unique_ptr<Stage> stage_;
  uint8_t *stage_mem_{nullptr};

  Mutex stage_mutex_;  // the stage: the logger's callers (any task) and a flush's seal, held for a copy only
  Mutex flush_mutex_;  // the journal and the flash: a flush, an erase-ahead, a read. The logger's callback never takes it

  std::atomic<uint32_t> last_flush_{0};
  std::atomic<bool> want_flush_{false};
  std::atomic<bool> failed_{false};

  // What loop() has reported of the flash work so far (PartitionFlash's counters).
  uint32_t reported_programs_{0}, reported_erases_{0};
  bool failure_reported_{false};
};

}  // namespace esphome::log_history
