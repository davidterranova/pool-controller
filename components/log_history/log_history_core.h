#pragma once
// The log history's logic, with no ESPHome or ESP-IDF dependency so that
// tools/tests/log_history_test.cpp runs it on the host: a ring buffer of log
// lines over a block of memory it is given (PSRAM on the device), bounded by
// size and by age, and the JSON lines that GET /log/history streams.
//
// The ring is not thread-safe: log_history.h wraps it in a mutex.

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

namespace esphome::log_history {

/// A line longer than this is cut. The live log (web_server's `log` event)
/// cuts at 512 too, so the two carry the same text.
static constexpr size_t MAX_LINE = 512;

/// The most one JSON line takes: its fixed part, then MAX_LINE bytes each
/// escaped as \u00xx at worst. A reader's chunk buffer is at least this big.
static constexpr size_t MAX_JSON_LINE = 96 + MAX_LINE * 6 + 3;

/// Before this (1 Jan 2020, in UTC seconds) the clock has not been set: an
/// unsynchronised ESP32 counts from 1970, so its time() is a few seconds.
static constexpr int64_t CLOCK_SET_AFTER = 1577836800;

/// A line's UTC time as the ring keeps it: seconds, or 0 while the clock is not set.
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

class Ring {
 public:
  /// Where a reader is: the absolute position (bytes ever written) of the
  /// next record. A record dropped since is skipped, not an error.
  struct Cursor {
    uint64_t pos{0};
  };

  /// `storage` holds `capacity` bytes, which the ring does not own. Lines
  /// older than `max_age_ms` (by the uptimes they are pushed and expired with)
  /// are dropped, and so is the oldest line when a new one needs the room.
  /// The first line's seq is `seq_base` + 1: the device starts each boot at
  /// another base, so a reader holding a seq from before a restart can tell.
  Ring(uint8_t *storage, size_t capacity, uint32_t max_age_ms, uint32_t seq_base = 0)
      : buf_(storage), cap_(capacity), max_age_(max_age_ms), seq_(seq_base) {}

  /// Keeps a line. `up_ms` is the controller's uptime (a uint32, wrapping like
  /// millis()), `utc_s` its UTC time or 0 while unknown. A line is cut to
  /// MAX_LINE bytes and to what the ring can hold at all. Returns its seq
  /// (the base + 1, 2, 3…), or 0 when the ring is too small for any line.
  uint32_t push(uint32_t up_ms, uint32_t utc_s, uint8_t level, const char *line, size_t len) {
    if (cap_ <= HEADER)
      return 0;
    size_t keep = len < MAX_LINE ? len : MAX_LINE;
    if (keep > cap_ - HEADER)
      keep = cap_ - HEADER;
    keep = utf8_cut(line, len, keep);
    expire(up_ms);
    const size_t need = HEADER + keep;
    while (cap_ - used_ < need)
      drop_oldest_();
    Header h{++seq_, up_ms, utc_s, static_cast<uint16_t>(keep), level, 0};
    const uint64_t at = head_abs_ + used_;
    copy_in_(at, &h, HEADER);
    copy_in_(at + HEADER, line, keep);
    used_ += need;
    count_++;
    return h.seq;
  }

  /// Drops the lines older than the maximum age at `now_ms`.
  void expire(uint32_t now_ms) {
    while (used_ > 0) {
      const Header h = header_at_(head_abs_);
      const int32_t age = static_cast<int32_t>(now_ms - h.up);
      if (age <= 0 || static_cast<uint32_t>(age) <= max_age_)
        break;
      drop_oldest_();
    }
  }

  /// The cursor on the first line newer than `seq` (0: the oldest line); at
  /// the end when there is none. A `seq` above the newest line's is not one
  /// this boot issued (the reader saw another boot's): it gets everything.
  Cursor after(uint32_t seq) const {
    if (seq > seq_)
      seq = 0;
    uint64_t pos = head_abs_;
    const uint64_t end = head_abs_ + used_;
    while (pos < end) {
      const Header h = header_at_(pos);
      if (h.seq > seq)
        break;
      pos += HEADER + h.len;
    }
    return Cursor{pos};
  }

