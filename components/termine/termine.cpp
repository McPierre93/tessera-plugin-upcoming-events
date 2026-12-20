#include "termine.h"
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

namespace esphome::termine {

using tessera::Font;
namespace ui = tessera::ui;

// ---- Limits ----

static constexpr int SLOTS = 8;          // places for a calendar on a tile (the manifest's cal_1 .. cal_8)
static constexpr int MAX_ROWS = 20;      // events drawn at most (the manifest's memory counts these)
static constexpr int MAX_HEADS = 10;     // day headings drawn at most (a day goes on at the top of the next column)
static constexpr int MAX_COLS = 3;       // columns of a wide tile
static constexpr int MAX_KEPT = 64;      // events kept of one answer
static constexpr uint32_t REFRESH_S = 15 * 60;   // a new ask every 15 minutes
static constexpr uint32_t ANSWER_WAIT_S = 45;    // an ask without an answer by then has failed
// The app bounds an unmapped answer to about 3.2 KB by cutting every list to the same length from its end. An answer
// this large may have been cut: then no calendar may show events past the last one a cut calendar still has.
static constexpr size_t CUT_SUSPECT_BYTES = 2900;

// ---- Days and moments ----

// Days since 1970 of a civil date (Howard Hinnant's days_from_civil), so two dates subtract to whole days.
static int32_t civil_days(int year, unsigned month, unsigned day) {
  year -= month <= 2;
  const int era = (year >= 0 ? year : year - 399) / 400;
  const unsigned yoe = static_cast<unsigned>(year - era * 400);
  const unsigned doy = (153 * (month + (month > 2 ? -3 : 9)) + 2) / 5 + day - 1;
  return era * 146097 + static_cast<int32_t>(yoe * 365 + yoe / 4 - yoe / 100 + doy) - 719468;
}

// The civil date of days since 1970 (civil_from_days).
static void civil_date(int32_t z, int &year, unsigned &month, unsigned &day) {
  z += 719468;
  const int32_t era = (z >= 0 ? z : z - 146096) / 146097;
  const unsigned doe = static_cast<unsigned>(z - era * 146097);
  const unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  const unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  const unsigned mp = (5 * doy + 2) / 153;
  day = doy - (153 * mp + 2) / 5 + 1;
  month = mp < 10 ? mp + 3 : mp - 9;
  year = static_cast<int>(yoe) + era * 400 + (month <= 2);
}

// 0 Sunday to 6 Saturday (1970-01-01 was a Thursday).
static int weekday_of(int32_t z) { return static_cast<int>(((z % 7) + 7 + 4) % 7); }

// The day of a moment on the screen's own calendar (its time zone, which Home Assistant gave it).
static int32_t local_day(uint32_t epoch) {
  const tessera::LocalTime t = tessera::local_time(epoch);
  return civil_days(t.year, static_cast<unsigned>(t.month), static_cast<unsigned>(t.day));
}

// How far the screen's local time is ahead of UTC now, in seconds (3600 in a Berlin winter, 7200 in summer).
static int32_t local_offset(uint32_t now) {
  const tessera::LocalTime t = tessera::local_time(now);
  const int64_t local = static_cast<int64_t>(civil_days(t.year, t.month, t.day)) * 86400 + t.hour * 3600 + t.minute * 60 +
                        t.second;
  return static_cast<int32_t>(local - static_cast<int64_t>(now));
}

// A moment of calendar.get_events: "2026-12-24" (a whole day) or "2026-12-22T18:30:00+01:00" (a time; also with "Z",
// "+0100", fractions of a second, a space for the T, or no zone at all, which is then the screen's own).
struct Moment {
  bool ok = false;
  bool all_day = false;
  int32_t day = 0;     // a whole day: its date, as days since 1970
  uint32_t utc = 0;    // a time: seconds since 1970
};

static Moment parse_moment(const char *text, int32_t offset_now) {
  Moment out;
  if (!text) return out;
  int y = 0, mo = 0, d = 0;
  const size_t n = strlen(text);
  if (n < 10 || sscanf(text, "%4d-%2d-%2d", &y, &mo, &d) != 3 || mo < 1 || mo > 12 || d < 1 || d > 31) return out;
  const int32_t day = civil_days(y, static_cast<unsigned>(mo), static_cast<unsigned>(d));
  if (n == 10) {
    out.ok = out.all_day = true;
    out.day = day;
    return out;
  }
  if (text[10] != 'T' && text[10] != ' ') return out;
  int h = 0, mi = 0, s = 0;
  if (n < 16 || sscanf(text + 11, "%2d:%2d", &h, &mi) != 2) return out;
  size_t at = 16;
  if (at < n && text[at] == ':') {
    if (sscanf(text + at + 1, "%2d", &s) != 1) return out;
    at += 3;
  }
  if (at < n && (text[at] == '.' || text[at] == ',')) {
    ++at;
    while (at < n && text[at] >= '0' && text[at] <= '9') ++at;
  }
  int32_t offset = offset_now;  // no zone: the screen's own
  if (at < n && (text[at] == 'Z' || text[at] == 'z')) {
    offset = 0;
  } else if (at < n && (text[at] == '+' || text[at] == '-')) {
    int oh = 0, om = 0;
    const char *z = text + at + 1;
    if (sscanf(z, "%2d:%2d", &oh, &om) != 2 && sscanf(z, "%2d%2d", &oh, &om) < 1) return out;
    offset = (oh * 3600 + om * 60) * (text[at] == '-' ? -1 : 1);
  }
  const int64_t utc = static_cast<int64_t>(day) * 86400 + h * 3600 + mi * 60 + s - offset;
  if (utc <= 0 || utc > static_cast<int64_t>(UINT32_MAX)) return out;
  out.ok = true;
  out.utc = static_cast<uint32_t>(utc);
  return out;
}

// ---- Words ----

// A text in capitals, for the day headings: ASCII and the accented Latin letters (ä to Ä); ß stays.
static std::string capitals(const std::string &text) {
  std::string out = text;
  for (size_t i = 0; i < out.size(); ++i) {
    const unsigned char c = static_cast<unsigned char>(out[i]);
    if (c >= 'a' && c <= 'z') {
      out[i] = static_cast<char>(c - 32);
    } else if (c == 0xC3 && i + 1 < out.size()) {
      const unsigned char next = static_cast<unsigned char>(out[i + 1]);
      if (next >= 0xA0 && next <= 0xBE && next != 0xB7) out[i + 1] = static_cast<char>(next - 0x20);
      ++i;
    }
  }
  return out;
}

static std::string two(unsigned n) {
  char buf[8];
  snprintf(buf, sizeof(buf), "%02u", n);
  return buf;
}

// ---- Colours ----

// The colours a calendar can take in the editor. A plugin never names a colour as a number, so each is the theme's
// colour nearest to the one asked for, and on a light card the bright ones are mixed with the ink, so a stripe stands
// out on white as it does on the dark card.
enum class Hue : uint8_t { GREEN, BLUE, PINK, YELLOW, PURPLE, MAGENTA, ORANGE, TEAL, RED, GRAY };

static Hue hue_of(const char *value, Hue fallback) {
  static const struct { const char *name; Hue hue; } NAMES[] = {
      {"green", Hue::GREEN},   {"blue", Hue::BLUE},       {"pink", Hue::PINK},     {"yellow", Hue::YELLOW},
      {"purple", Hue::PURPLE}, {"magenta", Hue::MAGENTA}, {"orange", Hue::ORANGE}, {"teal", Hue::TEAL},
      {"red", Hue::RED},       {"gray", Hue::GRAY}};
  if (value)
    for (const auto &n : NAMES)
      if (strcmp(value, n.name) == 0) return n.hue;
  return fallback;
}

static lv_color_t hue_color(Hue hue) {
  theme::Role role = theme::SLATE;
  uint8_t ink_in_light = 0;  // how much of the ink goes into it on a light card, of 255
  switch (hue) {
    case Hue::GREEN: role = theme::INSTRUMENT_GLOW; ink_in_light = 90; break;    // #45D196 dark
    case Hue::BLUE: role = theme::ACCENT_ICON; break;                             // #6CCBF5 dark, #0B6E99 light
    case Hue::PINK: role = theme::CHART_6; ink_in_light = 80; break;              // #FF8AB7
    case Hue::YELLOW: role = theme::CHART_2; ink_in_light = 90; break;            // #F4BD4A
    case Hue::PURPLE: role = theme::ENERGY_RETURN; break;                         // #A280DB dark, #8353D1 light
    case Hue::MAGENTA: role = theme::ENERGY_BATTERY_IN; ink_in_light = 40; break; // #F06292
    case Hue::ORANGE: role = theme::ENERGY_SOLAR; ink_in_light = 50; break;       // #FF9800
    case Hue::TEAL: role = theme::ENERGY_DEVICE_4; ink_in_light = 90; break;      // #5BD0CC
    case Hue::RED: role = theme::CHART_3; ink_in_light = 40; break;               // #FF725C
    case Hue::GRAY: role = theme::SLATE; break;                                   // #9AA6B2 dark, #46525E light
  }
  const lv_color_t base = ui::color(role);
  return !theme::dark && ink_in_light ? lv_color_mix(ui::color(theme::INK), base, ink_in_light) : base;
}

// ---- Small helpers for parts ----

static void shown(lv_obj_t *part, bool on) {
  if (!part) return;
  const bool hidden = lv_obj_has_flag(part, LV_OBJ_FLAG_HIDDEN);
  if (on && hidden) lv_obj_remove_flag(part, LV_OBJ_FLAG_HIDDEN);
  if (!on && !hidden) lv_obj_add_flag(part, LV_OBJ_FLAG_HIDDEN);
}

static void place(lv_obj_t *part, int x, int y, int w, int h) {
  lv_obj_set_pos(part, x, y);
  lv_obj_set_size(part, std::max(1, w), std::max(1, h));
}

static void fill(lv_obj_t *block, lv_color_t colour) { lv_obj_set_style_bg_color(block, colour, 0); }

// ---- The tile ----

struct Slot {
  bool used = false;
  Hue hue = Hue::GREEN;
  char entity[96] = {};
  char name[64] = {};       // the name given in the editor, else the calendar's own
  char own_name[64] = {};   // the calendar's name in Home Assistant
};

struct Event {
  uint32_t start = 0, end = 0;     // a time: seconds since 1970 (UTC)
  int32_t first_day = 0, last_day = 0;   // the local days it covers, the last one included
  int64_t key = 0;                 // its start in local seconds, to sort by
  bool all_day = false;
  uint8_t slot = 0;
  char title[52] = {};
  char place[52] = {};
};

struct Row {
  lv_obj_t *glow{}, *stripe{}, *time{}, *title{}, *meta{};
};

struct LegendItem {
  lv_obj_t *mark{}, *name{};
};

class AgendaTile : public tessera::Tile {
 public:
  explicit AgendaTile(Termine *plugin) : plugin_(plugin) {}
  ~AgendaTile() override { plugin_->leave(this); }

