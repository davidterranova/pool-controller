// Host tests for components/log_history/log_history_core.h (the records, the
// RAM stage, the journal in a flash partition, the JSON lines), against an
// in-memory flash that behaves like NOR: bits only go from 1 to 0 when
// programmed, a sector erase sets them all back, and a "power cut" can stop a
// program part-way. `make firmware-test` compiles and runs them in the ESPHome
// image.
#include "../../components/log_history/log_history_core.h"

#include <cstdio>
#include <memory>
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

/// NOR flash in memory.
struct FakeFlash : FlashDevice {
  std::vector<uint8_t> mem;
  size_t erase_count{0};
  size_t bad_programs{0};  // programs over bytes that weren't erased: a bug in the journal
  long cut_after{-1};      // bytes that may still be programmed before the power goes (-1: no cut)

  explicit FakeFlash(size_t sectors, uint8_t fill = 0xFF) : mem(sectors * SECTOR, fill) {}
  size_t size() const override { return mem.size(); }
  bool read(size_t off, uint8_t *buf, size_t n) override {
    std::memcpy(buf, mem.data() + off, n);
    return true;
  }
  bool program(size_t off, const uint8_t *buf, size_t n) override {
    for (size_t i = 0; i < n; i++) {
      if (cut_after == 0)
        return false;  // the power went: what came before is programmed, the rest is not
      if (cut_after > 0)
        cut_after--;
      if ((mem[off + i] & buf[i]) != buf[i])
        bad_programs++;
      mem[off + i] &= buf[i];
    }
    return true;
  }
  bool erase_sector(size_t off) override {
    EXPECT(off % SECTOR == 0);
    std::memset(mem.data() + off, 0xFF, SECTOR);
    erase_count++;
    return true;
  }
};

/// A boot of the controller: the journal recovered from the flash, and a stage numbering from it.
struct Boot {
  FakeFlash &flash;
  Journal journal;
  std::vector<uint8_t> a, b;
  Stage stage;
  explicit Boot(FakeFlash &f, size_t stage_cap = 2048)
      : flash(f), journal(f), a(stage_cap), b(stage_cap), stage(a.data(), b.data(), stage_cap, 1, 1) {
    EXPECT(journal.recover());
    stage = Stage(a.data(), b.data(), stage_cap, journal.next_seq(), journal.boot());
  }
  bool log(uint32_t up, const std::string &line, uint32_t utc = 0, uint8_t lvl = 3) {
    return stage.push(up, utc, lvl, line.data(), line.size());
  }
  bool flush() {
    size_t n;
    const uint8_t *p = stage.seal(n);
    return n == 0 || journal.append(p, n);
  }
  /// Everything after `seq`, read in chunks of `chunk` bytes.
  std::string read(uint32_t seq = 0, uint32_t cutoff = 0, size_t chunk = MAX_JSON_LINE) {
    std::string all;
    std::vector<char> buf(chunk);
    uint32_t last = journal.clamp_after(seq);
    for (size_t n; (n = journal.read(last, cutoff, buf.data(), buf.size())) > 0;)
      all.append(buf.data(), n);
    return all;
  }
};

static std::vector<unsigned> seqs(const std::string &out) {
  std::vector<unsigned> r;
  for (size_t at = 0; (at = out.find("{\"seq\":", at)) != std::string::npos; at += 7)
    r.push_back(static_cast<unsigned>(std::stoul(out.substr(at + 7))));
  return r;
}
static std::string join(const std::vector<unsigned> &v) {
  std::string s;
  for (unsigned x : v)
    s += std::to_string(x) + ",";
  return s;
}