  /// Writes whole JSON lines, oldest first, from the cursor into `out` (at
  /// most `cap` bytes, no terminator) and moves the cursor past them. Returns
  /// the bytes written: 0 at the end of the history. A line that can't fit
  /// `cap` even alone is skipped, so a reader always gets to the end.
  size_t read(Cursor &cursor, char *out, size_t cap) const {
    if (cursor.pos < head_abs_)
      cursor.pos = head_abs_;  // dropped meanwhile
    size_t n = 0;
    const uint64_t end = head_abs_ + used_;
    while (cursor.pos < end) {
      const Header h = header_at_(cursor.pos);
      const size_t size = json_size_(cursor.pos, h);
      if (size > cap - n) {
        if (n > 0)
          break;
        cursor.pos += HEADER + h.len;  // too big for any chunk
        continue;
      }
      n += write_json_(cursor.pos, h, out + n);
      cursor.pos += HEADER + h.len;
    }
    return n;
  }

  size_t count() const { return count_; }
  size_t bytes() const { return used_; }
  size_t capacity() const { return cap_; }
  /// The seq of the newest line ever kept (the base: none yet).
  uint32_t last_seq() const { return seq_; }

 private:
  struct Header {
    uint32_t seq;
    uint32_t up;
    uint32_t utc;
    uint16_t len;
    uint8_t level;
    uint8_t reserved;
  };
  static constexpr size_t HEADER = sizeof(Header);
  static_assert(HEADER == 16, "the header's size is part of the ring's layout");

  size_t offset_(uint64_t abs) const { return static_cast<size_t>((head_off_ + (abs - head_abs_)) % cap_); }

  void copy_in_(uint64_t abs, const void *src, size_t n) {
    const size_t off = offset_(abs);
    const size_t first = n < cap_ - off ? n : cap_ - off;
    std::memcpy(buf_ + off, src, first);
    if (first < n)
      std::memcpy(buf_, static_cast<const uint8_t *>(src) + first, n - first);
  }
  void copy_out_(uint64_t abs, void *dst, size_t n) const {
    const size_t off = offset_(abs);
    const size_t first = n < cap_ - off ? n : cap_ - off;
    std::memcpy(dst, buf_ + off, first);
    if (first < n)
      std::memcpy(static_cast<uint8_t *>(dst) + first, buf_, n - first);
  }
  Header header_at_(uint64_t abs) const {
    Header h;
    copy_out_(abs, &h, HEADER);
    return h;
  }
  char byte_at_(uint64_t abs) const { return static_cast<char>(buf_[offset_(abs)]); }

  void drop_oldest_() {
    const Header h = header_at_(head_abs_);
    const size_t size = HEADER + h.len;
    head_off_ = (head_off_ + size) % cap_;
    head_abs_ += size;
    used_ -= size;
    count_--;
  }

  // ---- JSON: {"seq":N,"up":N,"utc":N|null,"lvl":N,"line":"…"}\n, the line escaped.

  /// Writes c's JSON form to `out` (nullptr: just measures it), returns its length.
  static size_t escape_(char c, char *out) {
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

  static size_t fixed_(const Header &h, char *out, size_t cap) {
    char utc[12];
    if (h.utc == 0)
      std::snprintf(utc, sizeof(utc), "null");
    else
      std::snprintf(utc, sizeof(utc), "%u", static_cast<unsigned>(h.utc));
    const int n = std::snprintf(out, cap, "{\"seq\":%u,\"up\":%u,\"utc\":%s,\"lvl\":%u,\"line\":\"",
                                static_cast<unsigned>(h.seq), static_cast<unsigned>(h.up), utc,
                                static_cast<unsigned>(h.level));
    return static_cast<size_t>(n);
  }

  size_t json_size_(uint64_t abs, const Header &h) const {
    char fixed[96];
    size_t n = fixed_(h, fixed, sizeof(fixed));
    for (size_t i = 0; i < h.len; i++)
      n += escape_(byte_at_(abs + HEADER + i), nullptr);
    return n + 3;  // the closing "}\n
  }

  size_t write_json_(uint64_t abs, const Header &h, char *out) const {
    size_t n = fixed_(h, out, 96);
    for (size_t i = 0; i < h.len; i++)
      n += escape_(byte_at_(abs + HEADER + i), out + n);
    out[n++] = '"';
    out[n++] = '}';
    out[n++] = '\n';
    return n;
  }

  uint8_t *buf_;
  size_t cap_;
  uint32_t max_age_;
  size_t head_off_{0};    // where the oldest record sits in buf_
  uint64_t head_abs_{0};  // its absolute position
  size_t used_{0};
  size_t count_{0};
  uint32_t seq_;
};

}  // namespace esphome::log_history