  void create(const tessera::TileContext &c) override {
    width_ = c.width;
    height_ = c.height;
    // The calendars of the tile: a place without one is left out, a calendar named twice counts once.
    static const Hue DEFAULTS[SLOTS] = {Hue::GREEN, Hue::BLUE,    Hue::PINK,   Hue::YELLOW,
                                        Hue::PURPLE, Hue::MAGENTA, Hue::ORANGE, Hue::TEAL};
    for (int i = 0; i < SLOTS; ++i) {
      char key[16];
      snprintf(key, sizeof(key), "cal_%d", i + 1);
      const char *entity = c.options[key] | "";
      snprintf(key, sizeof(key), "colour_%d", i + 1);
      slots_[i].hue = hue_of(c.options[key] | "", DEFAULTS[i]);
      snprintf(key, sizeof(key), "name_%d", i + 1);
      snprintf(slots_[i].name, sizeof(slots_[i].name), "%s", c.options[key] | "");
      bool twice = false;
      for (int j = 0; j < i; ++j) twice = twice || (slots_[j].used && strcmp(slots_[j].entity, entity) == 0);
      slots_[i].used = strncmp(entity, "calendar.", 9) == 0 && strlen(entity) < sizeof(slots_[i].entity) && !twice;
      if (slots_[i].used) snprintf(slots_[i].entity, sizeof(slots_[i].entity), "%s", entity);
      calendars_ += slots_[i].used ? 1 : 0;
    }

    // Every part, once: hidden until a paint places it.
    for (auto &row : rows_) {
      row.glow = ui::block(c.parent, theme::ACCENT_TINT);
      row.stripe = ui::block(c.parent, theme::SLATE);
      lv_obj_set_style_radius(row.stripe, ui::px(2), 0);
      row.time = ui::label(c.parent, Font::BODY_LARGE, theme::INK_SOFT);
      row.title = ui::label(c.parent, Font::BODY_LARGE, theme::INK);
      row.meta = ui::label(c.parent, Font::BODY, theme::MUTED);
      for (lv_obj_t *part : {row.glow, row.stripe, row.time, row.title, row.meta}) shown(part, false);
    }
    for (auto &head : heads_) {
      head = ui::label(c.parent, Font::BODY, theme::MUTED);
      shown(head, false);
    }
    for (auto &item : legend_) {
      item.mark = ui::block(c.parent, theme::SLATE);
      lv_obj_set_style_radius(item.mark, ui::px(2), 0);
      item.name = ui::label(c.parent, Font::BODY, theme::MUTED);
      shown(item.mark, false);
      shown(item.name, false);
    }
    middle_ = ui::label(c.parent, Font::BODY_LARGE, theme::MUTED);
    lv_obj_set_style_text_align(middle_, LV_TEXT_ALIGN_CENTER, 0);
    shown(middle_, false);
    note_ = ui::label(c.parent, Font::BODY, theme::SUBTLE);
    shown(note_, false);

    plugin_->join(this);
    dirty_ = true;
  }