static void test_json_lines() {
  FakeFlash flash(8);
  Boot boot(flash);
  boot.log(1000, "[I][wifi:123]: connected", 1767225600, 3);
  boot.log(1500, "second", 0, 1);
  EXPECT(boot.flush());
  EXPECT_EQ(boot.read(),
            "{\"seq\":1,\"boot\":1,\"up\":1000,\"utc\":1767225600,\"lvl\":3,\"line\":\"[I][wifi:123]: connected\"}\n"
            "{\"seq\":2,\"boot\":1,\"up\":1500,\"utc\":null,\"lvl\":1,\"line\":\"second\"}\n");
  EXPECT(boot.journal.last_seq() == 2 && flash.bad_programs == 0);
  EXPECT(flash.erase_count == 0);  // a fresh, blank partition costs no erase
}

static void test_escaping() {
  FakeFlash flash(8);
  Boot boot(flash);
  // The live log is ANSI-coloured: ESC is a control character, and a line may hold quotes, backslashes, tabs.
  boot.log(1, "\x1b[0;32m[I][a:1]: say \"hi\" \\ \t\r\n\x1b[0m caf\xc3\xa9");
  boot.flush();
  EXPECT_EQ(boot.read(),
            "{\"seq\":1,\"boot\":1,\"up\":1,\"utc\":null,\"lvl\":3,\"line\":"
            "\"\\u001b[0;32m[I][a:1]: say \\\"hi\\\" \\\\ \\t\\r\\n\\u001b[0m caf\xc3\xa9\"}\n");
}

static void test_recovery_after_a_reboot() {
  FakeFlash flash(8);
  {
    Boot one(flash);
    for (uint32_t i = 1; i <= 5; i++)
      one.log(i * 10, "boot one, line " + std::to_string(i));
    one.flush();
  }
  // The controller restarts: the head, the seq and the boot number come back from the flash.
  Boot two(flash);
  EXPECT(two.journal.last_seq() == 5);
  EXPECT(two.journal.boot() == 2);
  EXPECT(two.journal.next_seq() == 6);
  two.log(5, "boot two, line 1");
  two.log(9, "boot two, line 2");
  two.flush();
  const std::string out = two.read();
  EXPECT_EQ(join(seqs(out)), "1,2,3,4,5,6,7,");
  EXPECT(out.find("\"seq\":5,\"boot\":1,") != std::string::npos);
  EXPECT(out.find("\"seq\":6,\"boot\":2,\"up\":5,") != std::string::npos);
  // It carried on in the same sector, after boot one's last record.
  EXPECT(two.journal.sectors_in_use() == 1 && flash.bad_programs == 0 && flash.erase_count == 0);
  // And a third boot, with nothing logged in the second's flush window, still counts on.
  Boot three(flash);
  EXPECT(three.journal.boot() == 3 && three.journal.last_seq() == 7);
}

static void test_a_torn_last_record() {
  for (long cut : {5L, 23L, 24L, 40L}) {  // in the header, at its end, in the line, in the CRC's neighbourhood
    FakeFlash flash(8);
    {
      Boot one(flash);
      one.log(1, "first");
      one.log(2, "second");
      EXPECT(one.flush());
      one.log(3, "third: torn by a power cut, with a longer text than the others");
      one.log(4, "fourth: never reaches the flash");
      flash.cut_after = cut;
      EXPECT(!one.flush());  // the power goes mid-write
      flash.cut_after = -1;
    }
    Boot two(flash);
    // Two whole records; the torn bytes are skipped, and the sector is finished as it is.
    EXPECT(two.journal.last_seq() == 2);
    EXPECT_EQ(join(seqs(two.read())), "1,2,");
    two.log(10, "after the cut");
    EXPECT(two.flush());
    EXPECT_EQ(join(seqs(two.read())), "1,2,3,");
    EXPECT(two.read().find("after the cut") != std::string::npos);
    EXPECT(two.journal.sectors_in_use() == 2);  // the next line went to the next sector
    EXPECT(flash.bad_programs == 0);
    // A boot later it all reads the same.
    Boot three(flash);
    EXPECT_EQ(join(seqs(three.read())), "1,2,3,");
  }
}

