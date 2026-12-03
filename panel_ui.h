#pragma once
// Pure helpers for the touch panel (local-panel.yaml, docs/plans/s3-panel.md): its texts, the pump-mode sheet, the
// time an override has left, the number, clock and duration formats of each language, the counter of touches
// ignored while the screen sleeps, and the screen PIN (its format, its pad and its lockout). No ESPHome header on purpose: tools/tests/panel_ui_test.cpp compiles this file
// on the host (`make firmware-test`), and the preview (tools/panel-preview/) runs it as the board does.
//
// Texts. Every text the panel draws comes from panel_i18n.h, generated from i18n-panel/{en,fr,es}.json and the
// card's keys the panel uses (`make panel-i18n`; .claude/rules/translations.md). Never a literal:
//   T("panel.home.change")             the text in the panel's language (set_lang), as a const char *
//   T("panel.home.change", lang)       in a given language
//   fill(T("panel.sheet.hint.until"), {{"speed", s}, {"time", t}})   its {placeholders} filled
//   tr_prefix("common.speed.", code)   a key built at run time (a firmware code): the code itself when the
//                                      key is missing, never an empty line, and on_missing hears of it
// A literal key is checked at compile time (Key): one that isn't in panel_i18n.h doesn't build.
//
// The sheet writes what the dashboard writes (docs/plans/s3-panel.md, Decisions): Manual Override Timeout first,
// then Manual Override; Auto writes Manual Override only. Nothing here decides how long an override lasts: the
// firmware's expiry does, from override_since_ms and the timeout, which override_time() reads the same way.

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <string>
#include <string_view>
#include <utility>

#include "panel_i18n.h"

namespace panel_ui {

using panel_i18n::Lang;

// ------------------------------------------------------------------ theme

/// The panel's colours, as Panel Theme (the `panel_theme` global) picks them: dark (the design note's mock: a dark
/// glass reads best in the box's shade and lights the room least at night) or light (for a screen in daylight).
/// local-panel.yaml's panel_apply_theme sets them on its styles and widgets, and panel_refresh draws what changes
/// with the state (the Wi-Fi symbol, « For ») from them.
enum Theme : uint8_t { DARK = 0, LIGHT = 1, THEME_COUNT };

struct Palette {
  uint32_t bg;         // the screens
  uint32_t bar;        // the status bar
  uint32_t card;       // a card, a tile, a button
  uint32_t button;     // a button on a card, a pressed button
  uint32_t text;
  uint32_t dim;        // names, units, the mode line
  uint32_t accent;     // Change, Apply, a chosen option, the Wi-Fi symbol
  uint32_t on_accent;  // text on the accent
  uint32_t amber;      // manual: the mode card's edge, the sheet's hint
  uint32_t off;        // no Wi-Fi, « For » in Auto
};

inline constexpr Palette PALETTES[THEME_COUNT] = {
    {0x12181B, 0x0B1012, 0x1E272B, 0x2B373C, 0xEEF4F5, 0x8DA2A6, 0x4FC3D0, 0x04191C, 0xFFB23E, 0x46555A},
    {0xE9EEF0, 0xFFFFFF, 0xFFFFFF, 0xD5DEE1, 0x15222A, 0x56686E, 0x0B7F8C, 0xFFFFFF, 0xB36200, 0xA9B6BA},
};

/// Panel Theme's options: codes, never shown (the page and the panel's users see « Dark » / « Light »).
inline constexpr const char *THEME_CODES[THEME_COUNT] = {"dark", "light"};

inline Theme current_theme = DARK;

inline const char *theme_code(Theme theme) { return THEME_CODES[theme < THEME_COUNT ? theme : DARK]; }

/// The theme of a code; dark for anything else.
inline Theme theme_from_code(std::string_view code) {
  for (int i = 0; i < THEME_COUNT; i++)
    if (code == THEME_CODES[i])
      return (Theme) i;
  return DARK;
}

inline void set_theme(Theme theme) { current_theme = theme < THEME_COUNT ? theme : DARK; }

inline const Palette &palette() { return PALETTES[current_theme]; }

// ------------------------------------------------------------------ texts

/// Never defined, never called at run time: Key's lookup calls it for a key that isn't in panel_i18n.h, which is
/// no constant expression, so the build stops there with this name in the error (the firmware builds without
/// exceptions, so no throw).
void no_such_key_in_panel_i18n_h();

/// A key of panel_i18n.h, looked up at compile time: a literal key that isn't there is a compile error.
struct Key {
  uint16_t index;
  consteval Key(const char *key) : index(find(key)) {}  // implicit, so a literal key reads as in the card