  // The chosen calendars, as the app sends them: their names in Home Assistant.
  void on_state(JsonObjectConst data) override {
    JsonObjectConst entities = data["entities"];
    for (int i = 0; i < SLOTS; ++i) {
      char key[16];
      snprintf(key, sizeof(key), "cal_%d", i + 1);
      const char *name = entities[key]["name"] | "";
      if (strcmp(name, slots_[i].own_name) != 0) {
        snprintf(slots_[i].own_name, sizeof(slots_[i].own_name), "%s", name);
        dirty_ = true;
      }
    }
  }

  void on_tick(uint32_t epoch) override {
    if (!epoch) {  // the screen's clock is not set yet
      paint(0);
      return;
    }
    // The settings: a new number of days asks again, the switches paint again.
    const int days = plugin_->days_ahead();
    if (days != days_) {
      if (days_ != 0) next_ask_ = 0;
      days_ = days;
    }
    const bool where = plugin_->show_location(), end = plugin_->show_end();
    if (where != show_place_ || end != show_end_) {
      show_place_ = where;
      show_end_ = end;
      dirty_ = true;
    }
    // A new day: ask again shortly after midnight, and the headings move.
    const int32_t today = local_day(epoch);
    if (today != today_) {
      if (today_ != 0) next_ask_ = 0;
      today_ = today;
      dirty_ = true;
    }
    // An ask without an answer.
    if (asked_ && epoch - asked_at_ > ANSWER_WAIT_S) {
      asked_ = 0;
      failed(epoch);
    }
    if (calendars_ && !asked_ && epoch >= next_ask_) ask(epoch);
    // Paint when something changed, and every minute (what runs now, what ended).
    if (dirty_ || epoch / 60 != minute_) {
      minute_ = epoch / 60;
      dirty_ = false;
      paint(epoch);
    }
  }