static void test_a_cut_before_a_sectors_first_record_is_whole() {
  FakeFlash flash(8);
  {
    Boot one(flash);
    one.log(1, "torn at the very first record of the partition");
    flash.cut_after = 10;
    EXPECT(!one.flush());
    flash.cut_after = -1;
  }
  EXPECT(flash.mem[0] != 0xFF);  // something was programmed
  Boot two(flash);
  EXPECT(two.journal.last_seq() == 0 && two.journal.sectors_in_use() == 0);
  EXPECT(flash.erase_count == 1);  // the dirty first sector is erased before use
  two.log(1, "fresh");
  two.flush();
  EXPECT_EQ(join(seqs(two.read())), "1,");
  EXPECT(flash.bad_programs == 0);
}

static void test_a_crc_bad_record_is_skipped() {
  FakeFlash flash(8);
  Boot boot(flash);
  for (int i = 1; i <= 5; i++)
    boot.log(i, "line number " + std::to_string(i));
  boot.flush();
  // Flip a bit in the middle of record 3's text.
  const size_t rec = encoded_size(std::string("line number 1").size());
  flash.mem[2 * rec + HEADER + 3] ^= 0x04;
  EXPECT_EQ(join(seqs(boot.read())), "1,2,4,5,");
  // Damage to a header's magic: that record goes too, the rest are found again.
  flash.mem[rec * 1 + 0] ^= 0xFF;
  EXPECT_EQ(join(seqs(boot.read())), "1,4,5,");
  // After a restart the damage is still skipped, and the seq goes on from the last valid one.
  Boot again(flash);
  EXPECT(again.journal.last_seq() == 5);
  EXPECT_EQ(join(seqs(again.read())), "1,4,5,");
}

static void test_the_ring_wraps_over_the_oldest_sector() {
  FakeFlash flash(6);
  Boot boot(flash, 4096);
  const std::string text(90, 'x');
  uint32_t total = 0;
  for (int i = 0; i < 600; i++) {
    boot.log(i, text + std::to_string(i));
    total++;
    if (i % 7 == 6)
      EXPECT(boot.flush());
  }
  EXPECT(boot.flush());
  const std::vector<unsigned> got = seqs(boot.read());
  EXPECT(!got.empty() && got.back() == total);
  EXPECT(got.front() > 1);  // the oldest went
  for (size_t i = 1; i < got.size(); i++)
    EXPECT(got[i] == got[i - 1] + 1);  // what is left is one run, in order
  EXPECT(boot.journal.sectors_in_use() <= 6);
  EXPECT(flash.erase_count >= 6);
  EXPECT(flash.bad_programs == 0);
  // A restart finds the same thing.
  Boot again(flash);
  EXPECT(again.journal.last_seq() == total);
  EXPECT(seqs(again.read()) == got);
}

static void test_erase_ahead() {
  FakeFlash flash(4);
  Boot boot(flash, 4096);
  // Fill the whole ring once: no erase on a blank partition, whatever prepare() says.
  for (int i = 0; i < 220; i++) {
    boot.log(i, std::string(90, 'y'));
    if (i % 5 == 4) {
      boot.flush();
      EXPECT(!boot.journal.prepare() || flash.erase_count > 0);
    }
  }
  boot.flush();
  const size_t before = flash.erase_count;
  // The ring is full: from half a sector on, prepare() erases the next one, once, so that the flush needn't.
  while (boot.journal.head_offset() < SECTOR / 2) {
    boot.log(1, std::string(90, 'z'));
    boot.flush();
  }
  EXPECT(boot.journal.prepare());
  EXPECT(flash.erase_count == before + 1);
  EXPECT(!boot.journal.prepare());  // already clean
  const size_t erased = flash.erase_count;
  // Carrying on until the sector is full moves to the erased one with no further erase.
  while (boot.journal.head_offset() > 0 && boot.journal.head_offset() < SECTOR - 200) {
    boot.log(1, std::string(90, 'z'));
    boot.flush();
  }
  for (int i = 0; i < 3; i++) {
    boot.log(1, std::string(90, 'z'));
    boot.flush();
  }
  EXPECT(flash.erase_count == erased);
  EXPECT(flash.bad_programs == 0);
}

