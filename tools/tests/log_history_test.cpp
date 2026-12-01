// Host tests for components/log_history/log_history_core.h (the ring buffer of
// log lines, its age and size limits, `after=`, the JSON lines): `make
// firmware-test` compiles and runs them in the ESPHome image.
#include "../../components/log_history/log_history_core.h"

#include <cstdio>
#include <deque>
#include <string>
#include <vector>

using namespace esphome::log_history;

static int failures = 0;
#define EXPECT(cond)                                              \
  do {                                                            \
    if (!(cond)) {                                                \
      std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
      failures++;                                                 \
    }                                                             \
  } while (0)
#define EXPECT_EQ(a, b)                                                                                \
  do {                                                                                                 \
    const auto va = (a);                                                                               \
    const auto vb = (b);                                                                               \
    if (!(va == vb)) {                                                                                 \
      std::printf("FAIL %s:%d: %s == %s\n  got:      %s\n  expected: %s\n", __FILE__, __LINE__, #a, #b, \
                  show(va).c_str(), show(vb).c_str());                                                 \
      failures++;                                                                                      \
    }                                                                                                  \
  } while (0)

static std::string show(const std::string &s) { return "\"" + s + "\""; }
static std::string show(const char *s) { return show(std::string(s)); }
template <typename T>
static std::string show(const T &v) {
  return std::to_string(v);
}

/// A ring over its own memory.
struct Fixture {
  std::vector<uint8_t> mem;
  Ring ring;
  Fixture(size_t cap, uint32_t max_age_ms = 3600 * 1000) : mem(cap), ring(mem.data(), cap, max_age_ms) {}

  uint32_t push(uint32_t up, const std::string &line, uint32_t utc = 0, uint8_t lvl = 3) {
    return ring.push(up, utc, lvl, line.data(), line.size());
  }
  /// Everything after `seq`, read in chunks of `chunk` bytes.
  std::string read(uint32_t seq = 0, size_t chunk = MAX_JSON_LINE) {
    Ring::Cursor c = ring.after(seq);
    std::string all;
    std::vector<char> buf(chunk);
    for (size_t n; (n = ring.read(c, buf.data(), buf.size())) > 0;)
      all.append(buf.data(), n);
    return all;
  }
};

static void test_json_lines() {
  Fixture f(1024);
  EXPECT_EQ(f.push(1000, "[I][wifi:123]: connected", 1767225600, 3), 1u);
  EXPECT_EQ(f.push(1500, "second", 0, 1), 2u);
  EXPECT_EQ(f.read(),
            "{\"seq\":1,\"up\":1000,\"utc\":1767225600,\"lvl\":3,\"line\":\"[I][wifi:123]: connected\"}\n"
            "{\"seq\":2,\"up\":1500,\"utc\":null,\"lvl\":1,\"line\":\"second\"}\n");
  EXPECT(f.ring.count() == 2 && f.ring.last_seq() == 2);
}

static void test_escaping() {
  Fixture f(1024);
  // The live log is ANSI-coloured: ESC is a control character, and a line may hold quotes, backslashes, tabs.
  f.push(1, "\x1b[0;32m[I][a:1]: say \"hi\" \\ \t\r\n\x1b[0m caf\xc3\xa9");
  EXPECT_EQ(f.read(),
            "{\"seq\":1,\"up\":1,\"utc\":null,\"lvl\":3,\"line\":"
            "\"\\u001b[0;32m[I][a:1]: say \\\"hi\\\" \\\\ \\t\\r\\n\\u001b[0m caf\xc3\xa9\"}\n");
}

static void test_after() {
  Fixture f(1024);
  for (uint32_t i = 1; i <= 5; i++)
    f.push(i * 10, "line " + std::to_string(i));
  auto seqs = [](const std::string &out) {
    std::string r;
    for (size_t at = 0; (at = out.find("\"seq\":", at)) != std::string::npos; at += 6)
      r += std::to_string(std::stoul(out.substr(at + 6))) + ",";
    return r;
  };
  EXPECT_EQ(seqs(f.read(0)), "1,2,3,4,5,");
  EXPECT_EQ(seqs(f.read(3)), "4,5,");
  EXPECT_EQ(seqs(f.read(5)), "");
  // A seq above the newest is another boot's (the device restarted): the reader gets everything, not nothing.
  EXPECT_EQ(seqs(f.read(99)), "1,2,3,4,5,");
}

static void test_a_boot_starts_at_its_own_seq() {
  std::vector<uint8_t> mem(1024);
  Ring ring(mem.data(), mem.size(), 3600 * 1000, 1000000);
  EXPECT(ring.last_seq() == 1000000);
  const std::string a = "a", b = "b";
  EXPECT(ring.push(1, 0, 3, a.data(), a.size()) == 1000001u);
  EXPECT(ring.push(2, 0, 3, b.data(), b.size()) == 1000002u);
  char out[512];
  Ring::Cursor c = ring.after(1000001);
  const size_t n = ring.read(c, out, sizeof(out));
  EXPECT(std::string(out, n).find("{\"seq\":1000002,") == 0);
  // A seq of a last boot below this one's base is older than every line: all of them.
  c = ring.after(500);
  EXPECT(ring.read(c, out, sizeof(out)) > n);
  // And one of a last boot that ran on past it (above the newest line): all of them too.
  c = ring.after(2000000);
  EXPECT(std::string(out, ring.read(c, out, sizeof(out))).find("{\"seq\":1000001,") == 0);
}