  void on_theme() override {
    for (auto &row : rows_) {
      ui::set_color(row.title, theme::INK);
      ui::set_color(row.meta, theme::MUTED);
      fill(row.glow, ui::color(theme::ACCENT_TINT));
    }
    for (auto &head : heads_) ui::set_color(head, theme::MUTED);
    for (auto &item : legend_) ui::set_color(item.name, theme::MUTED);
    ui::set_color(middle_, theme::MUTED);
    ui::set_color(note_, theme::SUBTLE);
    paint(tessera::epoch());  // the stripes and the times take their colours there
  }

  // A tap asks again at once.
  void on_tap() override {
    if (calendars_ && !asked_) next_ask_ = 0;
  }

  // The app's answer to a question of the plugin: ours when it carries our number.
  void answer(JsonObjectConst message) {
    if (!asked_ || (message["re"] | 0u) != asked_) return;
    asked_ = 0;
    const uint32_t now = tessera::epoch();
    JsonObjectConst result = message["result"];
    if (!(message["ok"] | false) || result.isNull()) {
      failed(now);
      return;
    }
    take(result, now);
    have_list_ = true;
    stale_ = false;
    failures_ = 0;
    next_ask_ = now + REFRESH_S;
    dirty_ = true;
  }

 private:
  // Ask Home Assistant for the events of every calendar of the tile in one call, from now for the days set.
  void ask(uint32_t now) {
    JsonDocument request;
    request["ask"] = "call_service:calendar.get_events";
    JsonArray ids = request["data"]["entity_id"].to<JsonArray>();
    for (const auto &slot : slots_)
      if (slot.used) ids.add(slot.entity);
    request["data"]["duration"]["days"] = days_ ? days_ : plugin_->days_ahead();
    asked_ = tessera::send(plugin_, request.as<JsonObjectConst>());
    asked_at_ = now;
    if (!asked_) failed(now);  // no app, or not connected: keep what we have
  }

