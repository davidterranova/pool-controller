// Host tests for panel_ui.h (the touch panel's texts, formats, the pump-mode sheet, the override's time left and the
// ignored-touch counter, the screen PIN's format, pad and lockout): `make firmware-test` compiles and runs them in the ESPHome image.
#include "../../panel_ui.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <string>

using namespace panel_ui;
using panel_i18n::EN;
using panel_i18n::ES;
using panel_i18n::FR;

static int failures = 0;
#define EXPECT(cond)                                              \
  do {                                                            \
    if (!(cond)) {                                                \
      std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
      failures++;                                                 \
    }                                                             \
  } while (0)
#define EXPECT_EQ(got, want)                                                                                     \
  do {                                                                                                           \
    std::string g_ = (got), w_ = (want);                                                                         \
    if (g_ != w_) {                                                                                              \
      std::printf("FAIL %s:%d: %s\n  got:  \"%s\"\n  want: \"%s\"\n", __FILE__, __LINE__, #got, g_.c_str(), w_.c_str()); \
      failures++;                                                                                                \
    }                                                                                                            \
  } while (0)

static const std::string NBSP = " ";

static void test_texts() {
  // KEYS sorted by byte, so find_key's binary search finds every one of them.
  for (int i = 1; i < panel_i18n::KEY_COUNT; i++)
    EXPECT(std::strcmp(panel_i18n::KEYS[i - 1], panel_i18n::KEYS[i]) < 0);
  for (int i = 0; i < panel_i18n::KEY_COUNT; i++) {
    EXPECT(find_key(panel_i18n::KEYS[i]) == i);
    for (int l = 0; l < panel_i18n::LANG_COUNT; l++)
      EXPECT(panel_i18n::TEXTS[i][l][0] != '\0');
  }
  EXPECT(find_key("panel.nope") == -1);
  EXPECT(find_key("") == -1);

  EXPECT_EQ(T("panel.home.change", EN), "Change");
  EXPECT_EQ(T("panel.home.change", FR), "Changer");
  EXPECT_EQ(T("panel.home.change", ES), "Cambiar");
  // the card's keys the panel reads: the glossary's speeds
  EXPECT_EQ(T("common.speed.Off", FR), "Arrêt");
  EXPECT_EQ(T("common.speed.Off", ES), "Apagada");

  // The panel's language, from Panel Language's codes; anything else is English.
  EXPECT(lang_from_code("fr") == FR);
  EXPECT(lang_from_code("es") == ES);
  EXPECT(lang_from_code("en") == EN);
  EXPECT(lang_from_code("de") == EN);
  EXPECT(lang_from_code("") == EN);
  EXPECT_EQ(lang_code(ES), "es");
  set_lang(FR);
  EXPECT_EQ(T("panel.home.change"), "Changer");
  set_lang((panel_i18n::Lang) 7);
  EXPECT(current_lang == EN);
}

// Panel Theme: its codes, dark for anything else, and two palettes that differ where it shows.
static void test_theme() {
  EXPECT(theme_from_code("light") == LIGHT);
  EXPECT(theme_from_code("dark") == DARK);
  EXPECT(theme_from_code("sepia") == DARK);
  EXPECT(theme_from_code("") == DARK);
  EXPECT_EQ(theme_code(LIGHT), "light");
  EXPECT_EQ(theme_code((Theme) 9), "dark");
  set_theme(LIGHT);
  EXPECT(palette().bg == PALETTES[LIGHT].bg);
  set_theme((Theme) 9);
  EXPECT(current_theme == DARK);
  for (auto field : {&Palette::bg, &Palette::card, &Palette::text, &Palette::accent})
    EXPECT(PALETTES[DARK].*field != PALETTES[LIGHT].*field);
}

static std::string missed;
static void test_tr_prefix() {
  on_missing = [](const char *key) { missed = key; };
  EXPECT_EQ(tr_prefix("common.speed.", "Medium", FR), "Moyenne");
  EXPECT(missed.empty());
  // An unknown code shows as itself, never as an empty line, and is reported.
  EXPECT_EQ(tr_prefix("common.speed.", "Turbo", FR), "Turbo");
  EXPECT_EQ(missed, "common.speed.Turbo");
  on_missing = nullptr;
  EXPECT_EQ(tr_prefix("common.speed.", "unknown", EN), "unknown");
}

static void test_fill() {
  EXPECT_EQ(fill("{a} and {b}", {{"a", "1"}, {"b", "2"}}), "1 and 2");
  EXPECT_EQ(fill("{a}{a}", {{"a", "x"}}), "xx");
  // an unknown placeholder, an unclosed brace and a lone } stay as they are (i18n.js does the same)
  EXPECT_EQ(fill("{a} {zz}", {{"a", "1"}}), "1 {zz}");
  EXPECT_EQ(fill("x {a", {{"a", "1"}}), "x {a");
  EXPECT_EQ(fill("} {}", {}), "} {}");
  EXPECT_EQ(fill("", {{"a", "1"}}), "");
}

static void test_formats() {
  EXPECT_EQ(number(25.94f, 1, EN), "25.9");
  EXPECT_EQ(number(25.94f, 1, FR), "25,9");
  EXPECT_EQ(number(25.94f, 1, ES), "25,9");
  EXPECT_EQ(number(-3.25f, 1, FR), "-3,2");
  EXPECT_EQ(number(-0.04f, 1, EN), "0.0");  // no « -0.0 »
  EXPECT_EQ(number(1234.4f, 0, FR), "1234");
  EXPECT_EQ(number(NAN, 1, EN), "—");
  EXPECT_EQ(number(INFINITY, 1, FR), "—");

  EXPECT_EQ(quantity(25.94f, 1, "°C", FR), "25,9" + NBSP + "°C");
  EXPECT_EQ(quantity(120.0f, 0, "L", EN), "120" + NBSP + "L");
  EXPECT_EQ(quantity(NAN, 1, "°C", ES), "—");  // the unit goes with the number

  // 24-hour clock in every language
  EXPECT_EQ(clock(7 * 60 + 5, EN), "07:05");
  EXPECT_EQ(clock(16 * 60, FR), "16:00");
  EXPECT_EQ(clock(23 * 60 + 59, ES), "23:59");
  EXPECT_EQ(clock(24 * 60 + 10, EN), "00:10");
  EXPECT_EQ(clock(-1, FR), "—");

  // whole minutes, rounded up: a running override never reads « 0 min »
  EXPECT_EQ(duration(0, EN), "0\u00a0min");
  EXPECT_EQ(duration(1, EN), "1\u00a0min");
  EXPECT_EQ(duration(59, FR), "1\u00a0min");
  EXPECT_EQ(duration(45 * 60, ES), "45\u00a0min");
  EXPECT_EQ(duration(3600, EN), "1\u00a0h");
  EXPECT_EQ(duration(3601, EN), "1\u00a0h\u00a01\u00a0min");
  EXPECT_EQ(duration(72 * 60, FR), "1\u00a0h\u00a012\u00a0min");
  EXPECT_EQ(duration(120 * 60, ES), "2\u00a0h");
}

static void test_override_time() {
  // Auto: the firmware's stamp is 0
  OverrideTime t = override_time(0, 5000, 60);
  EXPECT(!t.active && !t.limited);
  // no time limit (Manual Override Timeout 0)
  t = override_time(1000, 5000, 0);
  EXPECT(t.active && !t.limited);
  // 2 h started 48 min ago: 72 min left
  t = override_time(1000, 1000 + 48u * 60000u, 120);
  EXPECT(t.active && t.limited && t.left_s == 72u * 60u);
  // due (the firmware's 30 s tick is about to return to Auto)
  t = override_time(1000, 1000 + 121u * 60000u, 120);
  EXPECT(t.limited && t.left_s == 0);
  // millis() rolled over since the stamp
  t = override_time(0xFFFFFFF0u, 0x10u, 30);
  EXPECT(t.limited && t.left_s == (30u * 60000u - 0x20u) / 1000u);

  EXPECT(minute_after(15 * 60, 30, 1800) == 15 * 60 + 30);
  EXPECT(minute_after(23 * 60 + 50, 0, 1200) == 10);  // past midnight
  EXPECT(minute_after(-1, 0, 60) == -1);
}

static void test_modes() {
  Mode m;
  EXPECT(mode_from_option("Medium", m) && m == MEDIUM);
  EXPECT(mode_from_option("Auto", m) && m == AUTO);
  EXPECT(!mode_from_option("medium", m) && m == AUTO);
  EXPECT_EQ(mode_option(OFF), "Off");
  EXPECT_EQ(mode_label(AUTO, FR), "Auto");
  EXPECT_EQ(mode_label(OFF, FR), "Arrêt");
  EXPECT_EQ(mode_label(HIGH, ES), "Alta");

  // the mode card: manual with a limit, at 14:20:00, 72 min left
  OverrideTime limited{true, true, 72u * 60u};
  // (the speed itself shows above it, in large type)
  EXPECT_EQ(mode_line(HIGH, "High", -1, limited, 14 * 60 + 20, 0, EN), "Manual · 1\u00a0h\u00a012\u00a0min left · back to Auto at 15:32");
  EXPECT_EQ(mode_line(HIGH, "High", -1, limited, 14 * 60 + 20, 0, FR), "Manuel · encore 1\u00a0h\u00a012\u00a0min · retour en Auto à 15:32");
  EXPECT_EQ(mode_line(HIGH, "High", -1, limited, -1, 0, EN), "Manual · 1\u00a0h\u00a012\u00a0min left · back to Auto at —");
  // manual with no time limit
  OverrideTime never{true, false, 0};
  EXPECT_EQ(mode_line(MEDIUM, "Medium", -1, never, 600, 0, EN), "Manual, no time limit. Ends on Auto or a restart.");
  EXPECT_EQ(mode_line(OFF, "Off", -1, never, 600, 0, ES), "Manual, sin límite de tiempo. Termina con Auto o al reiniciar.");
  // Auto: the plan's speed now, and until when the next change is known
  OverrideTime none{false, false, 0};
  EXPECT_EQ(mode_line(AUTO, "Medium", 16 * 60, none, 600, 0, EN), "Plan: Medium until 16:00");
  EXPECT_EQ(mode_line(AUTO, "Medium", 16 * 60, none, 600, 0, FR), "Plan : Moyenne jusqu'à 16:00");
  EXPECT_EQ(mode_line(AUTO, "Off", -1, none, 600, 0, EN), "Plan: Off");
}

static void test_sheet() {
  Sheet s;
  EXPECT(!s.is_open());
  s.choose_mode(HIGH);  // closed: nothing staged
  EXPECT(s.mode() == AUTO);

  // Opens on Auto: « For » is disabled, the plan decides, Apply writes Manual Override only.
  s.open(AUTO, 60);
  EXPECT(s.is_open() && s.mode() == AUTO && !s.minutes_enabled() && s.minutes_choice() == -1);
  EXPECT(s.hint() == Hint::AUTO);
  EXPECT_EQ(s.hint_text(600, 0, EN), "The plan and freeze protection decide the speed.");
  s.choose_minutes(30);  // ignored in Auto
  EXPECT(s.minutes() == 60);
  Writes w = s.apply();
  EXPECT(!s.is_open() && !w.set_timeout);
  EXPECT_EQ(w.override_option, "Auto");

  // Opens on the current mode and timeout; a speed for a while: until HH:MM.
  s.open(HIGH, 60);
  EXPECT(s.mode() == HIGH && s.minutes_enabled() && s.minutes_choice() == 1);
  EXPECT(s.hint() == Hint::UNTIL);
  EXPECT_EQ(s.hint_text(14 * 60 + 20, 0, EN), "High until 15:20, then back to Auto");
  EXPECT_EQ(s.hint_text(14 * 60 + 20, 0, FR), "Haute jusqu'à 15:20, puis retour en Auto");
  EXPECT_EQ(s.hint_text(-1, 0, EN), "High for 1\u00a0h, then back to Auto");  // no clock yet

  // Never: a restart returns to Auto; Off and Never: filtration stays off.
  s.choose_minutes(0);
  EXPECT(s.hint() == Hint::NEVER && s.minutes_choice() == 3);
  EXPECT_EQ(s.hint_text(600, 0, EN), "No time limit. A restart returns to Auto.");
  s.choose_mode(OFF);
  EXPECT(s.hint() == Hint::OFF_NEVER);
  EXPECT_EQ(s.hint_text(600, 0, EN), std::string(T("panel.sheet.hint.off_never", EN)));
  s.choose_minutes(120);
  EXPECT(s.hint() == Hint::OFF_UNTIL);
  EXPECT_EQ(s.hint_text(23 * 60, 0, ES), "Apagada hasta las 01:00. El antiheladas sigue arrancando la bomba.");
  EXPECT_EQ(s.hint_text(-1, 0, EN), "Off for 2\u00a0h. Freeze protection still starts the pump.");  // no clock yet

  // Apply: the timeout first, then the override.
  w = s.apply();
  EXPECT(w.set_timeout && w.timeout_min == 120);
  EXPECT_EQ(w.override_option, "Off");

  // A timeout « For » doesn't offer (90, set from the page): no choice lit, Apply keeps it.
  s.open(LOW, 90);
  EXPECT(s.minutes_choice() == -1 && s.hint() == Hint::UNTIL);
  w = s.apply();
  EXPECT(w.set_timeout && w.timeout_min == 90);
  EXPECT_EQ(w.override_option, "Low");

  // Switching to Auto keeps the staged minutes for when a speed is picked again.
  s.open(MEDIUM, 30);
  s.choose_mode(AUTO);
  EXPECT(!s.minutes_enabled() && s.minutes_choice() == -1);
  s.choose_mode(MEDIUM);
  EXPECT(s.minutes_choice() == 0);

  // Cancel and sleep discard what is staged; the next open starts from the controller again.
  s.discard();
  EXPECT(!s.is_open());
  s.open(AUTO, 0);
  EXPECT(s.mode() == AUTO && s.minutes() == 0);
}

static void test_touch_guard() {
  const uint32_t MIN = 60u * 1000u;
  TouchGuard g;
  // four touches in a minute: counted, no burst yet
  for (uint32_t i = 0; i < 4; i++)
    EXPECT(!g.ignored(1000 + i * 10000));
  EXPECT(g.count() == 4 && !g.in_burst());
  // the fifth within ten minutes starts a burst, reported once
  EXPECT(g.ignored(1000 + 5 * MIN));
  EXPECT(g.in_burst());
  EXPECT(!g.ignored(1000 + 6 * MIN));
  EXPECT(g.count() == 6);
  // they slow down: the burst ends, and a new one is reported again
  EXPECT(!g.ignored(1000 + 30 * MIN));
  EXPECT(!g.in_burst());
  for (uint32_t i = 1; i < 4; i++)
    EXPECT(!g.ignored(1000 + 30 * MIN + i * 1000));
  EXPECT(g.ignored(1000 + 31 * MIN));
  // a person waking the screen every few minutes never makes one
  TouchGuard person;
  for (uint32_t i = 0; i < 20; i++)
    EXPECT(!person.ignored(i * 3 * MIN));
  EXPECT(person.count() == 20);
  // millis() rolls over in the middle of a burst
  TouchGuard roll;
  for (uint32_t i = 0; i < 4; i++)
    roll.ignored(0xFFFFFFFFu - 2 * MIN + i * 1000);
  EXPECT(roll.ignored(MIN));
}

static void test_valid_pin() {
  EXPECT(valid_pin("0000"));
  EXPECT(valid_pin("1234"));
  EXPECT(valid_pin("9876"));
  EXPECT(!valid_pin(""));  // off is "", but it is no PIN
  EXPECT(!valid_pin("123"));
  EXPECT(!valid_pin("12345"));
  EXPECT(!valid_pin("12a4"));
  EXPECT(!valid_pin("12 4"));
  EXPECT(!valid_pin("-123"));
  EXPECT(!valid_pin("١٢٣٤"));  // Arabic-Indic digits: not ASCII
  EXPECT(!valid_pin(std::string_view("12\0" "4", 4)));  // a NUL inside is no digit
}

static void test_pin_lock_seconds() {
  using G = PinGuard;
  for (uint32_t n = 0; n < 5; n++)
    EXPECT(G::lock_seconds(n) == 0);
  EXPECT(G::lock_seconds(5) == 30);
  EXPECT(G::lock_seconds(6) == 60);
  EXPECT(G::lock_seconds(7) == 120);
  EXPECT(G::lock_seconds(8) == 240);
  EXPECT(G::lock_seconds(9) == 480);
  EXPECT(G::lock_seconds(10) == 900);  // 960 s, capped at 15 min
  EXPECT(G::lock_seconds(11) == 900);
  EXPECT(G::lock_seconds(100) == 900);
  EXPECT(G::lock_seconds(UINT32_MAX) == 900);
}

static void test_pin_guard() {
  const uint32_t S = 1000;
  using R = PinGuard::Result;
  PinGuard g;
  EXPECT(!g.unlocked());
  EXPECT(g.needs_pin("1234"));
  EXPECT(!g.needs_pin(""));      // no PIN: nothing to ask
  EXPECT(!g.needs_pin("12ab"));  // a corrupt value is no PIN either
  // four wrong PINs: no lock, each is just wrong
  for (int i = 0; i < 4; i++)
    EXPECT(g.submit("0000", "1234", 10 * S + i) == R::WRONG);
  EXPECT(g.left_s(10 * S) == 0);
  EXPECT(g.wrong_in_a_row() == 4);
  // the fifth locks for 30 s
  EXPECT(g.submit("0000", "1234", 20 * S) == R::LOCKED);
  EXPECT(g.left_s(20 * S) == 30);
  EXPECT(g.left_s(20 * S + 1) == 30);  // rounded up: never « 0 s » while it runs
  EXPECT(g.left_s(49 * S) == 1);
  // during the lock even the right PIN is refused, and doesn't count
  EXPECT(g.submit("1234", "1234", 25 * S) == R::REFUSED);
  EXPECT(g.submit("0000", "1234", 25 * S) == R::REFUSED);
  EXPECT(!g.unlocked());
  EXPECT(g.wrong_in_a_row() == 5);
  EXPECT(!g.lock_ended(49 * S));
  // it runs out at 30 s: reported once
  EXPECT(g.left_s(50 * S) == 0);
  EXPECT(g.lock_ended(50 * S));
  EXPECT(!g.lock_ended(50 * S));
  // one more wrong PIN doubles it, and so on up to 15 min
  EXPECT(g.submit("0000", "1234", 60 * S) == R::LOCKED);
  EXPECT(g.left_s(60 * S) == 60);
  EXPECT(g.submit("0000", "1234", 120 * S) == R::LOCKED);  // after it ran out, with no report in between
  EXPECT(g.left_s(120 * S) == 120);
  EXPECT(g.submit("0000", "1234", 240 * S) == R::LOCKED);
  EXPECT(g.left_s(240 * S) == 240);
  EXPECT(g.submit("0000", "1234", 480 * S) == R::LOCKED);
  EXPECT(g.left_s(480 * S) == 480);
  EXPECT(g.submit("0000", "1234", 960 * S) == R::LOCKED);
  EXPECT(g.left_s(960 * S) == 900);  // capped at 15 min
  EXPECT(g.submit("0000", "1234", 1860 * S) == R::LOCKED);
  EXPECT(g.left_s(1860 * S) == 900);
  // the right PIN, once the lock has run out, unlocks and resets the count
  EXPECT(g.submit("1234", "1234", 2760 * S) == R::OPENED);
  EXPECT(g.unlocked());
  EXPECT(!g.needs_pin("1234"));
  EXPECT(g.wrong_in_a_row() == 0);
  EXPECT(g.left_s(2760 * S) == 0);
  // sleep relocks; the count restarted from zero: four wrong PINs and a right one before any lock
  g.relock();
  EXPECT(!g.unlocked());
  EXPECT(g.needs_pin("1234"));
  for (int i = 0; i < 4; i++)
    EXPECT(g.submit("1111", "1234", 3000 * S) == R::WRONG);
  EXPECT(g.submit("1234", "1234", 3000 * S) == R::OPENED);
  EXPECT(g.wrong_in_a_row() == 0);
}

static void test_pin_guard_sleep_keeps_the_count() {
  const uint32_t S = 1000;
  using R = PinGuard::Result;
  PinGuard g;
  for (int i = 0; i < 4; i++)
    g.submit("0000", "1234", i * S);
  g.relock();  // the screen sleeps: no way to start over
  EXPECT(g.wrong_in_a_row() == 4);
  EXPECT(g.submit("0000", "1234", 100 * S) == R::LOCKED);
  g.relock();  // asleep during the lock: it keeps running
  EXPECT(g.left_s(110 * S) == 20);
  EXPECT(g.submit("1234", "1234", 110 * S) == R::REFUSED);
}

static void test_pin_guard_rollover() {
  // millis() rolls over in the middle of a lock
  PinGuard g;
  for (int i = 0; i < 4; i++)
    g.submit("0000", "1234", 0xFFFFFFFFu - 40000u);
  EXPECT(g.submit("0000", "1234", 0xFFFFFFFFu - 10000u) == PinGuard::Result::LOCKED);  // 10 s before the rollover
  EXPECT(g.left_s(0xFFFFFFFFu - 10000u) == 30);
  EXPECT(g.left_s(5000u) == 15);  // 15 s past it: 25 s elapsed
  EXPECT(g.left_s(20000u) == 0);
  EXPECT(g.lock_ended(20000u));
}

static void test_pin_pad() {
  PinPad pad;
  EXPECT(!pad.is_open());
  EXPECT(!pad.push('1'));  // closed: nothing is typed
  pad.open();
  EXPECT(pad.is_open() && pad.count() == 0 && pad.message() == PinMessage::PROMPT);
  EXPECT(pad.push('1') && pad.push('2'));
  EXPECT(pad.count() == 2 && pad.digits() == "12");
  pad.pop();
  EXPECT(pad.digits() == "1");
  EXPECT(!pad.push('x'));  // not a digit
  EXPECT(!pad.push(' '));
  EXPECT(pad.push('3') && pad.push('4') && pad.push('5'));
  EXPECT(pad.full() && pad.digits() == "1345");
  EXPECT(!pad.push('6'));  // a fifth is ignored
  EXPECT(pad.digits() == "1345");
  // a wrong PIN: the digits go, the message says so; typing again clears it
  pad.reject(PinMessage::WRONG);
  EXPECT(pad.count() == 0 && pad.message() == PinMessage::WRONG);
  pad.pop();  // delete on an empty pad is harmless
  EXPECT(pad.message() == PinMessage::WRONG);
  EXPECT(pad.push('9'));
  EXPECT(pad.message() == PinMessage::PROMPT);
  // Cancel, sleep: closed and empty
  pad.close();
  EXPECT(!pad.is_open() && pad.count() == 0);
  pad.open();
  EXPECT(pad.count() == 0);  // a half-typed PIN never comes back
}

static void test_pin_texts() {
  EXPECT_EQ(pin_message(PinMessage::PROMPT, 0, EN), T("panel.pin.prompt", EN));
  EXPECT_EQ(pin_message(PinMessage::WRONG, 0, FR), T("panel.pin.wrong", FR));
  EXPECT_EQ(pin_message(PinMessage::LOCKED, 30, EN), "Too many wrong PINs. Try again in 30 s.");
  EXPECT_EQ(pin_message(PinMessage::LOCKED, 59, EN), "Too many wrong PINs. Try again in 59 s.");
  EXPECT_EQ(pin_message(PinMessage::LOCKED, 61, FR), "Trop de codes incorrects. Réessayez dans 2" + NBSP + "min.");
  EXPECT_EQ(pin_message(PinMessage::LOCKED, 900, ES), "Demasiados PIN incorrectos. Vuelva a intentarlo en 15" + NBSP + "min.");
  EXPECT_EQ(lock_left_text(1, EN), "1 s");
  EXPECT_EQ(lock_left_text(60, EN), "1" + NBSP + "min");
}

static void test_shake() {
  EXPECT(shake_offset(0) == 0);
  EXPECT(shake_offset(1000) == 0);
  EXPECT(shake_offset(-5) == 0);
  EXPECT(shake_offset(2000) == 0);
  int peak = 0;
  for (int i = 0; i <= 1000; i++)
    peak = std::max(peak, std::abs(shake_offset(i)));
  EXPECT(peak > 5 && peak <= 14);            // it moves, and stays within the dots' row
  EXPECT(std::abs(shake_offset(990)) <= 1);  // and dies out
}

static void test_uptime() {
  EXPECT_EQ(uptime_text(90, EN), "2\u00a0min");
  EXPECT_EQ(uptime_text(3 * 3600 + 60, EN), "3\u00a0h\u00a01\u00a0min");
  EXPECT_EQ(uptime_text(24 * 3600, EN), "1 d 0 h");
  EXPECT_EQ(uptime_text(3 * 86400 + 4 * 3600 + 59 * 60, FR), "3 j 4 h");
  EXPECT_EQ(uptime_text(NAN, ES), "—");
}

static void test_fill_month() {
  // this month's closed days plus today
  EXPECT(fill_month(202611, 950, 40, 202611) == 990.0f);
  // the first of the month, or a record that stops before it: today alone
  EXPECT(fill_month(202610, 950, 40, 202611) == 40.0f);
  EXPECT(fill_month(0, UINT32_MAX, 40, 202611) == 40.0f);
  // Fill Meter off, no clock, or this month unknown in the record
  EXPECT(std::isnan(fill_month(202611, 950, NAN, 202611)));
  EXPECT(std::isnan(fill_month(202611, 950, 40, 0)));
  EXPECT(std::isnan(fill_month(202611, UINT32_MAX, 40, 202611)));
}

static void test_freeze() {
  EXPECT(freeze_active(2.5f, 3.0f));
  EXPECT(!freeze_active(3.0f, 3.0f));
  EXPECT(!freeze_active(NAN, 3.0f));  // a dead probe never forces Low
}

static void test_status_texts() {
  EXPECT_EQ(update_text("up_to_date", EN), "Up to date");
  EXPECT_EQ(update_text("pending:override", FR), T("panel.status.update.pending.override", FR));
  EXPECT_EQ(update_text("error:install", ES), T("panel.status.update.error.install", ES));
  EXPECT_EQ(update_text("", EN), "—");
  EXPECT_EQ(update_text("rebooting", EN), "rebooting");  // a newer firmware's code: shown as it is
  EXPECT_EQ(setup_text("configured", EN), "Complete");
  EXPECT_EQ(setup_text("wifi,probes", EN), "Still to do: Wi-Fi, pool probe");
  EXPECT_EQ(setup_text("page_password", FR), "Reste à faire : mot de passe");
  EXPECT_EQ(setup_text("", ES), "—");
}

int main() {
  test_uptime();
  test_fill_month();
  test_freeze();
  test_status_texts();
  test_texts();
  test_theme();
  test_tr_prefix();
  test_fill();
  test_formats();
  test_override_time();
  test_modes();
  test_sheet();
  test_touch_guard();
  test_valid_pin();
  test_pin_lock_seconds();
  test_pin_guard();
  test_pin_guard_sleep_keeps_the_count();
  test_pin_guard_rollover();
  test_pin_pad();
  test_pin_texts();
  test_shake();
  if (failures != 0) {
    std::printf("panel_ui_test: %d failure(s)\n", failures);
    return 1;
  }
  std::printf("panel_ui_test: ok\n");
  return 0;
}