 private:
  static consteval uint16_t find(std::string_view key) {
    for (int i = 0; i < panel_i18n::KEY_COUNT; i++)
      if (key == panel_i18n::KEYS[i])
        return (uint16_t) i;
    // Add the key to i18n-panel/en.json (and fr, es), then run `make panel-i18n`.
    no_such_key_in_panel_i18n_h();
    return 0;
  }
};

/// The panel's language, as Panel Language (the `panel_lang` global) sets it.
inline Lang current_lang = panel_i18n::EN;

/// A language's code (en, fr, es): Panel Language's options.
inline const char *lang_code(Lang lang) { return panel_i18n::LANG_CODES[lang]; }

/// The language of a code; English for anything else.
inline Lang lang_from_code(std::string_view code) {
  for (int i = 0; i < panel_i18n::LANG_COUNT; i++)
    if (code == panel_i18n::LANG_CODES[i])
      return (Lang) i;
  return panel_i18n::EN;
}

inline void set_lang(Lang lang) { current_lang = lang < panel_i18n::LANG_COUNT ? lang : panel_i18n::EN; }

inline const char *T(Key key, Lang lang) { return panel_i18n::TEXTS[key.index][lang]; }
inline const char *T(Key key) { return T(key, current_lang); }

/// Called with the key when tr_prefix finds none (local-panel.yaml logs it; the preview's check fails on it).
inline void (*on_missing)(const char *key) = nullptr;

/// The index of a key built at run time, or -1. KEYS is sorted (the generator sorts it by byte).
inline int find_key(const std::string &key) {
  int lo = 0, hi = panel_i18n::KEY_COUNT - 1;
  while (lo <= hi) {
    int mid = (lo + hi) / 2;
    int c = std::strcmp(panel_i18n::KEYS[mid], key.c_str());
    if (c == 0)
      return mid;
    if (c < 0)
      lo = mid + 1;
    else
      hi = mid - 1;
  }
  return -1;
}

/// The text of `prefix` + `code` (a key built from a firmware code: common.speed.Low), or the code itself.
inline std::string tr_prefix(const char *prefix, const std::string &code, Lang lang) {
  std::string key = std::string(prefix) + code;
  int i = find_key(key);
  if (i >= 0)
    return panel_i18n::TEXTS[i][lang];
  if (on_missing != nullptr)
    on_missing(key.c_str());
  return code;
}
inline std::string tr_prefix(const char *prefix, const std::string &code) { return tr_prefix(prefix, code, current_lang); }

using Vars = std::initializer_list<std::pair<const char *, std::string>>;

/// `text` with each {name} replaced by its value in `vars`; an unknown one is left as it is (as i18n.js does).
inline std::string fill(const char *text, Vars vars) {
  std::string out;
  for (const char *p = text; *p != '\0'; p++) {
    if (*p == '{') {
      const char *end = std::strchr(p + 1, '}');
      if (end != nullptr) {
        std::string_view name(p + 1, (size_t) (end - p - 1));
        const std::string *value = nullptr;
        for (const auto &v : vars)
          if (name == v.first)
            value = &v.second;
        if (value != nullptr) {
          out += *value;
          p = end;
          continue;
        }
      }
    }
    out += *p;
  }
  return out;
}

// ------------------------------------------------------------------ formats

/// « — »: what a reading the controller doesn't have shows.
inline std::string unknown(Lang lang) { return T("panel.fmt.unknown", lang); }

/// `value` with `decimals` decimals and the language's decimal separator (25.9, 25,9), or « — » when it isn't a
/// number (an unconnected probe reads NaN). No thousands separator: the panel's numbers stay short.
inline std::string number(float value, int decimals, Lang lang) {
  if (!std::isfinite(value))
    return unknown(lang);
  char buf[32];
  std::snprintf(buf, sizeof buf, "%.*f", decimals, (double) value);
  std::string s = buf;
  if (s[0] == '-' && s.find_first_not_of("-0.") == std::string::npos)
    s.erase(0, 1);  // -0.0 reads 0.0
  size_t dot = s.find('.');
  if (dot != std::string::npos)
    s.replace(dot, 1, T("panel.fmt.decimal_sep", lang));
  return s;
}

/// A number and its unit, with the language's spacing (« 25,9 °C », « 120 L »), or « — » alone.
inline std::string quantity(float value, int decimals, const char *unit, Lang lang) {
  if (!std::isfinite(value))
    return unknown(lang);
  return fill(T("panel.fmt.quantity", lang), {{"value", number(value, decimals, lang)}, {"unit", unit}});
}

/// A minute of the day as a 24-hour clock in every language (« 07:05 », « 16:00 »), or « — » when negative
/// (no clock yet).
inline std::string clock(int minute_of_day, Lang lang) {
  if (minute_of_day < 0)
    return unknown(lang);
  minute_of_day %= 24 * 60;
  char buf[8];
  std::snprintf(buf, sizeof buf, "%02d:%02d", minute_of_day / 60, minute_of_day % 60);
  return buf;
}

/// A duration in whole minutes, rounded up so a running override never reads « 0 min »: « 1 h 12 min », « 2 h »,
/// « 45 min ».
inline std::string duration(uint32_t seconds, Lang lang) {
  uint32_t minutes = (seconds + 59) / 60;
  std::string h = std::to_string(minutes / 60), m = std::to_string(minutes % 60);
  if (minutes < 60)
    return fill(T("panel.fmt.min", lang), {{"m", m}});
  if (minutes % 60 == 0)
    return fill(T("panel.fmt.h", lang), {{"h", h}});
  return fill(T("panel.fmt.h_min", lang), {{"h", h}, {"m", m}});
}

/// How long the controller has been running (Uptime): duration()'s minutes and hours, then « 3 d 4 h » (the card's
/// words) from a day on.
inline std::string uptime_text(float seconds, Lang lang) {
  if (!std::isfinite(seconds) || seconds < 0)
    return unknown(lang);
  uint32_t s = (uint32_t) seconds;
  if (s < 24u * 3600u)
    return duration(s, lang);
  return fill(T("card.fw.uptime_d", lang), {{"d", std::to_string(s / 86400u)}, {"h", std::to_string(s / 3600u % 24u)}});
}

// ------------------------------------------------------------------ readings

/// Fill this month, in litres: this month's closed days (Fill Water Months' record, pool-controller.yaml: `month0`
/// is fill_months[0], the closed days of month `months_key`, YYYYMM, 0 = no record yet) plus today's litres, as
/// Fill Water Months shows this month. NaN when today's isn't known (Fill Meter off) or this month's record is.
/// `this_month` is YYYYMM by the clock, 0 without one: then today alone can't be placed, so NaN.
inline float fill_month(uint32_t months_key, uint32_t month0, float today_l, uint32_t this_month) {
  if (!std::isfinite(today_l) || this_month == 0)
    return NAN;
  if (months_key != this_month)  // no day of this month closed yet (or no record at all): today alone
    return today_l;
  if (month0 == UINT32_MAX)
    return NAN;
  return (float) month0 + today_l;
}

/// Freeze protection forces Low now: the firmware's own test (pool-controller.yaml, evaluate_speed), the pool's
/// water below Freeze Protection Temperature. An unknown reading never does.
inline bool freeze_active(float water_c, float threshold_c) { return water_c < threshold_c; }

// ------------------------------------------------------------------ the status screen

/// Update Status's code (updates.h, status_text: `installing`, `pending:override`, `error:check`…) as a text:
/// panel.status.update.<code>, the `:` as a `.`. « — » before the first status.
inline std::string update_text(const std::string &code, Lang lang) {
  if (code.empty())
    return unknown(lang);
  std::string key = code;
  for (auto &c : key)
    if (c == ':')
      c = '.';
  return tr_prefix("panel.status.update.", key, lang);
}

/// Setup State's code (device-settings.yaml): `configured`, or what is still missing, comma-separated
/// (`page_password,wifi,position,probes,api_key`), as « Still to do: page password, Wi-Fi network ».
inline std::string setup_text(const std::string &code, Lang lang) {
  if (code.empty())
    return unknown(lang);
  if (code == "configured")
    return T("panel.status.setup.configured", lang);
  std::string items;
  size_t start = 0;
  while (start <= code.size()) {
    size_t end = code.find(',', start);
    if (end == std::string::npos)
      end = code.size();
    if (end > start) {
      if (!items.empty())
        items += ", ";
      items += tr_prefix("panel.status.setup.item.", code.substr(start, end - start), lang);
    }
    start = end + 1;
  }
  return fill(T("panel.status.setup.missing", lang), {{"items", items}});
}

// ------------------------------------------------------------------ the override's time

/// What the mode card says about the current override.
struct OverrideTime {
  bool active;      // a Manual Override other than Auto is running
  bool limited;     // Manual Override Timeout > 0: it ends on its own
  uint32_t left_s;  // seconds left when limited (0 once due: the firmware's 30 s tick returns to Auto)
};

/// From the firmware's own stamp (override_since_ms, 0 in Auto), millis() and Manual Override Timeout, as its
/// expiry and « Manual Override Ends At » read them. Unsigned arithmetic, so millis()'s rollover is harmless.
inline OverrideTime override_time(uint32_t since_ms, uint32_t now_ms, float timeout_min) {
  OverrideTime t{since_ms != 0, false, 0};
  if (!t.active || !(timeout_min > 0))
    return t;
  t.limited = true;
  uint32_t timeout_ms = (uint32_t) (timeout_min * 60000.0f);
  uint32_t elapsed_ms = now_ms - since_ms;
  t.left_s = elapsed_ms >= timeout_ms ? 0 : (timeout_ms - elapsed_ms) / 1000;
  return t;
}

/// The minute of the day `left_s` seconds after now (`now_minute` of the day, `now_second` into it), as the
/// clock will read it then: « Auto at 15:32 ». -1 without a clock (now_minute < 0).
inline int minute_after(int now_minute, int now_second, uint32_t left_s) {
  if (now_minute < 0)
    return -1;
  uint32_t at = (uint32_t) now_minute * 60u + (uint32_t) now_second + left_s;
  return (int) (at / 60u % (24u * 60u));
}

// ------------------------------------------------------------------ the pump mode

/// Manual Override's options, in its order. Their codes are the select's options, never translated.
enum Mode : uint8_t { AUTO = 0, OFF, LOW, MEDIUM, HIGH, MODE_COUNT };

inline const char *mode_option(Mode mode) {
  static const char *const OPTIONS[MODE_COUNT] = {"Auto", "Off", "Low", "Medium", "High"};
  return OPTIONS[mode < MODE_COUNT ? mode : AUTO];
}

/// The Mode of a Manual Override option; false (and Auto) for anything else.
inline bool mode_from_option(std::string_view option, Mode &mode) {
  for (int i = 0; i < MODE_COUNT; i++)
    if (option == mode_option((Mode) i)) {
      mode = (Mode) i;
      return true;
    }
  mode = AUTO;
  return false;
}

/// A mode's label: Auto, or the speed's (the card's words, the glossary's).
inline std::string mode_label(Mode mode, Lang lang) {
  if (mode == AUTO)
    return T("common.mode.auto", lang);
  return tr_prefix("common.speed.", mode_option(mode), lang);
}

/// The mode card's line, under the mode in large type.
///   Auto: the plan's speed now, and until when when the next change is known (`next_minute` ≥ 0):
///         « Plan: Medium until 16:00 ».
///   Manual: « Manual · 1 h 12 min left · back to Auto at 15:32 », or « Manual, no time limit. … ».
/// `speed` is the speed now, as a code (Off, Low, Medium, High); `now_minute` < 0 without a clock.
inline std::string mode_line(Mode mode, const std::string &speed, int next_minute, const OverrideTime &t, int now_minute,
                             int now_second, Lang lang) {
  if (mode == AUTO) {
    std::string speed_label = tr_prefix("common.speed.", speed, lang);
    if (next_minute < 0)
      return fill(T("panel.home.auto_now", lang), {{"speed", speed_label}});
    return fill(T("panel.home.auto_until", lang), {{"speed", speed_label}, {"time", clock(next_minute, lang)}});
  }
  if (!t.limited)
    return T("panel.home.manual_never", lang);
  return fill(T("panel.home.manual_left", lang),
              {{"left", duration(t.left_s, lang)},
               {"time", clock(minute_after(now_minute, now_second, t.left_s), lang)}});
}

// ------------------------------------------------------------------ the pump-mode sheet

/// « For »'s choices, in minutes: 0 = Never (no time limit), as Manual Override Timeout reads it.
inline constexpr uint16_t DURATIONS[] = {30, 60, 120, 0};
inline constexpr int DURATION_COUNT = sizeof DURATIONS / sizeof DURATIONS[0];

/// What Apply writes, in this order: Manual Override Timeout (when set_timeout), then Manual Override.
struct Writes {
  bool set_timeout;
  uint16_t timeout_min;
  const char *override_option;
};

/// The hint under the sheet's choices.
enum class Hint : uint8_t {
  AUTO,       // Auto: the plan and freeze protection decide
  OFF_NEVER,  // Off with no time limit: filtration stays off, freeze protection still runs
  NEVER,      // a speed with no time limit: a restart returns to Auto
  OFF_UNTIL,  // Off for a while: off until HH:MM, freeze protection still runs
  UNTIL,      // a speed for a while: until HH:MM, then back to Auto
};

/// The pump-mode sheet: what is staged between Change and Apply. Cancel and sleep discard it.
class Sheet {
 public:
  /// Opens on the current mode and the current Manual Override Timeout (any value it holds, even one « For »
  /// doesn't offer: then no choice is lit, and Apply keeps it).
  void open(Mode current, float timeout_min) {
    open_ = true;
    mode_ = current < MODE_COUNT ? current : AUTO;
    minutes_ = timeout_min > 0 ? (uint16_t) std::lround(timeout_min) : 0;
  }
  void discard() { open_ = false; }
  bool is_open() const { return open_; }