  // An ask that failed: keep the last good list and say it is not up to date; ask again in 1, 2, then 5 minutes.
  void failed(uint32_t now) {
    ++failures_;
    stale_ = true;
    next_ask_ = now + (failures_ <= 1 ? 60 : failures_ == 2 ? 120 : 300);
    dirty_ = true;
  }

  // The answer: {"calendar.a": {"events": [{"start", "end", "summary", "location", ...}]}, "calendar.b": {...}}, each
  // key at most 32 characters and each text at most 48 bytes, as the app bounds it.
  void take(JsonObjectConst result, uint32_t now) {
    events_.clear();
    const int32_t offset = local_offset(now);
    int counts[SLOTS] = {};
    int64_t last_key[SLOTS] = {};
    for (int i = 0; i < SLOTS; ++i) {
      if (!slots_[i].used) continue;
      JsonArrayConst list = calendar_of(result, slots_[i].entity)["events"];
      for (JsonObjectConst raw : list) {
        if (static_cast<int>(events_.size()) >= MAX_KEPT) break;
        const Moment start = parse_moment(raw["start"] | "", offset);
        if (!start.ok) continue;
        Moment end = parse_moment(raw["end"] | "", offset);
        Event e;
        e.slot = static_cast<uint8_t>(i);
        e.all_day = start.all_day;
        if (start.all_day) {
          e.first_day = start.day;
          // The end of a whole day is the next day, not counted.
          e.last_day = end.ok && end.all_day && end.day > start.day ? end.day - 1 : start.day;
          e.key = static_cast<int64_t>(start.day) * 86400;
        } else {
          e.start = start.utc;
          e.end = end.ok && !end.all_day && end.utc > start.utc ? end.utc : start.utc;
          e.first_day = local_day(e.start);
          e.last_day = e.end > e.start ? local_day(e.end - 1) : e.first_day;
          e.key = static_cast<int64_t>(e.start) + offset;
        }
        snprintf(e.title, sizeof(e.title), "%s", raw["summary"] | "");
        snprintf(e.place, sizeof(e.place), "%s", raw["location"] | "");
        events_.push_back(e);
        ++counts[i];
        last_key[i] = std::max(last_key[i], e.key);
      }
    }
    // A long answer may have lost the end of each list: then show nothing after the last event of a calendar that may
    // have lost some, so no later event of another calendar stands where an earlier one is missing.
    if (measureJson(result) > CUT_SUSPECT_BYTES) {
      const int most = *std::max_element(counts, counts + SLOTS);
      int64_t cutoff = INT64_MAX;
      for (int i = 0; i < SLOTS; ++i)
        if (most > 1 && counts[i] == most) cutoff = std::min(cutoff, last_key[i]);
      if (cutoff != INT64_MAX) {
        tessera::List<Event> kept;
        for (const Event &e : events_)
          if (e.key <= cutoff) kept.push_back(e);
        events_ = kept;
      }
    }
    std::sort(events_.begin(), events_.end(), [](const Event &a, const Event &b) {
      if (a.key != b.key) return a.key < b.key;
      if (a.all_day != b.all_day) return a.all_day;
      return a.slot < b.slot;
    });
  }

  // The answer's object for a calendar: by its id, or by its first 32 characters (the app cuts longer keys).
  static JsonObjectConst calendar_of(JsonObjectConst result, const char *entity) {
    JsonObjectConst whole = result[entity];
    if (!whole.isNull()) return whole;
    for (JsonPairConst pair : result) {
      const char *key = pair.key().c_str();
      const size_t n = strlen(key);
      if (n >= 32 && strncmp(key, entity, n) == 0) return pair.value().as<JsonObjectConst>();
    }
    return JsonObjectConst();
  }

  // ---- Painting ----

  const char *word(const char *key) const { return plugin_->text(key); }

  // "Heute", "Morgen", else "Di, 22.12." in the screen's language.
  std::string day_name(int32_t day) const {
    if (day == today_) return word("today");
    if (day == today_ + 1) return word("tomorrow");
    return short_date(day);
  }