static void test_a_partition_that_isnt_a_journal_starts_empty() {
  // Another firmware's bytes (an old app slot) where the partition is: nothing in it is a record.
  FakeFlash flash(6, 0xA5);
  for (size_t i = 0; i < flash.mem.size(); i++)
    flash.mem[i] = static_cast<uint8_t>((i * 2654435761u) >> 13);
  Boot boot(flash, 4096);
  EXPECT(boot.journal.last_seq() == 0 && boot.journal.boot() == 1 && boot.journal.sectors_in_use() == 0);
  EXPECT(flash.erase_count == 1);  // only the first sector is made ready
  for (int i = 0; i < 300; i++) {
    boot.log(i, std::string(80, 'q') + std::to_string(i));
    if (i % 9 == 8)
      boot.flush();
  }
  boot.flush();
  const std::vector<unsigned> got = seqs(boot.read());
  EXPECT(!got.empty() && got.back() == 300);
  for (size_t i = 1; i < got.size(); i++)
    EXPECT(got[i] == got[i - 1] + 1);
  EXPECT(flash.bad_programs == 0);
}

static void test_the_age_limit() {
  FakeFlash flash(8);
  Boot boot(flash, 4096);
  const uint32_t t0 = 1767225600;
  for (uint32_t i = 0; i < 100; i++)
    boot.log(i * 1000, "line " + std::to_string(i), i == 20 ? 0 : t0 + 60 * i);  // line 20 was logged before the clock
  boot.flush();
  // Retention: lines with a UTC time before the cutoff are left out; one with none is kept (it can't be told).
  const uint32_t cutoff = t0 + 60 * 50;
  const std::vector<unsigned> got = seqs(boot.read(0, cutoff));
  EXPECT(got.size() == 51);
  EXPECT(got.front() == 21);  // line 20, dated by nothing, stays
  EXPECT(got[1] == 51 && got.back() == 100);
  // No cutoff (the clock isn't set yet): everything.
  EXPECT(seqs(boot.read(0, 0)).size() == 100);
}

static void test_the_age_limit_skips_whole_sectors() {
  FakeFlash flash(16);
  Boot boot(flash, 4096);
  const uint32_t t0 = 1767225600;
  for (uint32_t i = 0; i < 400; i++) {
    boot.log(i, std::string(80, 'a') + std::to_string(i), t0 + 30 * i);
    if (i % 10 == 9)
      boot.flush();
  }
  boot.flush();
  const size_t sectors = boot.journal.sectors_in_use();
  EXPECT(sectors > 4);
  const uint32_t cutoff = t0 + 30 * 300;
  const std::vector<unsigned> got = seqs(boot.read(0, cutoff));
  EXPECT(got.front() == 301 && got.back() == 400 && got.size() == 100);
}

static void test_after_and_chunked_reads() {
  FakeFlash flash(8);
  Boot boot(flash, 4096);
  for (uint32_t i = 1; i <= 60; i++)
    boot.log(i * 10, "line " + std::to_string(i) + " \"quoted\"");
  boot.flush();
  const std::string whole = boot.read(0);
  EXPECT_EQ(seqs(whole).size(), 60u);
  EXPECT_EQ(join(seqs(boot.read(57))), "58,59,60,");
  EXPECT_EQ(join(seqs(boot.read(60))), "");
  // An `after` past the newest line isn't this history's (the flash was erased): the whole of it.
  EXPECT_EQ(seqs(boot.read(9999)).size(), 60u);
  for (size_t chunk : {size_t(MAX_JSON_LINE), size_t(200), size_t(130), size_t(1000)})
    EXPECT_EQ(boot.read(0, 0, chunk), whole);
  // A chunk too small for any line is walked past, never an endless loop.
  EXPECT_EQ(boot.read(0, 0, 20), std::string(""));
}