  void choose_mode(Mode mode) {
    if (open_ && mode < MODE_COUNT)
      mode_ = mode;
  }
  /// One of DURATIONS; ignored in Auto, where « For » is disabled.
  void choose_minutes(uint16_t minutes) {
    if (open_ && minutes_enabled())
      minutes_ = minutes;
  }

  Mode mode() const { return mode_; }
  uint16_t minutes() const { return minutes_; }
  bool minutes_enabled() const { return mode_ != AUTO; }
  /// The lit « For » choice (an index in DURATIONS), or -1: in Auto, or for a timeout it doesn't offer.
  int minutes_choice() const {
    if (!minutes_enabled())
      return -1;
    for (int i = 0; i < DURATION_COUNT; i++)
      if (DURATIONS[i] == minutes_)
        return i;
    return -1;
  }

  Hint hint() const {
    if (mode_ == AUTO)
      return Hint::AUTO;
    if (minutes_ == 0)
      return mode_ == OFF ? Hint::OFF_NEVER : Hint::NEVER;
    return mode_ == OFF ? Hint::OFF_UNTIL : Hint::UNTIL;
  }

  /// The hint's text; the end time from the clock now (`now_minute` < 0 without one: « for 1 h » instead).
  std::string hint_text(int now_minute, int now_second, Lang lang) const {
    switch (hint()) {
      case Hint::AUTO:
        return T("panel.sheet.hint.auto", lang);
      case Hint::OFF_NEVER:
        return T("panel.sheet.hint.off_never", lang);
      case Hint::NEVER:
        return T("panel.sheet.hint.never", lang);
      case Hint::OFF_UNTIL:
        if (now_minute < 0)
          return fill(T("panel.sheet.hint.off_for", lang), {{"duration", duration(minutes_ * 60u, lang)}});
        return fill(T("panel.sheet.hint.off_until", lang),
                    {{"time", clock(minute_after(now_minute, now_second, minutes_ * 60u), lang)}});
      case Hint::UNTIL:
        break;
    }
    std::string label = mode_label(mode_, lang);
    if (now_minute < 0)
      return fill(T("panel.sheet.hint.for", lang), {{"speed", label}, {"duration", duration(minutes_ * 60u, lang)}});
    return fill(T("panel.sheet.hint.until", lang),
                {{"speed", label}, {"time", clock(minute_after(now_minute, now_second, minutes_ * 60u), lang)}});
  }

