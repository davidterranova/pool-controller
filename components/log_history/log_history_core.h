#pragma once
// The log history's logic, with no ESPHome or ESP-IDF dependency so that
// tools/tests/log_history_test.cpp runs it on the host against an in-memory
// flash: the records, a RAM stage that batches them, and the journal that
// keeps them in a flash partition and streams them back as JSON lines.
//
// Layout of the partition (3.5 MB on the S3, 896 sectors of 4 KB), a ring of
// sectors written in order, one sector at a time:
//
//   - a sector holds whole records, back to back from its start, never one
//     across two sectors; what is left at its end stays erased (0xFF);
//   - a record is HEADER (24 bytes), the line, then a CRC-32 of both:
//       u16 magic 0x474C ("LG")   u8 level   u8 0   u16 length   u16 0
//       u32 seq   u32 boot   u32 up (ms)   u32 utc (s, 0 = unknown)
//   - seq counts up by 1 from the first line ever kept, across restarts;
//     boot counts the starts of the controller that kept a line;
//   - the oldest sector is erased when the writer needs the next one, so the
//     partition always holds the newest ~3.5 MB. Flash is erased only here
//     (and a sector that is already blank is not erased at all).
//
// Nothing is thread-safe: log_history.h puts a lock round each piece.
//
// Power cuts. A record is programmed after the one before it, in one call per
// run that fits a sector, so a cut leaves whole records and at most one torn
// one at the end of the newest sector. The torn bytes can't be programmed
// over, so the next boot finishes that sector (it stays as it is) and starts
// the next. What was staged in RAM and not yet programmed is lost: at most
// one batch (the component flushes every ~10 s, when 4 KB are staged, when
// a page asks for the history, and at a safe shutdown).
//
// Wear. NOR flash takes ~100,000 erase cycles per sector. Each pass over the
// ring erases every sector once, so a sector's erases per year are
//   bytes logged per year / ring size (3.5 MB)
// and its life in years, 100,000 / that. A line takes ~28 bytes of record
// plus its text (~90 bytes on average at INFO): ~120 bytes. At
//   1 line/min   : 63 MB/year   = 17 passes/year       -> 5,800 years
//   10 lines/min : 631 MB/year  = 172 passes/year      -> 580 years
//   100 lines/min: 6.3 GB/year = 1,720 passes/year    -> 58 years
//   1,000 lines/min (a debug storm, all year) = 5.8 years
// The controller logs a few lines an hour at INFO, so the ring holds weeks,
// and 24 h is the retention the page asks for, not the ring's wear limit.
// Programming appends to a page without erasing (the bytes are still
// erased), so a flush costs no erase: only the writer's advance to a new sector does.

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace esphome::log_history {

/// Flash is erased by sectors of this size.
static constexpr size_t SECTOR = 4096;

/// A line longer than this is cut. The live log (web_server's `log` event)
/// cuts at 512 too, so the two carry the same text.
static constexpr size_t MAX_LINE = 512;

static constexpr size_t HEADER = 24;
static constexpr size_t TRAILER = 4;
static constexpr uint16_t MAGIC = 0x474C;

/// The most one JSON line takes: its fixed part, then MAX_LINE bytes each
/// escaped as \u00xx at worst. A reader's chunk buffer is at least this big.
static constexpr size_t MAX_JSON_LINE = 112 + MAX_LINE * 6 + 3;

/// Before this (1 Jan 2020, in UTC seconds) the clock has not been set: an
/// unsynchronised ESP32 counts from 1970, so its time() is a few seconds.
static constexpr int64_t CLOCK_SET_AFTER = 1577836800;

/// A line's UTC time as the history keeps it: seconds, or 0 while the clock is not set.
inline uint32_t utc_or_unset(int64_t now_s) {
  return now_s > CLOCK_SET_AFTER && now_s <= UINT32_MAX ? static_cast<uint32_t>(now_s) : 0;
}

/// The `after` of GET /log/history?after=N: the digits of N, else 0 (the
/// whole history). A number past 32 bits can't be a seq the device issued.
inline uint32_t parse_after(const std::string &value) {
  if (value.empty() || value.size() > 10)
    return 0;
  uint64_t n = 0;
  for (char c : value) {
    if (c < '0' || c > '9')
      return 0;
    n = n * 10 + static_cast<uint64_t>(c - '0');
  }
  return n > UINT32_MAX ? 0 : static_cast<uint32_t>(n);
}

/// How many bytes of `line` a cut at `len` keeps without splitting a UTF-8
/// character (the first byte dropped must start one).
inline size_t utf8_cut(const char *line, size_t total, size_t len) {
  if (len >= total)
    return total;
  while (len > 0 && (static_cast<uint8_t>(line[len]) & 0xC0) == 0x80)
    len--;
  return len;
}

/// CRC-32 (the zlib one), a nibble at a time: small, and the speed doesn't matter here.
inline uint32_t crc32(const uint8_t *data, size_t n, uint32_t crc = 0) {
  static const uint32_t T[16] = {0x00000000, 0x1DB71064, 0x3B6E20C8, 0x26D930AC, 0x76DC4190, 0x6B6B51F4,
                                 0x4DB26158, 0x5005713C, 0xEDB88320, 0xF00F9344, 0xD6D6A3E8, 0xCBA1B58C,
                                 0x9B64C2B0, 0x86D3D2D4, 0xA00AE278, 0xBDBDF21C};
  crc = ~crc;
  for (size_t i = 0; i < n; i++) {
    crc ^= data[i];
    crc = (crc >> 4) ^ T[crc & 15];
    crc = (crc >> 4) ^ T[crc & 15];
  }
  return ~crc;
}

// ------------------------------------------------------------------ records

/// One kept line. `line` points into a buffer the owner keeps.
struct Record {
  uint32_t seq{0};
  uint32_t boot{0};
  uint32_t up{0};   // the controller's uptime in ms (millis(): a uint32 that wraps after 49 days)
  uint32_t utc{0};  // UTC seconds, 0 while the clock was not set
  uint8_t level{0};
  uint16_t len{0};
  const uint8_t *line{nullptr};
};

inline size_t encoded_size(size_t len) { return HEADER + len + TRAILER; }

inline void put32(uint8_t *p, uint32_t v) {
  for (int i = 0; i < 4; i++)
    p[i] = static_cast<uint8_t>(v >> (8 * i));
}
inline uint32_t get32(const uint8_t *p) {
  return static_cast<uint32_t>(p[0]) | static_cast<uint32_t>(p[1]) << 8 | static_cast<uint32_t>(p[2]) << 16 |
         static_cast<uint32_t>(p[3]) << 24;
}
inline uint16_t get16(const uint8_t *p) { return static_cast<uint16_t>(p[0] | p[1] << 8); }

/// Writes `r` (its line cut to MAX_LINE by the caller) as header, line, CRC at `out`; returns its size.
inline size_t encode(const Record &r, uint8_t *out) {
  out[0] = MAGIC & 0xFF;
  out[1] = MAGIC >> 8;
  out[2] = r.level;
  out[3] = 0;
  out[4] = static_cast<uint8_t>(r.len);
  out[5] = static_cast<uint8_t>(r.len >> 8);
  out[6] = out[7] = 0;
  put32(out + 8, r.seq);
  put32(out + 12, r.boot);
  put32(out + 16, r.up);
  put32(out + 20, r.utc);
  std::memcpy(out + HEADER, r.line, r.len);
  put32(out + HEADER + r.len, crc32(out, HEADER + r.len));
  return encoded_size(r.len);
}

/// The record that starts exactly at `buf[pos]`, if one does and its CRC holds.
inline bool record_at(const uint8_t *buf, size_t n, size_t pos, Record &r) {
  if (pos + HEADER + TRAILER > n || get16(buf + pos) != MAGIC)
    return false;
  const size_t len = get16(buf + pos + 4);
  if (len > MAX_LINE || pos + encoded_size(len) > n)
    return false;
  if (crc32(buf + pos, HEADER + len) != get32(buf + pos + HEADER + len))
    return false;
  r.level = buf[pos + 2];
  r.len = static_cast<uint16_t>(len);
  r.seq = get32(buf + pos + 8);
  r.boot = get32(buf + pos + 12);
  r.up = get32(buf + pos + 16);
  r.utc = get32(buf + pos + 20);
  r.line = buf + pos + HEADER;
  return true;
}

/// The next valid record from `pos` on in a sector's image, moving `pos` past it. A damaged record (a bad CRC, a
/// torn one) is skipped a byte at a time until the next magic that holds; false at the end of the valid ones.
inline bool next_record(const uint8_t *buf, size_t n, size_t &pos, Record &r) {
  while (pos + HEADER + TRAILER <= n) {
    if (record_at(buf, n, pos, r)) {
      pos += encoded_size(r.len);
      return true;
    }
    pos++;
  }
  return false;
}

/// Whether `buf[from..n)` is all erased.
inline bool blank(const uint8_t *buf, size_t from, size_t n) {
  for (size_t i = from; i < n; i++)
    if (buf[i] != 0xFF)
      return false;
  return true;
}

// --------------------------------------------------------------------- JSON
// {"seq":N,"boot":N,"up":N,"utc":N|null,"lvl":N,"line":"…"}\n, the line escaped.

/// Writes c's JSON form to `out` (nullptr: just measures it), returns its length.
inline size_t json_escape(char c, char *out) {
  const uint8_t u = static_cast<uint8_t>(c);
  const char *two = nullptr;
  switch (c) {
    case '"':
      two = "\\\"";
      break;
    case '\\':
      two = "\\\\";
      break;
    case '\n':
      two = "\\n";
      break;
    case '\r':
      two = "\\r";
      break;
    case '\t':
      two = "\\t";
      break;
    default:
      break;
  }
  if (two != nullptr) {
    if (out != nullptr)
      std::memcpy(out, two, 2);
    return 2;
  }
  if (u < 0x20) {
    if (out != nullptr) {
      static const char HEX[] = "0123456789abcdef";
      std::memcpy(out, "\\u00", 4);
      out[4] = HEX[u >> 4];
      out[5] = HEX[u & 15];
    }
    return 6;
  }
  if (out != nullptr)
    *out = c;
  return 1;
}

inline size_t json_fixed(const Record &r, char *out, size_t cap) {
  char utc[12];
  if (r.utc == 0)
    std::snprintf(utc, sizeof(utc), "null");
  else
    std::snprintf(utc, sizeof(utc), "%u", static_cast<unsigned>(r.utc));
  const int n = std::snprintf(out, cap, "{\"seq\":%u,\"boot\":%u,\"up\":%u,\"utc\":%s,\"lvl\":%u,\"line\":\"",
                              static_cast<unsigned>(r.seq), static_cast<unsigned>(r.boot), static_cast<unsigned>(r.up),
                              utc, static_cast<unsigned>(r.level));
  return static_cast<size_t>(n);
}

inline size_t json_size(const Record &r) {
  char fixed[112];
  size_t n = json_fixed(r, fixed, sizeof(fixed));
  for (size_t i = 0; i < r.len; i++)
    n += json_escape(static_cast<char>(r.line[i]), nullptr);
  return n + 3;  // the closing "}\n
}

inline size_t json_write(const Record &r, char *out) {
  size_t n = json_fixed(r, out, 112);
  for (size_t i = 0; i < r.len; i++)
    n += json_escape(static_cast<char>(r.line[i]), out + n);
  out[n++] = '"';
  out[n++] = '}';
  out[n++] = '\n';
  return n;
}

// -------------------------------------------------------------------- stage

/// The lines waiting for the next flush, already encoded: two buffers, so the logger's callers keep filling one
/// while the other is programmed. Assigns each line its seq and the boot's number.
class Stage {
 public:
  /// `a` and `b` are two blocks of `cap` bytes each; the first line is `first_seq`.
  Stage(uint8_t *a, uint8_t *b, size_t cap, uint32_t first_seq, uint32_t boot)
      : bufs_{a, b}, cap_(cap), next_seq_(first_seq), boot_(boot) {}

  /// Stages a line (cut to MAX_LINE). False, and the line is dropped (and counted), when the buffer is full.
  bool push(uint32_t up_ms, uint32_t utc_s, uint8_t level, const char *line, size_t len) {
    size_t keep = len < MAX_LINE ? len : MAX_LINE;
    keep = utf8_cut(line, len, keep);
    if (used_[active_] + encoded_size(keep) > cap_) {
      dropped_++;
      return false;
    }
    Record r;
    r.seq = next_seq_;
    r.boot = boot_;
    r.up = up_ms;
    r.utc = utc_s;
    r.level = level;
    r.len = static_cast<uint16_t>(keep);
    r.line = reinterpret_cast<const uint8_t *>(line);
    used_[active_] += encode(r, bufs_[active_] + used_[active_]);
    next_seq_++;
    return true;
  }

  size_t staged() const { return used_[active_]; }
  /// Lines dropped for want of room since the last call, which clears the count.
  uint32_t take_dropped() {
    const uint32_t d = dropped_;
    dropped_ = 0;
    return d;
  }

  /// Hands over what is staged and switches to the other buffer: valid until the next seal(), which the caller
  /// calls only once the first one's content is programmed.
  const uint8_t *seal(size_t &n) {
    const uint8_t *p = bufs_[active_];
    n = used_[active_];
    active_ ^= 1;
    used_[active_] = 0;
    return p;
  }

 private:
  uint8_t *bufs_[2];
  size_t cap_;
  size_t used_[2]{0, 0};
  int active_{0};
  uint32_t next_seq_;
  uint32_t boot_;
  uint32_t dropped_{0};
};

// ------------------------------------------------------------------ journal

/// The flash the journal lives in: a partition, or in the tests a block of memory that behaves like NOR.
class FlashDevice {
 public:
  virtual ~FlashDevice() = default;
  virtual size_t size() const = 0;  // a multiple of SECTOR
  virtual bool read(size_t offset, uint8_t *buf, size_t n) = 0;
  /// Programs bytes that are still erased (bits only go from 1 to 0).
  virtual bool program(size_t offset, const uint8_t *buf, size_t n) = 0;
  /// Erases the sector that starts at `offset`.
  virtual bool erase_sector(size_t offset) = 0;
};

class Journal {
 public:
  explicit Journal(FlashDevice &flash)
      : flash_(flash),
        sectors_(flash.size() / SECTOR),
        first_seq_(sectors_, 0),
        first_utc_(sectors_, 0),
        image_(SECTOR) {}

  /// Reads the partition's state after a start: which sector is the newest, where its valid records end, the last
  /// seq and boot. A partition with nothing in it (or with something that isn't a journal: another firmware's
  /// slot, say) starts empty, its first sector erased. False when the flash fails.
  bool recover() {
    int newest = -1;
    uint8_t head[HEADER + MAX_LINE + TRAILER];
    for (size_t s = 0; s < sectors_; s++) {
      first_seq_[s] = first_utc_[s] = 0;
      const size_t n = SECTOR < sizeof(head) ? SECTOR : sizeof(head);
      if (!flash_.read(s * SECTOR, head, n))
        return false;
      Record r;
      if (record_at(head, n, 0, r)) {
        first_seq_[s] = r.seq;
        first_utc_[s] = r.utc;
        if (newest < 0 || r.seq > first_seq_[newest])
          newest = static_cast<int>(s);
      }
    }
    last_seq_ = 0;
    last_boot_ = 0;
    if (newest < 0) {
      w_sec_ = 0;
      w_off_ = 0;
      return make_clean_(0);
    }
    if (!flash_.read(static_cast<size_t>(newest) * SECTOR, image_.data(), SECTOR))
      return false;
    size_t pos = 0, end = 0;
    Record r;
    while (next_record(image_.data(), SECTOR, pos, r)) {
      last_seq_ = r.seq;
      last_boot_ = r.boot;
      end = pos;
    }
    w_sec_ = static_cast<size_t>(newest);
    // Bytes after the last valid record that aren't erased are a torn one: they can't be programmed over, so the
    // sector is finished as it is.
    w_off_ = blank(image_.data(), end, SECTOR) ? end : SECTOR;
    next_clean_ = false;
    return true;
  }

  /// The number of the boot that is running: one past the newest line's.
  uint32_t boot() const { return last_boot_ + 1; }
  /// The newest line programmed (0: none).
  uint32_t last_seq() const { return last_seq_; }
  /// The seq to start a Stage at.
  uint32_t next_seq() const { return last_seq_ + 1; }
  /// An `after` past the newest line isn't one this history issued (the flash was erased): the whole history.
  uint32_t clamp_after(uint32_t after) const { return after > last_seq_ ? 0 : after; }

  size_t sectors() const { return sectors_; }
  /// Sectors that hold lines.
  size_t sectors_in_use() const {
    size_t n = 0;
    for (size_t s = 0; s < sectors_; s++)
      n += first_seq_[s] != 0;
    return n;
  }
  uint32_t erases() const { return erases_; }
  /// A flash error stopped the writes (reads go on).
  bool failed() const { return failed_; }
  /// Bytes used in the sector being written.
  size_t head_offset() const { return w_off_; }

  /// Programs `n` bytes of encoded records, back to back (what Stage::seal gives), after the last one. Erases the
  /// next sector when a record doesn't fit the rest of this one. False when the flash fails: nothing more is
  /// written then.
  bool append(const uint8_t *data, size_t n) {
    if (failed_)
      return false;
    size_t i = 0;
    while (i < n) {
      size_t span = 0;
      Record first, last;
      bool have_first = false;
      while (i + span < n) {
        if (i + span + HEADER + TRAILER > n)
          return fail_();
        const size_t size = encoded_size(get16(data + i + span + 4));
        if (i + span + size > n)
          return fail_();
        if (w_off_ + span + size > SECTOR)
          break;
        Record r;
        if (!record_at(data + i + span, size, 0, r))
          return fail_();  // not one of ours: a bug, never program it
        if (!have_first) {
          first = r;
          have_first = true;
        }
        last = r;
        span += size;
      }
      if (span > 0) {
        if (!flash_.program(w_sec_ * SECTOR + w_off_, data + i, span))
          return fail_();
        if (w_off_ == 0) {
          first_seq_[w_sec_] = first.seq;
          first_utc_[w_sec_] = first.utc;
        }
        last_seq_ = last.seq;
        last_boot_ = last.boot;
        w_off_ += span;
        i += span;
      }
      if (i < n && !advance_())
        return false;
    }
    return true;
  }

  /// Erase-ahead: once the sector being written is half full, erases the next one, so that a flush never has to.
  /// True when it erased.
  bool prepare() {
    if (failed_ || next_clean_ || w_off_ < SECTOR / 2)
      return false;
    const uint32_t before = erases_;
    make_clean_((w_sec_ + 1) % sectors_);
    next_clean_ = true;
    return erases_ != before;
  }

  /// Writes JSON lines, oldest first, from the first line newer than `last_seq` into `out` (at most `cap` bytes),
  /// and sets `last_seq` to the last one written, so that the next call carries on. Lines with a UTC time before
  /// `cutoff_utc` (0: none) are left out: those older than the retention. Returns the bytes written, 0 at the end.
  /// A line that can't fit `cap` even alone is skipped.
  size_t read(uint32_t &last_seq, uint32_t cutoff_utc, char *out, size_t cap) {
    // The sectors that hold lines, oldest first: the ring runs on from the one after the newest.
    order_.clear();
    for (size_t i = 1; i <= sectors_; i++) {
      const size_t s = (w_sec_ + i) % sectors_;
      if (first_seq_[s] != 0)
        order_.push_back(static_cast<uint32_t>(s));
    }
    size_t n = 0;
    for (size_t k = 0; k < order_.size(); k++) {
      const size_t s = order_[k];
      if (k + 1 < order_.size()) {
        // Everything in this sector is older than the next one's first line.
        const uint32_t next_seq = first_seq_[order_[k + 1]], next_utc = first_utc_[order_[k + 1]];
        if (next_seq <= last_seq + 1 || (cutoff_utc != 0 && next_utc != 0 && next_utc < cutoff_utc))
          continue;
      }
      if (!flash_.read(s * SECTOR, image_.data(), SECTOR))
        return n;
      size_t pos = 0;
      Record r;
      while (next_record(image_.data(), SECTOR, pos, r)) {
        if (r.seq <= last_seq || (cutoff_utc != 0 && r.utc != 0 && r.utc < cutoff_utc))
          continue;
        const size_t size = json_size(r);
        if (size > cap - n) {
          if (n > 0)
            return n;
          last_seq = r.seq;  // too big for any chunk
          continue;
        }
        n += json_write(r, out + n);
        last_seq = r.seq;
      }
    }
    return n;
  }

 private:
  bool fail_() {
    failed_ = true;
    return false;
  }

  /// Sector `s` made ready to be written: erased, unless it is already blank (a fresh partition costs no erase).
  bool make_clean_(size_t s) {
    if (!flash_.read(s * SECTOR, image_.data(), SECTOR))
      return fail_();
    if (!blank(image_.data(), 0, SECTOR)) {
      if (!flash_.erase_sector(s * SECTOR))
        return fail_();
      erases_++;
    }
    first_seq_[s] = first_utc_[s] = 0;
    return true;
  }

  /// The writer moves on to the next sector, which drops the oldest one when the ring is full.
  bool advance_() {
    const size_t next = (w_sec_ + 1) % sectors_;
    if (!next_clean_ && !make_clean_(next))
      return false;
    w_sec_ = next;
    w_off_ = 0;
    next_clean_ = false;
    return true;
  }

  FlashDevice &flash_;
  size_t sectors_;
  std::vector<uint32_t> first_seq_;  // per sector: its first line's seq, 0 = no lines
  std::vector<uint32_t> first_utc_;  // and that line's UTC time
  std::vector<uint8_t> image_;       // one sector, read for a scan
  std::vector<uint32_t> order_;
  size_t w_sec_{0};
  size_t w_off_{0};
  bool next_clean_{false};  // the sector after the one being written is known to be erased
  bool failed_{false};
  uint32_t last_seq_{0};
  uint32_t last_boot_{0};
  uint32_t erases_{0};
};

}  // namespace esphome::log_history