static void test_after_when_oldest_were_dropped() {
  // The reader's last seq is gone from the ring: it gets what is left, in order.
  Fixture f(16 * 3 + 3 * 5);  // three records of 5-byte lines
  for (uint32_t i = 1; i <= 6; i++)
    f.push(i, "line" + std::to_string(i % 10));
  EXPECT(f.ring.count() == 3);
  const std::string out = f.read(1);
  EXPECT(out.find("{\"seq\":4,") == 0);
  EXPECT(out.find("\"seq\":6,") != std::string::npos);
  EXPECT(out.find("\"seq\":3,") == std::string::npos);
}

static void test_age_limit() {
  Fixture f(4096, 1000);  // one second
  f.push(0, "a");
  f.push(500, "b");
  EXPECT(f.ring.count() == 2);
  f.push(1500, "c");  // a is 1500 ms old: gone; b is 1000 ms old: not older than the limit
  EXPECT(f.ring.count() == 2);
  EXPECT(f.read().find("\"line\":\"a\"") == std::string::npos);
  EXPECT(f.read().find("\"line\":\"b\"") != std::string::npos);
  f.ring.expire(1500);
  EXPECT(f.ring.count() == 2);
  f.ring.expire(1501);  // b is now older than a second: only c is left
  EXPECT(f.ring.count() == 1);
  f.ring.expire(100000);
  EXPECT(f.ring.count() == 0 && f.ring.bytes() == 0);
  EXPECT_EQ(f.read(), "");
  // A new line after everything expired starts a fresh ring, with the next seq.
  EXPECT_EQ(f.push(100001, "d"), 4u);
}

static void test_age_across_the_uptime_wrap() {
  // millis() wraps every 49.7 days: ages stay right across it.
  Fixture f(4096, 1000);
  f.push(0xFFFFFF00u, "before the wrap");
  f.push(0x000000F0u, "after the wrap");  // 0x1F0 = 496 ms later
  EXPECT(f.ring.count() == 2);
  f.push(0x00000300u, "later");  // 'before' is 0x400 = 1024 ms old
  EXPECT(f.ring.count() == 2);
}

static void test_size_limit() {
  // 16-byte headers + 10-byte lines = 26 bytes: room for 4 in 110 bytes.
  Fixture f(110);
  for (uint32_t i = 1; i <= 10; i++)
    f.push(i, "0123456789");
  EXPECT(f.ring.count() == 4);
  EXPECT(f.ring.bytes() <= 110);
  const std::string out = f.read();
  EXPECT(out.find("{\"seq\":7,") == 0);  // the oldest went first
  EXPECT(out.find("\"seq\":10,") != std::string::npos);
  // Lines of different lengths: one big line takes several small ones' room.
  f.push(11, std::string(60, 'x'));
  EXPECT(f.ring.bytes() <= 110);
  EXPECT(f.read().find("\"seq\":11,") != std::string::npos);
}

static void test_message_bigger_than_the_buffer() {
  Fixture f(100);
  f.push(1, "small");
  f.push(2, "also small");
  EXPECT(f.ring.count() == 2);
  // 300 bytes in a ring of 100: kept, cut to what fits (84), everything older gone.
  const uint32_t seq = f.push(3, std::string(300, 'y'));
  EXPECT(seq == 3);
  EXPECT(f.ring.count() == 1 && f.ring.bytes() == 100);
  EXPECT_EQ(f.read(), "{\"seq\":3,\"up\":3,\"utc\":null,\"lvl\":3,\"line\":\"" + std::string(84, 'y') + "\"}\n");
  // The ring still works after it.
  EXPECT(f.push(4, "next") == 4);
  EXPECT(f.ring.count() == 1);
  // A ring too small for even a header keeps nothing, and says so.
  Fixture tiny(16);
  EXPECT(tiny.push(1, "x") == 0 && tiny.ring.count() == 0 && tiny.read() == "");
}

static void test_a_line_is_cut_at_max_line() {
  Fixture f(8192);
  f.push(1, std::string(MAX_LINE + 100, 'z'));
  EXPECT_EQ(f.read(), "{\"seq\":1,\"up\":1,\"utc\":null,\"lvl\":3,\"line\":\"" + std::string(MAX_LINE, 'z') + "\"}\n");
  // The cut never splits a UTF-8 character: 511 'a' then é (2 bytes) is cut before é.
  Fixture g(8192);
  g.push(1, std::string(MAX_LINE - 1, 'a') + "\xc3\xa9 tail");
  EXPECT_EQ(g.read(), "{\"seq\":1,\"up\":1,\"utc\":null,\"lvl\":3,\"line\":\"" + std::string(MAX_LINE - 1, 'a') + "\"}\n");
  // A line of exactly MAX_LINE bytes is whole.
  Fixture h(8192);
  h.push(1, std::string(MAX_LINE - 2, 'a') + "\xc3\xa9");
  EXPECT(h.read().find("\xc3\xa9\"}") != std::string::npos);
}