  /// What Apply writes, and closes the sheet. Auto writes Manual Override only.
  Writes apply() {
    open_ = false;
    if (mode_ == AUTO)
      return {false, 0, mode_option(AUTO)};
    return {true, minutes_, mode_option(mode_)};
  }

 private:
  bool open_ = false;
  Mode mode_ = AUTO;
  uint16_t minutes_ = 0;
};

// ------------------------------------------------------------------ touches while asleep

/// Panel Ignored Touches: every touch on a sleeping screen only wakes it and is counted. Condensation shows as
/// touches nobody made, so BURST_COUNT of them within BURST_WINDOW_MS is a burst, reported once (a warning in the
/// log) until they slow down again. A person wakes the screen at most once a Panel Sleep After (≥ 15 s), and
/// rarely five times in ten minutes.
class TouchGuard {
 public:
  static constexpr uint8_t BURST_COUNT = 5;
  static constexpr uint32_t BURST_WINDOW_MS = 10u * 60u * 1000u;

  /// Counts a touch ignored at `now_ms` (millis()); true when it starts a burst.
  bool ignored(uint32_t now_ms) {
    count_++;
    times_[next_] = now_ms;
    next_ = (uint8_t) ((next_ + 1) % BURST_COUNT);
    if (count_ < BURST_COUNT)
      return false;
    uint32_t oldest = times_[next_];  // the BURST_COUNT-th touch back, this one included
    bool burst = now_ms - oldest <= BURST_WINDOW_MS;
    bool starts = burst && !in_burst_;
    in_burst_ = burst;
    return starts;
  }
  uint32_t count() const { return count_; }
  bool in_burst() const { return in_burst_; }