  std::string short_date(int32_t day) const {
    int y = 0;
    unsigned m = 0, d = 0;
    civil_date(day, y, m, d);
    char key[8];
    snprintf(key, sizeof(key), "wd_%d", weekday_of(day) + 1);
    const std::string weekday = word(key);
    snprintf(key, sizeof(key), "mon_%u", m);
    const std::string month = word(key);
    std::string out = word("day_format");
    out = tessera::fill(out.c_str(), "wd", weekday);
    out = tessera::fill(out.c_str(), "dd", two(d));
    out = tessera::fill(out.c_str(), "mm", two(m));
    out = tessera::fill(out.c_str(), "d", std::to_string(d));
    out = tessera::fill(out.c_str(), "m", std::to_string(m));
    out = tessera::fill(out.c_str(), "mon", month);
    return out;
  }

  // What stands in the time column and on the second line of an event shown under `day`.
  void words_of(const Event &e, int32_t day, uint32_t now, std::string &time, std::string &meta, bool &running) const {
    running = e.all_day ? (e.first_day <= today_ && today_ <= e.last_day) : (e.start <= now && now < e.end);
    const bool ends_that_day = e.last_day == day;
    if (e.all_day) {
      time = word("all_day");
    } else {
      time = running ? std::string(word("now")) : tessera::clock_text(e.start);
      if (show_end_ && ends_that_day && e.end > e.start) time += dash_ + tessera::clock_text(e.end);
    }
    meta.clear();
    if (e.last_day > day) meta = tessera::fill(word("until"), "date", short_date(e.last_day));
    if (show_place_ && e.place[0]) {
      if (!meta.empty()) meta += dot_;
      meta += e.place;
    }
  }

  void paint(uint32_t now) {
    // The signs, where the screen's font has them.
    dash_ = ui::covers("\u2013", Font::BODY_LARGE) ? "\u2013" : "-";
    dot_ = ui::covers("\u00B7", Font::BODY) ? " \u00B7 " : ", ";

    std::string message;
    if (!calendars_) message = word("choose");
    else if (!now) message = word("loading");
    else if (!have_list_) message = word(failures_ ? "failed" : "loading");

    // The events still to come, in their order: under today for what started before and still runs.
    int shown_events[MAX_KEPT];
    int count = 0;
    if (message.empty()) {
      for (int i = 0; i < static_cast<int>(events_.size()) && count < MAX_KEPT; ++i) {
        const Event &e = events_[i];
        // Over: a whole day before today, a time whose end has passed (one without a length once it began).
        const bool over = e.all_day ? e.last_day < today_ : (e.end > e.start ? e.end <= now : e.start < now);
        if (!over) shown_events[count++] = i;
      }
      if (!count) message = word("none");
    }

    const int gap = ui::px(ui::large() ? 6 : 4);
    const int note_h = ui::line_height(Font::BODY);
    const std::string note = stale_ && have_list_ ? word("stale") : "";
    const int note_w = note.empty() ? 0 : std::min(width_ / 2, ui::text_width(note, Font::BODY) + ui::px(2));

    int used_rows = 0, used_heads = 0, used_legend = 0;
    if (!message.empty()) {
      // A word in the middle, and under it that the list is not up to date.
      const int h = ui::line_height(Font::BODY_LARGE);
      const int total = h + (note.empty() ? 0 : note_h);
      ui::set_text(middle_, message);
      place(middle_, 0, std::max(0, (height_ - total) / 2), width_, h);
      shown(middle_, true);
      if (!note.empty()) {
        ui::set_text(note_, note);
        lv_obj_set_style_text_align(note_, LV_TEXT_ALIGN_CENTER, 0);
        place(note_, 0, std::max(0, (height_ - total) / 2) + h, width_, note_h);
      }
      shown(note_, !note.empty());
    } else {
      shown(middle_, false);
      lay_out(shown_events, count, now, gap, note, note_w, used_rows, used_heads, used_legend);
    }
    for (int i = used_rows; i < MAX_ROWS; ++i)
      for (lv_obj_t *part : {rows_[i].glow, rows_[i].stripe, rows_[i].time, rows_[i].title, rows_[i].meta})
        shown(part, false);
    for (int i = used_heads; i < MAX_HEADS; ++i) shown(heads_[i], false);
    for (int i = used_legend; i < SLOTS; ++i) {
      shown(legend_[i].mark, false);
      shown(legend_[i].name, false);
    }
  }