static void test_chunked_read_matches_a_single_read() {
  Fixture f(4096);
  for (uint32_t i = 1; i <= 40; i++)
    f.push(i, "line number " + std::to_string(i) + " \"quoted\"");
  const std::string whole = f.read(0);
  for (size_t chunk : {size_t(MAX_JSON_LINE), size_t(200), size_t(130), size_t(1000)})
    EXPECT_EQ(f.read(0, chunk), whole);
  // A chunk too small for any line is skipped past, never an endless loop.
  EXPECT_EQ(f.read(0, 20), std::string(""));
}

static void test_a_reader_survives_drops_between_chunks() {
  Fixture f(16 * 6 + 6 * 6);  // six records of 6-byte lines
  for (uint32_t i = 1; i <= 6; i++)
    f.push(i, "line" + std::to_string(i % 10) + "!");
  Ring::Cursor c = f.ring.after(0);
  std::vector<char> buf(MAX_JSON_LINE);
  // First chunk, small enough for one line: seq 1.
  size_t n = f.ring.read(c, buf.data(), 80);
  EXPECT(n > 0 && std::string(buf.data(), n).find("{\"seq\":1,") == 0);
  // Meanwhile the ring wraps twice over: 1..8 are gone.
  for (uint32_t i = 7; i <= 18; i++)
    f.push(i, "line" + std::to_string(i % 10) + "!");
  std::string rest;
  while ((n = f.ring.read(c, buf.data(), buf.size())) > 0)
    rest.append(buf.data(), n);
  // It resumes at the oldest line left (13), in order, with nothing twice.
  EXPECT(rest.find("{\"seq\":13,") == 0);
  EXPECT(rest.find("\"seq\":18,") != std::string::npos);
  EXPECT(rest.find("\"seq\":1,") == std::string::npos);
}

// A model of the ring: keeps what fits, newest last. Random lines of random
// lengths must come back identical, through many wraps of the storage.
static void test_against_a_model() {
  const size_t cap = 777;  // not a multiple of anything, so records straddle the end
  Fixture f(cap);
  struct Rec {
    uint32_t seq, up;
    std::string line;
  };
  std::deque<Rec> model;
  size_t used = 0;
  uint32_t state = 12345;
  auto rnd = [&]() { return state = state * 1664525u + 1013904223u; };
  for (uint32_t i = 1; i <= 2000; i++) {
    std::string line(rnd() % 90, 'a');
    for (auto &ch : line)
      ch = static_cast<char>('a' + rnd() % 26);
    f.push(i, line);
    model.push_back({i, i, line});
    used += 16 + line.size();
    while (used > cap) {
      used -= 16 + model.front().line.size();
      model.pop_front();
    }
    if (i % 97 == 0) {
      std::string expected;
      for (const auto &r : model)
        expected += "{\"seq\":" + std::to_string(r.seq) + ",\"up\":" + std::to_string(r.up) +
                    ",\"utc\":null,\"lvl\":3,\"line\":\"" + r.line + "\"}\n";
      EXPECT_EQ(f.read(0, 300), expected);
      EXPECT(f.ring.count() == model.size() && f.ring.bytes() == used);
    }
  }
}

static void test_utc() {
  EXPECT(utc_or_unset(0) == 0);
  EXPECT(utc_or_unset(42) == 0);  // seconds since boot: the clock is not set
  EXPECT(utc_or_unset(1577836800) == 0);
  EXPECT(utc_or_unset(1577836801) == 1577836801u);
  EXPECT(utc_or_unset(1767225600) == 1767225600u);
  EXPECT(utc_or_unset(-5) == 0);
  EXPECT(utc_or_unset(5000000000LL) == 0);  // beyond 2106: not a time this ring can keep
}

static void test_parse_after() {
  EXPECT(parse_after("") == 0);
  EXPECT(parse_after("0") == 0);
  EXPECT(parse_after("42") == 42);
  EXPECT(parse_after("4294967295") == 4294967295u);
  EXPECT(parse_after("4294967296") == 0);  // past 32 bits: the whole history
  EXPECT(parse_after("12345678901") == 0);
  EXPECT(parse_after("-3") == 0);
  EXPECT(parse_after("4x") == 0);
  EXPECT(parse_after(" 4") == 0);
}

int main() {
  test_json_lines();
  test_escaping();
  test_after();
  test_a_boot_starts_at_its_own_seq();
  test_after_when_oldest_were_dropped();
  test_age_limit();
  test_age_across_the_uptime_wrap();
  test_size_limit();
  test_message_bigger_than_the_buffer();
  test_a_line_is_cut_at_max_line();
  test_chunked_read_matches_a_single_read();
  test_a_reader_survives_drops_between_chunks();
  test_against_a_model();
  test_utc();
  test_parse_after();
  if (failures) {
    std::printf("log_history_test: %d failure(s)\n", failures);
    return 1;
  }
  std::printf("log_history_test: ok\n");
  return 0;
}