 private:
  uint32_t times_[BURST_COUNT] = {};
  uint8_t next_ = 0;
  uint32_t count_ = 0;
  bool in_burst_ = false;
};

// ------------------------------------------------------------------ the screen PIN

/// A PIN is exactly four ASCII digits. Panel PIN (local-panel.yaml) takes this or "" (off): nothing else.
inline bool valid_pin(std::string_view pin) {
  if (pin.size() != 4)
    return false;
  for (char c : pin)
    if (c < '0' || c > '9')
      return false;
  return true;
}

/// What a wrong PIN costs, and what the pad lets through (docs/plans/s3-panel.md, S15). The PIN locks changes only:
/// « Change » asks for it, once per wake (the panel stays unlocked until it sleeps); the readings, Status and the
/// Auto button never ask.
///
/// Five wrong PINs in a row lock the pad for 30 s; each further wrong PIN doubles the lock, up to 15 min. Only a
/// right PIN resets the count: not the lock running out (the next wrong PIN locks again, longer), not sleep (which
/// only relocks), not a change of the PIN. The count lives in RAM, so a restart resets it: whoever can cut the
/// power at the box can reach the wiring, so the PIN keeps out a passer-by, not an attacker.
class PinGuard {
 public:
  static constexpr uint8_t FREE_TRIES = 5;  // wrong PINs in a row before the first lock
  static constexpr uint32_t FIRST_LOCK_S = 30;
  static constexpr uint32_t MAX_LOCK_S = 15u * 60u;