static void test_a_reader_survives_the_ring_moving_on() {
  FakeFlash flash(4);
  Boot boot(flash, 4096);
  for (uint32_t i = 1; i <= 100; i++) {
    boot.log(i, std::string(100, 'm') + std::to_string(i));
    if (i % 10 == 0)
      boot.flush();
  }
  uint32_t last = 0;
  std::vector<char> buf(MAX_JSON_LINE);
  size_t n = boot.journal.read(last, 0, buf.data(), 300);  // two lines
  EXPECT(n > 0 && last >= 1);
  // Meanwhile the writer laps the reader: its sector is erased.
  for (uint32_t i = 101; i <= 400; i++) {
    boot.log(i, std::string(100, 'm') + std::to_string(i));
    if (i % 10 == 0)
      boot.flush();
  }
  boot.flush();
  std::string rest;
  while ((n = boot.journal.read(last, 0, buf.data(), buf.size())) > 0)
    rest.append(buf.data(), n);
  const std::vector<unsigned> got = seqs(rest);
  EXPECT(!got.empty() && got.back() == 400);
  for (size_t i = 1; i < got.size(); i++)
    EXPECT(got[i] == got[i - 1] + 1);
  EXPECT(got.front() > 3);
}

static void test_a_line_is_cut_at_max_line() {
  FakeFlash flash(8);
  Boot boot(flash, 4096);
  boot.log(1, std::string(MAX_LINE + 100, 'z'));
  // The cut never splits a UTF-8 character: 511 'a' then é (2 bytes) is cut before é.
  boot.log(2, std::string(MAX_LINE - 1, 'a') + "\xc3\xa9 tail");
  boot.log(3, std::string(MAX_LINE - 2, 'a') + "\xc3\xa9");  // exactly MAX_LINE: whole
  boot.flush();
  const std::string out = boot.read();
  EXPECT(out.find("{\"seq\":1,\"boot\":1,\"up\":1,\"utc\":null,\"lvl\":3,\"line\":\"" + std::string(MAX_LINE, 'z') + "\"}\n") == 0);
  EXPECT(out.find("\"line\":\"" + std::string(MAX_LINE - 1, 'a') + "\"}\n") != std::string::npos);
  EXPECT(out.find("\xc3\xa9\"}") != std::string::npos);
  EXPECT(MAX_JSON_LINE >= 112 + MAX_LINE * 6);
}

static void test_the_stage() {
  std::vector<uint8_t> a(300), b(300);
  Stage stage(a.data(), b.data(), 300, 41, 7);
  EXPECT(stage.push(1, 0, 3, "one", 3));
  EXPECT(stage.push(2, 0, 3, "two", 3));
  EXPECT(stage.staged() == 2 * encoded_size(3));
  size_t n;
  const uint8_t *p = stage.seal(n);
  EXPECT(n == 2 * encoded_size(3));
  Record r;
  EXPECT(record_at(p, n, 0, r) && r.seq == 41 && r.boot == 7 && r.up == 1);
  EXPECT(record_at(p, n, encoded_size(3), r) && r.seq == 42 && std::string(reinterpret_cast<const char *>(r.line), r.len) == "two");
  // The other buffer takes lines while the first is being programmed.
  EXPECT(stage.push(3, 0, 3, "three", 5));
  EXPECT(record_at(p, n, 0, r) && r.seq == 41);  // untouched
  const uint8_t *q = stage.seal(n);
  EXPECT(q != p && n == encoded_size(5));
  EXPECT(record_at(q, n, 0, r) && r.seq == 43);
  // Full: the line is dropped and counted, and takes no seq.
  while (stage.push(4, 0, 3, "0123456789", 10)) {
  }
  EXPECT(!stage.push(4, 0, 3, "dropped", 7));
  EXPECT(stage.take_dropped() == 2 && stage.take_dropped() == 0);
  stage.seal(n);
  EXPECT(stage.push(5, 0, 3, "next", 4));
  const uint8_t *s = stage.seal(n);
  EXPECT(record_at(s, n, 0, r) && r.seq == 44 + (300 / encoded_size(10)));
}