  void lay_out(const int *order, int count, uint32_t now, int gap, const std::string &note, int note_w, int &used_rows,
               int &used_heads, int &used_legend) {
    // The words of each event that may show, for the width of the time column.
    struct Words { std::string time, meta; bool running; int32_t day; };
    Words words[MAX_ROWS];
    const int n = std::min(count, MAX_ROWS);
    for (int i = 0; i < n; ++i) {
      const Event &e = events_[order[i]];
      words[i].day = std::max(e.first_day, today_);
      words_of(e, words[i].day, now, words[i].time, words[i].meta, words[i].running);
    }

    const int head_h = ui::line_height(Font::BODY);
    const int title_h = ui::line_height(Font::BODY_LARGE);
    const int meta_h = ui::line_height(Font::BODY);
    const int legend_h = std::max(head_h, ui::px(10));

    // A wide tile (a large one on a 10-inch screen, the whole page) puts the list in columns, read from left to right,
    // each wide enough for a time and a title beside it. It keeps the foot for the legend from the start.
    const int gutter = ui::px(ui::large() ? 20 : 12);
    const int min_col = ui::text_width("00:00\u201300:00", Font::BODY_LARGE) * 16 / 5;
    const int cols = std::max(1, std::min(MAX_COLS, (width_ + gutter) / std::max(1, min_col + gutter)));
    const int col_w = (width_ - gutter * (cols - 1)) / cols;
    const bool legend_kept = cols > 1 && calendars_ > 1;
    const int list_h = legend_kept ? height_ - legend_h - gap * 2 : height_;
    note_w = std::min(note_w, col_w / 2);

    // Side by side (time, then title) where the time column takes at most two fifths of the column, else one under the
    // other (the time above the title), as on a single cell.
    const int stripe_w = std::max(3, ui::px(4));
    const int inset = stripe_w + ui::px(ui::large() ? 10 : 6);
    Font time_font = Font::BODY_LARGE;
    int time_w = 0;
    for (int i = 0; i < n; ++i) time_w = std::max(time_w, ui::text_width(words[i].time, time_font));
    if (time_w > (col_w - inset) * 2 / 5) {
      time_font = Font::BODY;
      time_w = 0;
      for (int i = 0; i < n; ++i) time_w = std::max(time_w, ui::text_width(words[i].time, time_font));
    }
    const bool side = time_w + ui::px(10) <= (col_w - inset) * 2 / 5;
    const int column = side ? time_w + ui::px(ui::large() ? 14 : 8) : 0;
    const int time_h = ui::line_height(time_font);

    int y = 0, col = 0;
    int32_t day = INT32_MIN;
    int i = 0;
    for (; i < n && used_rows < MAX_ROWS; ++i) {
      const Event &e = events_[order[i]];
      const Words &w = words[i];
      const int x0 = col * (col_w + gutter);
      const int line_h = side ? std::max(time_h, title_h) : time_h + title_h;
      const bool new_day = w.day != day;
      const int head_space = new_day ? (y ? gap * 2 : 0) + head_h + gap / 2 : 0;
      int row_h = line_h + (w.meta.empty() ? 0 : meta_h);
      // A day heading needs room for its first event under it. What does not fit goes on in the next column, under its
      // day's heading again; in the last column an event whose second line does not fit goes without.
      if (y + head_space + row_h > list_h) {
        if (y && col + 1 < cols) {
          ++col;
          y = 0;
          day = INT32_MIN;
          --i;
          continue;
        }
        if (!w.meta.empty() && y + head_space + line_h <= list_h) row_h = line_h;
        else break;
      }
      if (new_day) {
        if (used_heads >= MAX_HEADS) break;
        y += y ? gap * 2 : 0;
        lv_obj_t *head = heads_[used_heads++];
        ui::set_text(head, capitals(day_name(w.day)));
        // The first heading leaves room on its right for the note that the list is not up to date.
        const int right = used_heads == 1 && !note.empty() ? note_w + ui::px(6) : 0;
        place(head, x0, y, col_w - right, head_h);
        shown(head, true);
        y += head_h + gap / 2;
        day = w.day;
      }
      Row &row = rows_[used_rows++];
      const lv_color_t colour = hue_color(slots_[e.slot].hue);
      fill(row.stripe, colour);
      place(row.stripe, x0, y + ui::px(2), stripe_w, row_h - ui::px(4));
      shown(row.stripe, true);
      // What runs now stands on a soft ground, its time in the accent.
      if (w.running) place(row.glow, x0, y, col_w, row_h);
      shown(row.glow, w.running);
      ui::set_font(row.time, time_font);
      ui::set_color(row.time, w.running ? theme::ACCENT_ICON : theme::INK_SOFT);
      ui::set_text(row.time, w.time);
      ui::set_text(row.title, e.title);
      if (side) {
        place(row.time, x0 + inset, y + (line_h - time_h) / 2, column - ui::px(4), time_h);
        place(row.title, x0 + inset + column, y + (line_h - title_h) / 2, col_w - inset - column - ui::px(4), title_h);
      } else {
        place(row.time, x0 + inset, y, col_w - inset - ui::px(4), time_h);
        place(row.title, x0 + inset, y + time_h, col_w - inset - ui::px(4), title_h);
      }
      shown(row.time, true);
      shown(row.title, true);
      const bool meta = row_h > line_h;
      if (meta) {
        ui::set_text(row.meta, w.meta);
        place(row.meta, x0 + inset + column, y + line_h, col_w - inset - column - ui::px(4), meta_h);
      }
      shown(row.meta, meta);
      y += row_h + gap;
    }

    // The note, on the first heading's line.
    if (!note.empty()) {
      ui::set_text(note_, note);
      lv_obj_set_style_text_align(note_, LV_TEXT_ALIGN_RIGHT, 0);
      place(note_, col_w - note_w, 0, note_w, head_h);
    }
    shown(note_, !note.empty());

    // A legend of the calendars at the foot, when every event fit and there is room: a colour says nothing by itself.
    const bool all_fit = i >= count || used_rows >= MAX_ROWS;
    if (calendars_ > 1 && (legend_kept || (all_fit && y + gap + legend_h <= height_))) {
      const int mark = ui::px(ui::large() ? 10 : 8);
      int x = 0;
      const int ly = height_ - legend_h;
      for (int s = 0; s < SLOTS && used_legend < SLOTS; ++s) {
        if (!slots_[s].used) continue;
        std::string name = slots_[s].name[0] ? slots_[s].name : slots_[s].own_name;
        if (name.empty()) name = strchr(slots_[s].entity, '.') + 1;
        const int w = mark + ui::px(4) + ui::text_width(name, Font::BODY) + ui::px(2);
        if (x + w > width_) break;
        LegendItem &item = legend_[used_legend++];
        fill(item.mark, hue_color(slots_[s].hue));
        place(item.mark, x, ly + (legend_h - mark) / 2, mark, mark);
        ui::set_text(item.name, name);
        place(item.name, x + mark + ui::px(4), ly + (legend_h - head_h) / 2, w - mark - ui::px(4), head_h);
        shown(item.mark, true);
        shown(item.name, true);
        x += w + ui::px(ui::large() ? 14 : 10);
      }
    }
  }