  /// The lock a wrong PIN number `wrong` (1 = the first of the row) earns, in seconds; 0 below FREE_TRIES.
  static constexpr uint32_t lock_seconds(uint32_t wrong) {
    if (wrong < FREE_TRIES)
      return 0;
    uint32_t doublings = wrong - FREE_TRIES;
    if (doublings > 10)  // 30 << 10 is already past the cap: no overflow, whatever the count
      return MAX_LOCK_S;
    uint32_t s = FIRST_LOCK_S << doublings;
    return s > MAX_LOCK_S ? MAX_LOCK_S : s;
  }

  enum class Result : uint8_t {
    OPENED,   // the right PIN: unlocked until sleep
    WRONG,    // a wrong PIN, no lock yet
    LOCKED,   // a wrong PIN that starts a lock (left_s() says how long)
    REFUSED,  // not looked at: a lock is running
  };

  /// What the pad does with a typed PIN at `now_ms` (millis()) against the one set. A lock that is running refuses
  /// it without comparing: typing the right PIN during a lock gains nothing.
  Result submit(std::string_view typed, std::string_view pin, uint32_t now_ms) {
    if (left_s(now_ms) > 0)
      return Result::REFUSED;
    if (typed == pin) {
      unlocked_ = true;
      wrong_ = 0;
      locked_ = false;
      return Result::OPENED;
    }
    if (wrong_ < UINT32_MAX)
      wrong_++;
    uint32_t lock_s = lock_seconds(wrong_);
    if (lock_s == 0)
      return Result::WRONG;
    locked_ = true;
    lock_start_ms_ = now_ms;
    lock_ms_ = lock_s * 1000u;
    return Result::LOCKED;
  }