static void test_a_batch_that_is_not_ours_is_refused() {
  FakeFlash flash(4);
  Boot boot(flash);
  const uint8_t junk[64] = {1, 2, 3};
  EXPECT(!boot.journal.append(junk, sizeof(junk)));
  EXPECT(flash.mem[0] == 0xFF);  // never programmed
  EXPECT(!boot.journal.append(junk, 3));
}

// Random lines of random lengths, flushes at random moments, restarts and power cuts: what the journal gives back is
// always one run of consecutive seqs ending at the last one it holds, each with its own text, across many wraps.
static void test_against_a_model() {
  FakeFlash flash(10);
  std::vector<std::string> model;  // model[seq - 1]
  uint32_t state = 777;
  auto rnd = [&]() { return state = state * 1664525u + 1013904223u; };
  std::unique_ptr<Boot> boot(new Boot(flash, 2048));
  uint32_t boots = 1;
  for (int step = 0; step < 6000; step++) {
    const uint32_t what = rnd() % 100;
    if (what < 80) {
      std::string line(rnd() % 120, 'a');
      for (auto &ch : line)
        ch = static_cast<char>('a' + rnd() % 26);
      line += "#" + std::to_string(model.size() + 1);
      if (boot->log(step, line))
        model.push_back(line);
    } else if (what < 95) {
      EXPECT(boot->flush());
    } else if (what < 98) {
      // A restart, the stage's unflushed lines lost with it.
      boot.reset(new Boot(flash, 2048));
      EXPECT(boot->journal.last_seq() <= model.size());
      model.resize(boot->journal.last_seq());
      boots++;
    } else {
      // A power cut in the middle of a flush.
      if (boot->log(step, "caught by the cut"))
        model.push_back("caught by the cut");
      flash.cut_after = static_cast<long>(rnd() % 300);
      boot->flush();
      flash.cut_after = -1;
      boot.reset(new Boot(flash, 2048));
      model.resize(boot->journal.last_seq());
      boots++;
    }
    if (step % 500 == 499) {
      boot->flush();
      const std::string out = boot->read();
      const std::vector<unsigned> got = seqs(out);
      EXPECT(!got.empty() && got.back() == model.size());
      for (size_t i = 0; i < got.size(); i++) {
        EXPECT(i == 0 || got[i] == got[i - 1] + 1);
        const std::string &text = model[got[i] - 1];
        EXPECT(out.find("\"line\":\"" + text + "\"}") != std::string::npos);
      }
      EXPECT(flash.bad_programs == 0);
    }
  }
  EXPECT(flash.erase_count > 10 && boots > 10);
}

static void test_utc() {
  EXPECT(utc_or_unset(0) == 0);
  EXPECT(utc_or_unset(42) == 0);  // seconds since boot: the clock is not set
  EXPECT(utc_or_unset(1577836800) == 0);
  EXPECT(utc_or_unset(1577836801) == 1577836801u);
  EXPECT(utc_or_unset(1767225600) == 1767225600u);
  EXPECT(utc_or_unset(-5) == 0);
  EXPECT(utc_or_unset(5000000000LL) == 0);  // beyond 2106: not a time a record can keep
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

static void test_crc() {
  const std::string check = "123456789";
  EXPECT(crc32(reinterpret_cast<const uint8_t *>(check.data()), check.size()) == 0xCBF43926u);  // the standard check value
  EXPECT(crc32(nullptr, 0) == 0);
}

int main() {
  test_crc();
  test_json_lines();
  test_escaping();
  test_recovery_after_a_reboot();
  test_a_torn_last_record();
  test_a_cut_before_a_sectors_first_record_is_whole();
  test_a_crc_bad_record_is_skipped();
  test_the_ring_wraps_over_the_oldest_sector();
  test_erase_ahead();
  test_a_partition_that_isnt_a_journal_starts_empty();
  test_the_age_limit();
  test_the_age_limit_skips_whole_sectors();
  test_after_and_chunked_reads();
  test_a_reader_survives_the_ring_moving_on();
  test_a_line_is_cut_at_max_line();
  test_the_stage();
  test_a_batch_that_is_not_ours_is_refused();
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