  Termine *plugin_;
  Slot slots_[SLOTS];
  int calendars_ = 0;
  int width_ = 0, height_ = 0;

  // The list, kept until a newer one comes.
  tessera::List<Event> events_;
  bool have_list_ = false, stale_ = false;
  int failures_ = 0;
  uint32_t asked_ = 0, asked_at_ = 0, next_ask_ = 0;

  // What the paint depends on.
  int days_ = 0;
  bool show_place_ = true, show_end_ = true, dirty_ = true;
  int32_t today_ = 0;
  uint32_t minute_ = 0;
  const char *dash_ = "-", *dot_ = ", ";  // short signs, chosen again at every paint

  Row rows_[MAX_ROWS];
  lv_obj_t *heads_[MAX_HEADS]{};
  LegendItem legend_[SLOTS];
  lv_obj_t *middle_{}, *note_{};
};

// ---- The plugin ----

void Termine::setup() { add_tile("agenda", [this]() { return new AgendaTile(this); }); }

void Termine::join(AgendaTile *tile) { tiles_.push_back(tile); }

void Termine::leave(AgendaTile *tile) { tiles_.erase(std::remove(tiles_.begin(), tiles_.end(), tile), tiles_.end()); }

void Termine::on_message(JsonObjectConst message) {
  for (AgendaTile *tile : tiles_) tile->answer(message);
}

bool Termine::settings(tessera::SettingsPage &page) {
  page.icon = "\U000F00ED";  // calendar
  page.number(text("setting_days"), 1, 60, 1, text("days_unit"), [this]() { return days_ahead(); },
              [this](int value) {
                if (!days_ahead_) return;
                auto call = days_ahead_->make_call();
                call.set_value(value);
                call.perform();
              });
  page.toggle(text("setting_location"), [this]() { return show_location(); },
              [this](bool on) {
                if (show_location_) on ? show_location_->turn_on() : show_location_->turn_off();
              });
  page.toggle(text("setting_end"), [this]() { return show_end(); },
              [this](bool on) {
                if (show_end_) on ? show_end_->turn_on() : show_end_->turn_off();
              });
  return true;
}

}  // namespace esphome::termine