  /// Seconds of lock left at `now_ms`, rounded up (a lock never reads « 0 s » while it runs); 0 when none runs.
  /// Unsigned arithmetic, so millis()'s rollover is harmless.
  uint32_t left_s(uint32_t now_ms) const {
    if (!locked_)
      return 0;
    uint32_t elapsed = now_ms - lock_start_ms_;
    return elapsed >= lock_ms_ ? 0 : (lock_ms_ - elapsed + 999u) / 1000u;
  }

  /// True once, when the lock that was running has run out as of `now_ms`: the caller logs it.
  bool lock_ended(uint32_t now_ms) {
    if (!locked_ || left_s(now_ms) > 0)
      return false;
    locked_ = false;
    return true;
  }

  bool unlocked() const { return unlocked_; }
  /// Sleep: the panel asks again. The wrong PINs so far, and a lock that is running, stay.
  void relock() { unlocked_ = false; }
  uint32_t wrong_in_a_row() const { return wrong_; }

  /// Whether « Change » asks for the PIN: one is set (`pin` is Panel PIN's value) and the panel is locked. A stored
  /// value that isn't a PIN (a corrupt flash) is no PIN: the panel behaves as with none.
  bool needs_pin(std::string_view pin) const { return valid_pin(pin) && !unlocked_; }

 private:
  bool unlocked_ = false;
  bool locked_ = false;  // a lock is running, or has run out and lock_ended() hasn't reported it yet
  uint32_t wrong_ = 0;
  uint32_t lock_start_ms_ = 0;
  uint32_t lock_ms_ = 0;
};

/// What the pad's message line says.
enum class PinMessage : uint8_t {
  PROMPT,  // nothing wrong: « Enter the PIN to change the pump mode »
  WRONG,   // the last PIN was wrong
  LOCKED,  // a lock is running: how long is left
};

/// The PIN being typed. Four digits are submitted at once, so there is no « OK ». Cancel, sleep and a submitted PIN
/// clear it.
class PinPad {
 public:
  static constexpr size_t LENGTH = 4;

  /// Opens empty, on the prompt.
  void open() {
    open_ = true;
    clear();
  }
  /// Closes (Cancel, sleep, the Auto button, a right PIN): nothing typed survives.
  void close() {
    open_ = false;
    clear();
  }
  bool is_open() const { return open_; }

  /// A digit pressed; ignored when closed, when four are typed, or for anything but 0–9. Typing clears the message.
  bool push(char digit) {
    if (!open_ || digits_.size() >= LENGTH || digit < '0' || digit > '9')
      return false;
    digits_.push_back(digit);
    message_ = PinMessage::PROMPT;
    return true;
  }
  /// Delete: the last digit.
  void pop() {
    if (open_ && !digits_.empty())
      digits_.pop_back();
  }
  void clear() {
    digits_.clear();
    message_ = PinMessage::PROMPT;
  }
  /// After a PIN that was wrong or refused: the digits go, the message says why.
  void reject(PinMessage why) {
    digits_.clear();
    message_ = why;
  }

  const std::string &digits() const { return digits_; }
  size_t count() const { return digits_.size(); }
  bool full() const { return digits_.size() == LENGTH; }
  PinMessage message() const { return message_; }

 private:
  bool open_ = false;
  std::string digits_;
  PinMessage message_ = PinMessage::PROMPT;
};

/// How long a lock has left, as the pad says it: seconds under a minute (the first lock runs 30 s), then
/// duration()'s whole minutes.
inline std::string lock_left_text(uint32_t seconds, Lang lang) {
  if (seconds < 60)
    return fill(T("panel.fmt.s", lang), {{"s", std::to_string(seconds)}});
  return duration(seconds, lang);
}

/// The pad's message line.
inline std::string pin_message(PinMessage message, uint32_t lock_left_s, Lang lang) {
  switch (message) {
    case PinMessage::WRONG:
      return T("panel.pin.wrong", lang);
    case PinMessage::LOCKED:
      return fill(T("panel.pin.locked", lang), {{"left", lock_left_text(lock_left_s, lang)}});
    case PinMessage::PROMPT:
      break;
  }
  return T("panel.pin.prompt", lang);
}

/// The dots' sideways shake after a wrong PIN, in pixels, `permille` (0–1000) of the way through it: three swings
/// dying out, then still. local-panel.yaml's animation runs permille linearly and draws this.
inline int shake_offset(int permille) {
  if (permille <= 0 || permille >= 1000)
    return 0;
  float t = (float) permille / 1000.0f;
  return (int) std::lround(14.0f * (1.0f - t) * std::sin(t * 6.0f * 3.14159265f));
}

// ------------------------------------------------------------------ the panel's own

/// What the pump-mode sheet stages between Change and Apply (local-panel.yaml). Here, not a global: ESPHome
/// declares its globals before the includes. Never restored: a restart discards it.
inline Sheet sheet;
/// Touches on a sleeping screen, and their bursts (Panel Ignored Touches).
inline TouchGuard touch_guard;
/// The PIN being typed and the lockout. Never restored: a restart relocks the panel and forgets the wrong PINs.
inline PinPad pin_pad;
inline PinGuard pin_guard;

}  // namespace panel_ui
