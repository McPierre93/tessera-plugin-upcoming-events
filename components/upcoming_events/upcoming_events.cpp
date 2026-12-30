#include "upcoming_events.h"
#include "signs.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

namespace esphome::upcoming_events {

using tessera::Font;
namespace ui = tessera::ui;

// ---- Limits ----

static constexpr int SLOTS = 7;          // places for a calendar on a tile (the manifest's cal_1 .. cal_7)
static constexpr int MAX_ROWS = 20;      // events drawn at most (the manifest's memory counts these)
static constexpr int MAX_HEADS = 10;     // day headings drawn at most (a day goes on at the top of the next column)
static constexpr int MAX_COLS = 3;       // columns of a wide tile
static constexpr int MESSAGE_LINES = 3;  // lines of the words in the middle of a tile without events
static constexpr int MAX_KEPT = 64;      // events kept of one answer
static constexpr uint32_t PIN = 0xF034E; // mdi:map-marker, of Tessera's icon set: the sign before an event's place
static constexpr uint32_t CLOCK = 0xF0150;  // mdi:clock-outline: when, in an event's details
static constexpr uint32_t ABOUT = 0xF02FD;  // mdi:information-outline: its description, in its details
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

// A text in capitals, for the day headings, in the letters of Tessera's languages: ASCII, accented Latin (ä to Ä, ś to
// Ś, ő to Ő) and Cyrillic. ß stays. Every pair here is two bytes of UTF-8 in both cases, so the length stays the same.
static std::string capitals(const std::string &text) {
  std::string out = text;
  for (size_t i = 0; i < out.size(); ++i) {
    const unsigned char c = static_cast<unsigned char>(out[i]);
    if (c >= 'a' && c <= 'z') {
      out[i] = static_cast<char>(c - 32);
      continue;
    }
    if (c < 0xC3 || c > 0xDF || i + 1 >= out.size()) continue;
    unsigned code = (c & 0x1Fu) << 6 | (static_cast<unsigned char>(out[i + 1]) & 0x3Fu);
    if (code >= 0xE0 && code <= 0xFE && code != 0xF7) {
      code -= 0x20;  // à to þ
    } else if ((code >= 0x100 && code <= 0x130) || (code >= 0x132 && code <= 0x137) || (code >= 0x14A && code <= 0x177)) {
      code &= ~1u;  // Latin Extended-A, the small letter after its capital: ą, ę, ś, ő
    } else if ((code >= 0x139 && code <= 0x148) || (code >= 0x179 && code <= 0x17E)) {
      code -= code % 2 ? 0 : 1;  // the same, with the capital on the odd number: ł, ń, ź, ż
    } else if (code >= 0x430 && code <= 0x44F) {
      code -= 0x20;  // а to я
    } else if (code >= 0x450 && code <= 0x45F) {
      code -= 0x50;  // ё
    }
    out[i] = static_cast<char>(0xC0 | code >> 6);
    out[++i] = static_cast<char>(0x80 | (code & 0x3F));
  }
  return out;
}

// A text as the signs' words are written: in capitals, a letter with marks as the letters it stands for (AE for Ä, SS for
// ß, E for É); a letter of another alphabet stays, a sign beyond (an emoji, a long dash) becomes a space.
static std::string folded(const char *text) {
  const std::string from = capitals(text);
  std::string out;
  for (size_t i = 0; i < from.size(); ++i) {
    const unsigned char c = static_cast<unsigned char>(from[i]);
    if (c < 0x80) {
      out += from[i];
    } else if (c >= 0xE0) {
      while (i + 1 < from.size() && (from[i + 1] & 0xC0) == 0x80) ++i;
      out += ' ';
    } else if (c == 0xC3 && i + 1 < from.size()) {
      static const char *LETTERS = "AAAAAAACEEEEIIIIDNOOOOO OUUUUYT";
      const unsigned n = static_cast<unsigned char>(from[++i]) - 0x80u;
      if (n == 0x04) out += "AE";
      else if (n == 0x16) out += "OE";
      else if (n == 0x1C) out += "UE";
      else if (n == 0x1F) out += "SS";
      else out += n < 0x1F ? LETTERS[n] : ' ';
    } else {
      out += from[i];
    }
  }
  return out;
}

// A title as it is shown: without the emoji the screen's fonts lack, which would leave holes.
static std::string without_emoji(const char *text) {
  std::string out;
  const size_t size = strlen(text);
  for (size_t at = 0; at < size;) {
    const size_t from = at;
    if (signs::is_emoji(signs::next_char(text, size, at))) continue;
    if (text[from] == ' ' && (out.empty() || out.back() == ' ')) continue;
    out.append(text + from, at - from);
  }
  while (!out.empty() && out.back() == ' ') out.pop_back();
  return out.empty() ? std::string(text) : out;
}

// The sign a person's own words give a title: "JHV = Verein, Püppi = Hund", each with a word that has a sign (or an
// emoji) at its right.
static uint32_t own_sign(const std::string &title, const std::string &own) {
  for (size_t at = 0; at < own.size();) {
    const size_t end = std::min(own.find_first_of(",;\n", at), own.size());
    const std::string pair = own.substr(at, end - at);
    at = end + 1;
    const size_t is = pair.find('=');
    if (is == std::string::npos) continue;
    std::string word = folded(pair.substr(0, is).c_str());
    while (!word.empty() && word.back() == ' ') word.pop_back();
    word.erase(0, std::min(word.find_first_not_of(' '), word.size()));
    if (word.empty() || signs::find_word(title, word.c_str(), word.size()) == std::string::npos) continue;
    const std::string kind = pair.substr(is + 1);
    const uint32_t emoji = signs::emoji_sign(kind.c_str());
    return emoji ? emoji : signs::find(folded(kind.c_str()), false);
  }
  return 0;
}

// The sign before an event: of an emoji in its title, a person's own words, the words known, and last its place, as far
// as that is a name and no street ("Praxis Dr. Meier", not "An der Schule 6"). 0 for none: never a guess.
static uint32_t sign_of(const char *title, const char *where, const std::string &own) {
  uint32_t icon = signs::emoji_sign(title);
  const std::string words = folded(title);
  if (!icon) icon = own_sign(words, own);
  if (!icon) icon = signs::find(words, false);
  if (!icon) {
    std::string name = folded(where);
    name.resize(std::min(name.find(','), name.size()));
    if (name.find_first_of("0123456789") == std::string::npos) icon = signs::find(name, true);
  }
  return icon && ui::covers(ui::icon(icon), Font::ICON_SMALL) ? icon : 0;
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

// The sign of a weather condition, of Tessera's icon set (as Tessera's own weather tile draws it); 0 for none.
static uint32_t weather_icon(const char *condition) {
  static const struct { const char *condition; uint32_t icon; } SIGNS[] = {
      {"sunny", 0xF0599},           {"clear-night", 0xF0594},     {"partlycloudy", 0xF0595},
      {"cloudy", 0xF0590},          {"rainy", 0xF0597},           {"pouring", 0xF0596},
      {"snowy", 0xF0598},           {"snowy-rainy", 0xF067F},     {"fog", 0xF0591},
      {"hail", 0xF0592},            {"lightning", 0xF0593},       {"lightning-rainy", 0xF067E},
      {"windy", 0xF059D},           {"windy-variant", 0xF059D},
  };
  for (const auto &sign : SIGNS)
    if (strcmp(sign.condition, condition) == 0) return sign.icon;
  return 0;
}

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

// A calendar's text on one line: a break (a place "An der Bahn\nMeine" as a phone's calendar writes it) becomes
// `joint`, a tab a space, and spaces stand once with none at the ends.
static void one_line(char *out, size_t size, const char *text, const char *joint) {
  std::string line;
  for (const char *c = text; *c; ++c) {
    if (*c == '\r') continue;
    if (*c == '\n') {
      while (!line.empty() && line.back() == ' ') line.pop_back();
      if (!line.empty() && line.back() != ',') line += joint;
      else if (!line.empty()) line += ' ';
    } else {
      line += *c == '\t' ? ' ' : *c;
    }
  }
  std::string tidy;
  for (char ch : line)
    if (ch != ' ' || (!tidy.empty() && tidy.back() != ' ')) tidy += ch;
  while (!tidy.empty() && tidy.back() == ' ') tidy.pop_back();
  snprintf(out, size, "%s", tidy.c_str());
}

// How many lines `text` takes in `font` at `width`, broken between words as a label of several lines breaks it; at
// most `most`.
static int lines_of(const std::string &text, Font font, int width, int most) {
  if (text.empty()) return 0;
  // A space measured between two words: one alone has no width.
  const int space = ui::text_width("a a", font) - ui::text_width("aa", font);
  int lines = 1, used = 0;
  size_t at = 0;
  while (at < text.size()) {
    size_t end = text.find(' ', at);
    if (end == std::string::npos) end = text.size();
    const int w = ui::text_width(text.substr(at, end - at), font);
    if (used && used + space + w > width) {
      ++lines;
      used = 0;
    }
    if (!used && w > width) {  // a word wider than the line goes on over the next lines
      lines += (w - 1) / std::max(1, width);
      used = w % std::max(1, width);
    } else {
      used += (used ? space : 0) + w;
    }
    at = end + 1;
  }
  return std::min(lines, most);
}

// ---- The details of an event: a popup ----

// What the popup of an event shows; written by the tile that was tapped. The description comes a moment later, in an
// answer of its own (`asked` is that question's number).
struct Detail {
  char calendar[64] = {};
  Hue hue = Hue::GREEN;
  char title[52] = {};
  char when[96] = {};
  char place[52] = {};
  char notes[52] = {};
  uint32_t asked = 0;
  // Where the place is, once OpenStreetMap found it (the question `found` asked it): the map under the words.
  double lat = NAN, lon = NAN;
  uint32_t found = 0;
};

// The map of a place: 3 x 2 of OpenStreetMap's tiles at street level, the place in the middle one of the top row's
// half, so a pin stands on it with the streets around.
static constexpr int MAP_ZOOM = 16;
// The map: two tiles side by side across the card's width, so they stand about as large as they are and their words
// can be read; two rows of them where the card has the height. A tile lies whole in the card, or it gets no picture.
static constexpr int MAP_COLS = 2, MAP_ROWS = 2;
static constexpr double PI_ = 3.14159265358979323846;

// A place as a question to OpenStreetMap's search, in the letters the app lets a question have: an umlaut as its
// letter (the search reads "Olper" as "Ölper"), a sign as a space, at most 64 characters, cut between words.
static std::string place_query(const char *text) {
  std::string out;
  for (const unsigned char *c = reinterpret_cast<const unsigned char *>(text); *c; ++c) {
    if (*c == 0xC3 && c[1]) {
      const unsigned char n = *++c;
      // Latin-1 letters of two bytes: the letter without its marks.
      static const char *LETTERS = "AAAAAAACEEEEIIIIDNOOOOOxOUUUUYTsaaaaaaaceeeeiiiidnooooo/ouuuuyty";
      if (n == 0x9F) out += "ss";
      else if (n >= 0x80 && n <= 0xBF && LETTERS[n - 0x80] != 'x' && LETTERS[n - 0x80] != '/') out += LETTERS[n - 0x80];
      else out += ' ';
    } else if (*c >= 0x80) {
      while ((c[1] & 0xC0) == 0x80) ++c;  // another letter: left out
      out += ' ';
    } else if (isalnum(*c) || *c == '.' || *c == '-' || *c == '_' || *c == ':' || *c == '+') {
      out += static_cast<char>(*c);
    } else {
      out += ' ';
    }
  }
  std::string tidy;
  for (char ch : out)
    if (ch != ' ' || (!tidy.empty() && tidy.back() != ' ')) tidy += ch;
  while (!tidy.empty() && tidy.back() == ' ') tidy.pop_back();
  if (tidy.size() > 64) {
    tidy.resize(64);
    const size_t space = tidy.rfind(' ');
    if (space != std::string::npos && space > 20) tidy.resize(space);
    while (!tidy.empty() && tidy.back() == ' ') tidy.pop_back();
  }
  return tidy;
}
static Detail detail;

class DetailPopup;
static DetailPopup *detail_popup = nullptr;  // the popup on the glass, to show the description when it comes

class DetailPopup : public tessera::Popup {
 public:
  ~DetailPopup() override {
    if (detail_popup == this) detail_popup = nullptr;
  }

  void open(const tessera::PopupContext &c) override {
    width_ = c.width;
    key_ = c.key;
    corner_ = c.corner;
    // The first row, as high as the close key beside it: a dot and the calendar's name, in its colour.
    dot_ = ui::block(c.parent, theme::SLATE);
    lv_obj_set_style_radius(dot_, LV_RADIUS_CIRCLE, 0);
    who_ = ui::label(c.parent, Font::BODY_LARGE, theme::MUTED);
    title_ = ui::text(c.parent, Font::HEADLINE, theme::INK);
    static const uint32_t ICONS[ROWS] = {CLOCK, PIN, ABOUT};
    for (int i = 0; i < ROWS; ++i) {
      icons_[i] = ui::label(c.parent, Font::ICON_SMALL, theme::MUTED);
      ui::set_text(icons_[i], ui::icon(ICONS[i]));
      texts_[i] = ui::text(c.parent, Font::BODY_LARGE, theme::INK_SOFT);
    }
    // The map: its tiles first, the pin and the credit over them. Only where the screen shows pictures.
    height_ = c.height;
    if (ui::pictures()) {
      for (auto &tile : tiles_) {
        tile = ui::picture(c.parent);
        lv_obj_set_style_radius(tile, 0, 0);  // square, so the tiles meet as one map
        shown(tile, false);
      }
      pin_ = ui::label(c.parent, Font::ICON, theme::INK);
      ui::set_text(pin_, ui::icon(PIN));
      credit_ = ui::label(c.parent, Font::BODY, theme::SUBTLE);
      lv_obj_set_style_text_align(credit_, LV_TEXT_ALIGN_RIGHT, 0);
      ui::set_text(credit_, ui::covers("\u00A9", Font::BODY) ? "\u00A9 OpenStreetMap" : "(c) OpenStreetMap");
      shown(pin_, false);
      shown(credit_, false);
    }
    detail_popup = this;
    lay_out();
  }

  void on_theme() override { lay_out(); }

  void on_dismiss() override {
    if (detail_popup == this) detail_popup = nullptr;
  }

  // Every part from `detail`, from the top: the card is as high as what it holds.
  void lay_out() {
    if (!title_) return;
    const bool large = ui::large();
    const int g = ui::px(large ? 12 : 8);
    const int dot = ui::px(large ? 14 : 10);
    const lv_color_t colour = hue_color(detail.hue);
    fill(dot_, colour);
    place(dot_, 0, (key_ - dot) / 2, dot, dot);
    const int lw = ui::line_height(Font::BODY_LARGE);
    ui::set_text(who_, detail.calendar);
    lv_obj_set_style_text_color(who_, colour, 0);
    place(who_, dot + g, (key_ - lw) / 2, width_ - dot - g - corner_, lw);

    int y = key_ + g / 2;
    const int lh = ui::line_height(Font::HEADLINE);
    const int title_lines = std::max(1, lines_of(detail.title, Font::HEADLINE, width_, 3));
    ui::set_text(title_, detail.title);
    ui::set_color(title_, theme::INK);
    place(title_, 0, y, width_, title_lines * lh);
    y += title_lines * lh + g;

    const int ih = ui::line_height(Font::ICON_SMALL);
    const int iw = ui::text_width(ui::icon(PIN), Font::ICON_SMALL);
    const int tx = iw + g;
    const char *values[ROWS] = {detail.when, detail.place, detail.notes};
    for (int i = 0; i < ROWS; ++i) {
      const int lines = lines_of(values[i], Font::BODY_LARGE, width_ - tx, 3);
      shown(icons_[i], lines > 0);
      shown(texts_[i], lines > 0);
      if (!lines) continue;
      ui::set_color(icons_[i], theme::MUTED);
      ui::set_color(texts_[i], theme::INK_SOFT);
      ui::set_text(texts_[i], values[i]);
      // The icon beside the first line of its words.
      const int row_h = std::max(ih, lines * lw);
      place(icons_[i], 0, y + std::max(0, (lw - ih) / 2), iw, ih);
      place(texts_[i], tx, y + std::max(0, (ih - lw) / 2), width_ - tx, lines * lw);
      y += row_h + g / 2;
    }
    lay_out_map(y + g / 2, colour);
  }

 private:
  // The map under the words, once the place was found, as large as the room left lets it be; nothing without it.
  void lay_out_map(int y, lv_color_t colour) {
    const bool found = tiles_[0] && !std::isnan(detail.lat) && !std::isnan(detail.lon);
    const int credit_h = ui::line_height(Font::BODY);
    const int room = height_ - y - credit_h;
    const int side = std::min(width_ / MAP_COLS, room);
    const int rows = room >= side * 2 ? 2 : 1;
    const bool map = found && side >= ui::px(80);
    for (auto *tile : tiles_)
      if (tile) shown(tile, false);
    if (pin_) shown(pin_, map);
    if (credit_) shown(credit_, map);
    if (!map) return;

    // Where the place lies on the tiles of the zoom, in tiles. Its own tile, and beside it the one nearer to it, so it
    // stands between a quarter and three quarters of the width; with two rows, the nearer one above or below too.
    const double n = static_cast<double>(1 << MAP_ZOOM);
    const double lat = std::max(-85.0, std::min(85.0, detail.lat)) * PI_ / 180.0;
    const double fx = (detail.lon + 180.0) / 360.0 * n;
    const double fy = (1.0 - std::asinh(std::tan(lat)) / PI_) / 2.0 * n;
    const long x0 = static_cast<long>(std::floor(fx)) - (fx - std::floor(fx) < 0.5 ? 1 : 0);
    const long top = static_cast<long>(std::floor(fy)) - (rows == 2 && fy - std::floor(fy) < 0.5 ? 1 : 0);
    const long y0 = std::max(0L, std::min(static_cast<long>(n) - rows, top));
    const int left = (width_ - side * MAP_COLS) / 2;
    for (int row = 0; row < rows; ++row) {
      for (int col = 0; col < MAP_COLS; ++col) {
        lv_obj_t *tile = tiles_[row * MAP_COLS + col];
        const long tx = ((x0 + col) % static_cast<long>(n) + static_cast<long>(n)) % static_cast<long>(n);
        char url[80];
        snprintf(url, sizeof(url), "https://tile.openstreetmap.org/%d/%ld/%ld.png", MAP_ZOOM, tx, y0 + row);
        place(tile, left + col * side, y + row * side, side, side);
        ui::set_picture(tile, url, tessera::Fit::COVER);
        shown(tile, true);
      }
    }
    // The pin's point on the place, in the calendar's colour; kept on the map where the place lies near its edge.
    const int px = left + static_cast<int>((fx - x0) * side);
    const int py = std::max(y, std::min(y + rows * side, y + static_cast<int>((fy - y0) * side)));
    const int pw = ui::text_width(ui::icon(PIN), Font::ICON);
    const int ph = ui::line_height(Font::ICON);
    lv_obj_set_style_text_color(pin_, colour, 0);
    place(pin_, px - pw / 2, std::max(y, py - ph * 7 / 8), pw, ph);
    ui::set_color(credit_, theme::SUBTLE);
    place(credit_, left, y + side * rows, side * MAP_COLS, credit_h);
  }

  static constexpr int ROWS = 3;  // when, where, what about
  int width_ = 0, height_ = 0, key_ = 0, corner_ = 0;
  lv_obj_t *dot_{}, *who_{}, *title_{}, *icons_[ROWS]{}, *texts_[ROWS]{};
  lv_obj_t *tiles_[MAP_COLS * MAP_ROWS]{}, *pin_{}, *credit_{};
};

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

// Where an event stands on the tile, so a tap finds it.
struct Hit {
  int x = 0, y = 0, w = 0, h = 0;
  int event = -1;  // its index in the list
};

// The weather of a day, from the weather entity's daily forecast: its sign and its highest temperature.
struct Forecast {
  int32_t day = 0;
  uint32_t icon = 0;
  double high = NAN;
};
static constexpr int MAX_FORECAST = 16;
static constexpr int WEATHER_ROWS = 16;  // rows with a place for their day's weather (the tile's memory holds no more)

struct Row {
  // who: the calendar's name, in its colour; pin: the sign before the place on the second line
  lv_obj_t *glow{}, *stripe{}, *time{}, *title{}, *who{}, *pin{}, *meta{};
  // pin also carries the event's sign, on a line of its own above it, beside the title.
  lv_obj_t *sky{}, *degrees{};  // the day's weather at the right of the second line, when a weather entity is chosen
};

class AgendaTile : public tessera::Tile {
 public:
  explicit AgendaTile(UpcomingEvents *plugin) : plugin_(plugin) {}
  ~AgendaTile() override { plugin_->leave(this); }

  void create(const tessera::TileContext &c) override {
    width_ = c.width;
    height_ = c.height;
    // How far it looks ahead and what an event shows: options of the tile (a number may come as 14 or 14.0).
    const double days = c.options["days"] | 14.0;
    days_ = std::isnan(days) ? 14 : std::max(1, std::min(60, static_cast<int>(std::lround(days))));
    // The weather beside each event, from the daily forecast of the entity chosen for it; none chosen: nothing of it
    // is made, asked or drawn.
    const char *weather = c.options["weather"] | "";
    weather_on_ = strncmp(weather, "weather.", 8) == 0 && strlen(weather) < sizeof(weather_entity_);
    if (weather_on_) snprintf(weather_entity_, sizeof(weather_entity_), "%s", weather);
    // Shown beside the events, or "off": then as with no entity, nothing of it is made, asked or drawn. (1.1.0 had
    // "both", "events" and "now", which all show it beside the events now.)
    const char *where = c.options["weather_show"] | "events";
    weather_days_ = weather_on_ && strcmp(where, "off") != 0;
    // The calendars of the tile: a place without one is left out, a calendar named twice counts once.
    static const Hue DEFAULTS[SLOTS] = {Hue::GREEN, Hue::BLUE,    Hue::PINK,   Hue::YELLOW,
                                        Hue::PURPLE, Hue::MAGENTA, Hue::ORANGE};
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
    int made = 0;
    for (auto &row : rows_) {
      // The row's own box, the parent of all its parts: clear, or the soft ground of what runs now.
      row.glow = ui::block(c.parent, theme::ACCENT_TINT);
      lv_obj_set_style_pad_all(row.glow, 0, 0);
      lv_obj_set_style_border_width(row.glow, 0, 0);
      lv_obj_remove_flag(row.glow, LV_OBJ_FLAG_SCROLLABLE);
      lv_obj_remove_flag(row.glow, LV_OBJ_FLAG_CLICKABLE);
      lv_obj_add_flag(row.glow, LV_OBJ_FLAG_EVENT_BUBBLE);
      lv_obj_t *const box = row.glow;
      row.stripe = ui::block(box, theme::SLATE);
      lv_obj_set_style_radius(row.stripe, ui::px(2), 0);
      row.time = ui::label(box, Font::BODY_LARGE, theme::INK_SOFT);
      row.title = ui::text(box, Font::TITLE, theme::INK);  // one line, or two for a long title (`wrap` below)
      row.who = ui::label(box, Font::BODY, theme::MUTED);
      lv_obj_set_style_text_align(row.who, LV_TEXT_ALIGN_RIGHT, 0);
      row.pin = ui::label(box, Font::ICON_SMALL, theme::MUTED);
      ui::set_text(row.pin, ui::icon(PIN));
      row.meta = ui::label(box, Font::BODY, theme::MUTED);
      for (lv_obj_t *part : {row.glow, row.stripe, row.time, row.title, row.who, row.pin, row.meta}) shown(part, false);
      if (weather_days_ && made++ < WEATHER_ROWS) {
        row.sky = ui::label(box, Font::ICON_SMALL, theme::MUTED);
        row.degrees = ui::label(box, Font::BODY, theme::INK_SOFT);
        lv_obj_set_style_text_align(row.degrees, LV_TEXT_ALIGN_RIGHT, 0);
        shown(row.sky, false);
        shown(row.degrees, false);
      }
    }
    // The next event large, on top of the list: the first row, with these parts beside its own. Not on the small look.
    if (ui::large()) {
      lv_obj_t *const box = rows_[0].glow;
      hero_sign_ = ui::label(box, Font::ICON, theme::INK);
      hero_when_ = ui::label(box, Font::BODY, theme::INK_SOFT);
      hero_track_ = ui::block(box, theme::TRACK);
      hero_bar_ = ui::block(box, theme::ACCENT_ICON);
      for (lv_obj_t *part : {hero_track_, hero_bar_}) lv_obj_set_style_radius(part, LV_RADIUS_CIRCLE, 0);
      for (lv_obj_t *part : {hero_sign_, hero_when_, hero_track_, hero_bar_}) shown(part, false);
    }
    for (auto &head : heads_) {
      head = ui::label(c.parent, Font::BODY, theme::MUTED);
      shown(head, false);
    }
    middle_ = ui::text(c.parent, Font::BODY_LARGE, theme::MUTED);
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
    // The screen's settings: a switch paints again.
    const bool where = plugin_->show_location(), end = plugin_->show_end();
    if (where != show_place_ || end != show_end_) {
      show_place_ = where;
      show_end_ = end;
      dirty_ = true;
    }
    const bool names = plugin_->show_names(), all_day = plugin_->show_all_day(), sky = plugin_->show_weather();
    if (names != show_names_ || all_day != show_all_day_ || sky != show_sky_) {
      // The weather back on: its forecast was not asked for meanwhile, so ask now, unless the events' ask brings it.
      if (sky && !show_sky_ && weather_days_ && calendars_ && epoch < next_ask_) ask_forecast();
      show_names_ = names;
      show_all_day_ = all_day;
      show_sky_ = sky;
      dirty_ = true;
    }
    const Signs signs = plugin_->signs();
    const bool large = plugin_->next_large();
    const uint32_t words = fnv1_hash(plugin_->own_words());
    if (signs != signs_ || large != next_large_ || words != words_) {
      signs_ = signs;
      next_large_ = large;
      words_ = words;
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
      ui::set_color(row.pin, theme::MUTED);
      ui::set_color(row.meta, theme::MUTED);
      if (row.sky) ui::set_color(row.sky, theme::MUTED);
      if (row.degrees) ui::set_color(row.degrees, theme::INK_SOFT);
      fill(row.glow, ui::color(theme::ACCENT_TINT));
    }
    if (hero_when_) {
      ui::set_color(hero_sign_, theme::INK);
      ui::set_color(hero_when_, theme::INK_SOFT);
      fill(hero_track_, ui::color(theme::TRACK));
      fill(hero_bar_, ui::color(theme::ACCENT_ICON));
    }
    for (auto &head : heads_) ui::set_color(head, theme::MUTED);
    ui::set_color(middle_, theme::MUTED);
    ui::set_color(note_, theme::SUBTLE);
    paint(tessera::epoch());  // the stripes, the times and the calendars' names take their colours there
  }

  // A tap on an event shows its details; a tap beside the events asks again at once.
  void on_tap() override {
    const tessera::Point at = tessera::tap_point();
    for (int i = 0; i < hits_count_ && at.x >= 0; ++i) {
      const Hit &h = hits_[i];
      if (at.x >= h.x && at.x < h.x + h.w && at.y >= h.y && at.y < h.y + h.h && h.event >= 0 &&
          h.event < static_cast<int>(events_.size())) {
        show_details(events_[h.event]);
        return;
      }
    }
    if (calendars_ && !asked_) next_ask_ = 0;
  }

  // The app's answer to a question of the plugin: ours when it carries our number.
  void answer(JsonObjectConst message) {
    const uint32_t re = message["re"] | 0u;
    if (notes_asked_ && re == notes_asked_) {
      notes_asked_ = 0;
      take_notes(message);
      return;
    }
    if (forecast_asked_ && re == forecast_asked_) {
      forecast_asked_ = 0;
      take_forecast(message);
      return;
    }
    if (where_asked_ && re == where_asked_) {
      where_asked_ = 0;
      take_where(message);
      return;
    }
    if (!asked_ || re != asked_) return;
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
  // ---- The details of an event ----

  // The popup of an event, at once with what the tile has; its description is asked for, and shows when it comes.
  void show_details(const Event &e) {
    detail = Detail();
    snprintf(detail.calendar, sizeof(detail.calendar), "%s", slot_name(e.slot).c_str());
    detail.hue = slots_[e.slot].hue;
    snprintf(detail.title, sizeof(detail.title), "%s", without_emoji(e.title).c_str());
    snprintf(detail.when, sizeof(detail.when), "%s", when_of(e).c_str());
    snprintf(detail.place, sizeof(detail.place), "%s", e.place);
    tessera::show_popup(plugin_, "details", []() -> tessera::Popup * { return new DetailPopup(); });
    ask_notes(e);
    ask_where(e);
  }

  // Ask OpenStreetMap where the place is, for its map: only with the screen's setting on, on a screen that shows
  // pictures, and for an event with a place.
  void ask_where(const Event &e) {
    if (!plugin_->show_map() || !ui::pictures() || !e.place[0]) return;
    const std::string query = place_query(e.place);
    if (query.size() < 3) return;
    JsonDocument request;
    request["ask"] = "fetch:where";
    request["data"]["place"] = query;
    where_asked_ = tessera::send(plugin_, request.as<JsonObjectConst>());
    detail.found = where_asked_;
  }

  // The answer: where the place is, or nothing when OpenStreetMap does not know it (the popup then has no map).
  void take_where(JsonObjectConst message) {
    if (!(message["ok"] | false) || detail.found == 0) return;
    JsonVariantConst lat = message["result"]["lat"], lon = message["result"]["lon"];
    if (!lat.is<double>() || !lon.is<double>()) return;
    detail.lat = lat.as<double>();
    detail.lon = lon.as<double>();
    if (detail_popup) detail_popup->lay_out();
  }

  // When an event is, in words: "Heute · 16:00–17:00", "Mo, 04.01. – Fr, 08.01. · ganztägig",
  // "Mo, 04.01. 22:00 – Di, 05.01. 06:00".
  std::string when_of(const Event &e) const {
    const std::string range = std::string(" ") + dash_ + " ";
    if (e.all_day) {
      std::string out = day_name(e.first_day);
      if (e.last_day > e.first_day) out += range + day_name(e.last_day);
      return out + dot_ + word("all_day");
    }
    if (e.last_day > e.first_day)
      return day_name(e.first_day) + " " + tessera::clock_text(e.start) + range + day_name(e.last_day) + " " +
             tessera::clock_text(e.end);
    std::string out = day_name(e.first_day) + dot_ + tessera::clock_text(e.start);
    if (e.end > e.start) out += dash_ + tessera::clock_text(e.end);
    return out;
  }

  // A moment on the screen's clock as Home Assistant reads it without a zone (its own, which the screen shares).
  static std::string local_iso(int32_t day, int hour, int minute) {
    int y = 0;
    unsigned m = 0, d = 0;
    civil_date(day, y, m, d);
    char out[24];
    snprintf(out, sizeof(out), "%04d-%02u-%02uT%02d:%02d:00", y, m, d, hour, minute);
    return out;
  }

  // Ask for the events of its calendar in the minute it starts: the answer holds its description.
  void ask_notes(const Event &e) {
    std::string from, to;
    if (e.all_day) {
      from = local_iso(e.first_day, 0, 0);
      to = local_iso(e.first_day, 0, 1);
    } else {
      const tessera::LocalTime t = tessera::local_time(e.start);
      const int32_t day = civil_days(t.year, static_cast<unsigned>(t.month), static_cast<unsigned>(t.day));
      from = local_iso(day, t.hour, t.minute);
      to = t.hour == 23 && t.minute == 59 ? local_iso(day + 1, 0, 0) : local_iso(day, t.hour + (t.minute + 1) / 60,
                                                                                    (t.minute + 1) % 60);
    }
    JsonDocument request;
    request["ask"] = "call_service:calendar.get_events";
    request["data"]["entity_id"] = slots_[e.slot].entity;
    request["data"]["start_date_time"] = from;
    request["data"]["end_date_time"] = to;
    notes_asked_ = tessera::send(plugin_, request.as<JsonObjectConst>());
    notes_slot_ = e.slot;
    notes_key_ = e.key;
    snprintf(notes_title_, sizeof(notes_title_), "%s", e.title);
    detail.asked = notes_asked_;
  }

  // The answer about one event: its description, on one line of words (no breaks, no HTML tags).
  void take_notes(JsonObjectConst message) {
    if (!(message["ok"] | false) || detail.asked == 0) return;
    const int32_t offset = local_offset(tessera::epoch());
    JsonArrayConst list = calendar_of(message["result"], slots_[notes_slot_].entity)["events"];
    for (JsonObjectConst raw : list) {
      char title[sizeof(notes_title_)];
      one_line(title, sizeof(title), raw["summary"] | "", " ");
      if (strcmp(title, notes_title_) != 0) continue;
      const Moment start = parse_moment(raw["start"] | "", offset);
      const int64_t key = !start.ok ? INT64_MIN
                          : start.all_day ? static_cast<int64_t>(start.day) * 86400
                                          : static_cast<int64_t>(start.utc) + offset;
      if (key != notes_key_) continue;
      std::string notes;
      bool tag = false;
      for (const char *c = raw["description"] | ""; *c; ++c) {
        if (*c == '<') tag = true, notes += ' ';  // a tag (<br>, <p>) parts words
        else if (*c == '>' && tag) tag = false;
        else if (!tag) notes += (*c == '\n' || *c == '\r' || *c == '\t') ? ' ' : *c;
      }
      // Spaces once, none at the ends.
      std::string tidy;
      for (char ch : notes)
        if (ch != ' ' || (!tidy.empty() && tidy.back() != ' ')) tidy += ch;
      while (!tidy.empty() && tidy.back() == ' ') tidy.pop_back();
      snprintf(detail.notes, sizeof(detail.notes), "%s", tidy.c_str());
      if (detail_popup) detail_popup->lay_out();
      return;
    }
  }

  // Ask Home Assistant for the events of every calendar of the tile in one call, from now for the days set.
  void ask(uint32_t now) {
    JsonDocument request;
    request["ask"] = "call_service:calendar.get_events";
    JsonArray ids = request["data"]["entity_id"].to<JsonArray>();
    for (const auto &slot : slots_)
      if (slot.used) ids.add(slot.entity);
    request["data"]["duration"]["days"] = days_;
    asked_ = tessera::send(plugin_, request.as<JsonObjectConst>());
    asked_at_ = now;
    if (!asked_) failed(now);  // no app, or not connected: keep what we have
    if (weather_days_ && show_sky_) ask_forecast();
  }

  // Ask Home Assistant for the weather entity's daily forecast, with the events: the weather beside each of them.
  void ask_forecast() {
    JsonDocument request;
    request["ask"] = "call_service:weather.get_forecasts";
    request["data"]["entity_id"] = weather_entity_;
    request["data"]["type"] = "daily";
    forecast_asked_ = tessera::send(plugin_, request.as<JsonObjectConst>());
  }

  // The answer: {"weather.home": {"forecast": [{"datetime", "condition", "temperature", "templow", ...}]}}, each day
  // once, its local day from its time. A failed one keeps the days it had; an entity without a daily forecast has none.
  void take_forecast(JsonObjectConst message) {
    if (!(message["ok"] | false)) return;
    JsonArrayConst list = calendar_of(message["result"], weather_entity_)["forecast"];
    const int32_t offset = local_offset(tessera::epoch());
    int count = 0;
    for (JsonObjectConst raw : list) {
      if (count >= MAX_FORECAST) break;
      const Moment at = parse_moment(raw["datetime"] | "", offset);
      if (!at.ok) continue;
      Forecast f;
      f.day = at.all_day ? at.day : local_day(at.utc);
      f.icon = weather_icon(raw["condition"] | "");
      JsonVariantConst t = raw["temperature"];
      if (t.is<double>()) f.high = t.as<double>();
      if (count && forecast_[count - 1].day == f.day) continue;  // a day twice: its first
      forecast_[count++] = f;
    }
    forecast_count_ = count;
    dirty_ = true;
  }

  // The forecast of a day, or none.
  const Forecast *forecast_of(int32_t day) const {
    for (int i = 0; i < forecast_count_; ++i)
      if (forecast_[i].day == day && (forecast_[i].icon || !std::isnan(forecast_[i].high))) return &forecast_[i];
    return nullptr;
  }

  // A temperature in whole degrees, with the sign where the font has it.
  static std::string degrees_text(double value) {
    std::string out = std::to_string(static_cast<long>(std::lround(value)));
    if (out == "-0") out = "0";
    return out + (ui::covers("\u00B0", Font::BODY) ? "\u00B0" : "");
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
        one_line(e.title, sizeof(e.title), raw["summary"] | "", " ");
        one_line(e.place, sizeof(e.place), raw["location"] | "", ", ");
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

  // What stands in the time column and on the second line of an event shown under `day`: its place, which takes a pin
  // before it, and until when it goes on (`until`).
  void words_of(const Event &e, int32_t day, uint32_t now, std::string &time, std::string &where, std::string &until,
                bool &running) const {
    running = e.all_day ? (e.first_day <= today_ && today_ <= e.last_day) : (e.start <= now && now < e.end);
    const bool ends_that_day = e.last_day == day;
    if (e.all_day) {
      time = word("all_day");
    } else {
      time = running ? std::string(word("now")) : tessera::clock_text(e.start);
      if (show_end_ && ends_that_day && e.end > e.start) time += dash_ + tessera::clock_text(e.end);
    }
    where = show_place_ ? e.place : "";
    until = e.last_day > day ? tessera::fill(word("until"), "date", short_date(e.last_day)) : "";
  }

  // The second line in `room`, the pin's width `pin` included: the place and until when it goes on, else the place
  // without its last parts, from comma to comma ("Rathausmarkt" of "Rathausmarkt, Hamburg"), else until when alone, so a
  // date is never cut. The details of the event hold the whole place. `pinned`: it starts with the place.
  std::string second_line(const std::string &where, const std::string &until, int room, int pin, bool &pinned) const {
    pinned = !where.empty();
    if (!pinned) return until;
    const std::string tail = until.empty() ? "" : dot_ + until;
    const std::string whole = where + tail;
    if (pin + ui::text_width(whole, Font::BODY) <= room) return whole;
    for (size_t comma = where.rfind(','); comma != std::string::npos && comma > 0; comma = where.rfind(',', comma - 1)) {
      const std::string shorter = where.substr(0, comma) + tail;
      if (pin + ui::text_width(shorter, Font::BODY) <= room) return shorter;
    }
    if (until.empty()) return whole;
    pinned = false;
    return until;
  }

  // What a tile without events says: none in the days it looks ahead ("Keine Termine in den nächsten 7 Tagen"), or
  // just that there are none, where that does not fit whole.
  std::string nothing_ahead(int note_h) const {
    const std::string whole = days_ == 1 ? std::string(word("none_day")) : tessera::format(word("none_days"), days_);
    const int lines = lines_of(whole, Font::BODY_LARGE, width_, MESSAGE_LINES + 1);
    const int room = height_ - (stale_ ? note_h : 0);
    return lines <= MESSAGE_LINES && lines * ui::line_height(Font::BODY_LARGE) <= room ? whole : word("none");
  }

  void paint(uint32_t now) {
    // The signs, where the screen's font has them.
    dash_ = ui::covers("\u2013", Font::BODY_LARGE) ? "\u2013" : "-";
    dot_ = ui::covers("\u00B7", Font::BODY) ? " \u00B7 " : ", ";

    const int note_h = ui::line_height(Font::BODY);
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
        if (!over && (show_all_day_ || !e.all_day)) shown_events[count++] = i;
      }
      if (!count) message = nothing_ahead(note_h);
    }

    const int gap = ui::px(ui::large() ? 6 : 4);
    const std::string note = stale_ && have_list_ ? word("stale") : "";
    const int note_w = note.empty() ? 0 : std::min(width_ / 2, ui::text_width(note, Font::BODY) + ui::px(2));

    int used_rows = 0, used_heads = 0;
    hits_count_ = 0;
    const int head_line = ui::line_height(Font::BODY);
    const int weather_w = 0;  // nothing stands at the right of the first line
    if (!message.empty()) {
      // A word in the middle, and under it that the list is not up to date.
      const int h = ui::line_height(Font::BODY_LARGE) * std::max(1, lines_of(message, Font::BODY_LARGE, width_, MESSAGE_LINES));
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
      lay_out(shown_events, count, now, gap, note, note_w, weather_w, head_line, used_rows, used_heads);
    }
    for (int i = used_rows; i < MAX_ROWS; ++i) {
      for (lv_obj_t *part :
           {rows_[i].glow, rows_[i].stripe, rows_[i].time, rows_[i].title, rows_[i].who, rows_[i].pin, rows_[i].meta})
        shown(part, false);
      if (rows_[i].sky) shown(rows_[i].sky, false);
      if (rows_[i].degrees) shown(rows_[i].degrees, false);
    }
    for (int i = used_heads; i < MAX_HEADS; ++i) shown(heads_[i], false);
  }

  // The name a calendar goes by on the tile: the one given in the editor, else its own, else its id.
  std::string slot_name(int s) const {
    if (slots_[s].name[0]) return slots_[s].name;
    if (slots_[s].own_name[0]) return slots_[s].own_name;
    return strchr(slots_[s].entity, '.') + 1;
  }

  // How long, in short: "25 Min.", "1 Std. 30 Min.", from three hours on "3 Std.".
  std::string span_of(uint32_t seconds) const {
    const int minutes = std::max(1, static_cast<int>((seconds + 59) / 60));
    if (minutes < 60) return tessera::format(word("unit_min"), minutes);
    if (minutes >= 180) return tessera::format(word("unit_h"), (minutes + 30) / 60);
    const std::string hours = tessera::format(word("unit_h"), minutes / 60);
    return minutes % 60 ? hours + " " + tessera::format(word("unit_min"), minutes % 60) : hours;
  }

  void lay_out(const int *all, int count, uint32_t now, int gap, const std::string &note, int note_w, int weather_w,
               int head_line, int &used_rows, int &used_heads) {
    // The words of each event that may show, for the width of the time column.
    // `sky`: the weather of the day it stands under, when the forecast has that day (then it has a second line).
    struct Words { std::string time, title, where, until; bool running; int32_t day; const Forecast *sky; uint32_t sign; };
    Words words[MAX_ROWS];
    int order[MAX_KEPT];
    int n = 0;
    const std::string own = plugin_->own_words();
    // The events' signs, and the pins before the places. The small look has no room for signs, so it keeps its pins until
    // a person wants neither.
    const bool signs = ui::large() && (signs_ == Signs::EVENT || signs_ == Signs::BOTH);
    const bool pins = signs_ == Signs::PLACE || signs_ == Signs::BOTH || (!ui::large() && signs_ == Signs::EVENT);

    // The next event large: the first with a time that starts today (none that goes on for days), else none.
    int hero = -1;
    for (int i = 0; next_large_ && hero_when_ && hero < 0 && i < count; ++i) {
      const Event &e = events_[all[i]];
      if (!e.all_day && e.first_day == today_ && e.last_day <= today_ + 1) hero = all[i];
    }
    auto choose = [&]() {
      n = 0;
      for (int i = 0; i < count && n < MAX_ROWS - (hero >= 0 ? 1 : 0); ++i)
        if (all[i] != hero) order[n++] = all[i];
      for (int i = 0; i < n; ++i) {
        const Event &e = events_[order[i]];
        words[i].title = without_emoji(e.title);
        words[i].sign = signs ? sign_of(e.title, e.place, own) : 0;
        words[i].day = std::max(e.first_day, today_);
        words_of(e, words[i].day, now, words[i].time, words[i].where, words[i].until, words[i].running);
        words[i].sky = weather_days_ && show_sky_ ? forecast_of(words[i].day) : nullptr;
      }
    };
    choose();

    // A heading's line: the words' height, or with the weather shown the height of its sign. The weather stands at the
    // right of the top line, so a heading there (in the last column) ends before it.
    const int head_h = weather_w ? head_line : ui::line_height(Font::BODY);
    const int text_h = ui::line_height(Font::BODY);
    const int weather_room = weather_w ? weather_w + ui::px(ui::large() ? 12 : 8) : 0;
    const int title_h = ui::line_height(Font::TITLE);
    const int meta_h = ui::line_height(Font::BODY);
    // The pin is a sign of the top bar's icons, a little taller than the words: a second line with it takes its height.
    const int pin_h = ui::line_height(Font::ICON_SMALL);
    const int pin_w = ui::text_width(ui::icon(PIN), Font::ICON_SMALL);
    const int pinned_h = std::max(meta_h, pin_h);
    const int pin_room = pin_w + ui::px(ui::large() ? 6 : 4);
    // With more than one calendar, each event says whose it is, in the calendar's colour, at the right of its line,
    // unless the screen's setting hides the names.
    bool names = calendars_ > 1 && show_names_;
    // Without day headings, on a tile too low for one with an event under it (a single cell of a small screen).
    bool bare = false;

    // A wide tile (a large one on a 10-inch screen, the whole page) may put the list in columns, read from left to
    // right, each wide enough for a time and a title beside it: as many as it needs, so a short list keeps the whole
    // width. `run` lays the list out in `cols` columns; `dry` only counts what fits, without touching a part.
    const int gutter = ui::px(ui::large() ? 20 : 12);
    const int min_col = ui::text_width("00:00\u201300:00", Font::BODY_LARGE) * 16 / 5;
    const int max_cols = std::max(1, std::min(MAX_COLS, (width_ + gutter) / std::max(1, min_col + gutter)));
    const int list_h = height_;
    const int stripe_w = std::max(3, ui::px(4));
    const int inset = stripe_w + ui::px(ui::large() ? 10 : 6);

    // The room the weather takes at the right of a second line, the widest of the days the forecast has.
    int sky_room = 0;
    if (weather_days_ && show_sky_) {
      const int sign_w = ui::text_width(ui::icon(PIN), Font::ICON_SMALL) + ui::px(ui::large() ? 4 : 2);
      sky_room = sign_w + ui::text_width("0\u00B0", Font::BODY) + ui::px(2);
      for (const Forecast &f : forecast_) {
        if (f.day >= today_ && !std::isnan(f.high))
          sky_room = std::max(sky_room, sign_w + ui::text_width(degrees_text(f.high), Font::BODY) + ui::px(2));
      }
    }

    // The events whose title takes two lines, chosen below; and those whose title is too long for one, as `run` finds.
    bool wrap[MAX_ROWS] = {}, tight[MAX_ROWS] = {};

    // How many events `run` placed, and how many of them had to leave their second line out.
    // The next event large, over the list: how long until it starts (or how long it goes on), its title, when, where
    // and its weather, and while it runs how far it is.
    std::string hero_title, hero_count, hero_when, hero_who, hero_where;
    uint32_t hero_icon = 0;
    bool hero_runs = false;
    if (hero >= 0) {
      const Event &e = events_[hero];
      hero_runs = e.start <= now;
      hero_title = without_emoji(e.title);
      hero_icon = signs ? sign_of(e.title, e.place, own) : 0;
      hero_who = names ? slot_name(e.slot) : "";
      hero_where = show_place_ ? e.place : "";
      if (hero_runs) {
        const std::string running = word("now");
        const size_t first = static_cast<unsigned char>(running[0]) >= 0xC0 ? 2 : 1;  // a letter of two bytes
        hero_count = capitals(running.substr(0, first)) + running.substr(first);
        hero_count += dot_ + tessera::fill(word("left"), "x", span_of(e.end - now));
      } else {
        hero_count = tessera::fill(word("in"), "x", span_of(e.start - now));
      }
      hero_when = tessera::clock_text(e.start);
      if (show_end_ && e.end > e.start) hero_when += dash_ + tessera::clock_text(e.end);
      if (!hero_runs) hero_when = std::string(word("today")) + ", " + hero_when;
    }
    const Forecast *const hero_sky = hero >= 0 && weather_days_ && show_sky_ ? forecast_of(today_) : nullptr;
    // Lays it out in `col_w`, or only measures it (`dry`): its height.
    auto lay_hero = [&](int col_w, bool dry) -> int {
      const int pad = ui::px(12), bar_h = ui::px(6), side_gap = ui::px(12);
      const int left = pad + stripe_w + ui::px(10), inner = col_w - left - pad;
      const int count_h = ui::line_height(Font::BODY_LARGE), big_h = ui::line_height(Font::HEADLINE);
      const int who_w = hero_who.empty() ? 0 : std::min(ui::text_width(hero_who, Font::BODY) + ui::px(2), inner / 3);
      const int edge = std::max(who_w, sky_room);
      const int free_w = inner - (edge ? edge + side_gap : 0);
      const int sign_w = hero_icon ? ui::text_width(ui::icon(hero_icon), Font::ICON) + ui::px(8) : 0;
      const int lines = std::max(1, lines_of(hero_title, Font::HEADLINE, free_w - sign_w, 2));
      // The title's lines, with the air its sign needs, which is taller than a line of them.
      const int sign_h = hero_icon ? ui::line_height(Font::ICON) : 0;
      const int title_y = pad + count_h + std::max(0, sign_h - big_h) / 2 + ui::px(2);
      const int when_y = title_y + big_h * lines + (lines == 1 ? std::max(0, sign_h - big_h) / 2 : 0) + ui::px(2);
      const int where_y = when_y + pinned_h;
      const int bar_y = where_y + (hero_where.empty() ? 0 : pins ? pinned_h : meta_h) + ui::px(6);
      const int h = (hero_runs ? bar_y + bar_h : bar_y - ui::px(6)) + pad;
      if (dry) return h;

      const Event &e = events_[hero];
      Row &row = rows_[0];
      const lv_color_t colour = hue_color(slots_[e.slot].hue);
      hits_[0] = Hit{0, 0, col_w, h, hero};
      place(row.glow, 0, 0, col_w, h);
      shown(row.glow, true);
      lv_obj_set_style_bg_opa(row.glow, hero_runs ? LV_OPA_COVER : LV_OPA_50, 0);
      fill(row.stripe, colour);
      place(row.stripe, pad, pad, stripe_w, h - 2 * pad);
      shown(row.stripe, true);
      ui::set_font(row.time, Font::BODY_LARGE);
      ui::set_color(row.time, theme::ACCENT_ICON);
      ui::set_text(row.time, hero_count);
      place(row.time, left, pad, inner - (who_w ? who_w + side_gap : 0), count_h);
      shown(row.time, true);
      ui::set_text(row.who, hero_who);
      lv_obj_set_style_text_color(row.who, colour, 0);
      place(row.who, left + inner - who_w, pad + (count_h - meta_h) / 2, who_w, meta_h);
      shown(row.who, who_w > 0);
      if (hero_icon) {
        ui::set_text(hero_sign_, ui::icon(hero_icon));
        place(hero_sign_, left, title_y + (big_h - sign_h) / 2, sign_w, sign_h);
      }
      ui::set_font(row.title, Font::HEADLINE);
      ui::set_text(row.title, hero_title);
      place(row.title, left + sign_w, title_y, free_w - sign_w, big_h * lines);
      shown(row.title, true);
      ui::set_text(hero_when_, hero_when);
      place(hero_when_, left, when_y + (pinned_h - meta_h) / 2, free_w, meta_h);
      const bool pin = pins && !hero_where.empty();
      if (!hero_where.empty()) {
        const int indent = pin ? pin_room : 0, where_h = pin ? pinned_h : meta_h;
        bool placed = false;
        ui::set_text(row.meta, second_line(hero_where, "", free_w, indent, placed));
        ui::set_text(row.pin, ui::icon(PIN));
        place(row.pin, left, where_y + (pinned_h - pin_h) / 2, pin_w, pin_h);
        place(row.meta, left + indent, where_y + (where_h - meta_h) / 2, free_w - indent, meta_h);
      }
      shown(row.pin, pin);
      shown(row.meta, !hero_where.empty());
      if (row.sky) {
        const std::string sign = hero_sky && hero_sky->icon ? ui::icon(hero_sky->icon) : "";
        const bool has_sign = !sign.empty() && ui::covers(sign.c_str(), Font::ICON_SMALL);
        const std::string temp = hero_sky && !std::isnan(hero_sky->high) ? degrees_text(hero_sky->high) : "";
        const int tw = temp.empty() ? 0 : ui::text_width(temp, Font::BODY) + ui::px(2);
        ui::set_text(row.degrees, temp);
        place(row.degrees, left + inner - tw, when_y + (pinned_h - meta_h) / 2, tw, meta_h);
        ui::set_text(row.sky, sign);
        const int sw = has_sign ? ui::text_width(sign, Font::ICON_SMALL) : 0;
        place(row.sky, left + inner - tw - sw - ui::px(4), when_y + (pinned_h - pin_h) / 2, sw, pin_h);
        shown(row.degrees, tw > 0);
        shown(row.sky, has_sign);
      }
      if (hero_runs) {
        const uint32_t length = std::max<uint32_t>(1, e.end - e.start);
        const int done = static_cast<int>(static_cast<uint64_t>(inner) * std::min(length, now - e.start) / length);
        place(hero_track_, left, bar_y, inner, bar_h);
        place(hero_bar_, left, bar_y, std::max(bar_h, done), bar_h);
      }
      return h;
    };
    int note_x = 0, note_y = (head_h - text_h) / 2;  // where the first heading stands, for the note beside it

    struct Flow { int placed = 0, squeezed = 0, col_w = 0; };
    auto run = [&](int cols, bool dry) -> Flow {
      Flow f;
      const int col_w = (width_ - gutter * (cols - 1)) / cols;
      f.col_w = col_w;
      // Side by side (time, then title) where the time column takes at most two fifths of the column, else one under
      // the other (the time above the title), as on a single cell.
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
      const int line_h = side ? std::max(time_h, title_h) : time_h + title_h;
      const int note_room = std::min(note_w, col_w / 2);
      // The calendars' names and the weather stand in one column at the right, as wide as the widest of them on the tile:
      // every title and place ends before it, also where an event has no weather yet, so the list keeps one edge.
      const int line_w = side ? col_w - inset - column - ui::px(4) : col_w - inset - ui::px(4);
      const int side_gap = ui::px(ui::large() ? 12 : 8);
      int names_w = 0;
      for (int i = 0; names && i < n; ++i)
        names_w = std::max(names_w, ui::text_width(slot_name(events_[order[i]].slot), Font::BODY) + ui::px(2));
      names_w = std::min(names_w, line_w / 3);
      // With the title under the time, the name is on the line of the time: only the weather's width counts below it.
      const int edge = std::max(side ? names_w : 0, sky_room);
      const int whole_w = edge ? line_w - edge - side_gap : line_w;
      // The events' signs stand in a column of their own before the titles, over the pins: kept free for an event
      // without one, so every title starts at the same place. None where that leaves a title too little.
      const bool signed_ = signs && !bare && whole_w - pin_room >= title_h * 7;
      const int lead = signed_ ? pin_room : 0;
      const int title_w = whole_w - lead;
      const int base = hero >= 0 ? 1 : 0;  // the first row is the next event large

      int rows = 0, heads = 0, y = base ? lay_hero(col_w, dry) : 0, col = 0;
      int32_t day = INT32_MIN;
      for (int i = 0; i < n && rows + base < MAX_ROWS; ++i) {
        const Event &e = events_[order[i]];
        const Words &w = words[i];
        const int x0 = col * (col_w + gutter);
        const bool new_day = !bare && w.day != day;
        const int head_space = new_day ? (y ? gap * 2 : 0) + head_h + gap / 2 : 0;
        // The calendar's name stands at the right end of the line, the title takes the rest: beside the title, or
        // on a narrow tile beside the time above it. The name takes at most a third of the line.
        const std::string who = names ? slot_name(e.slot) : "";
        const int who_w = names ? std::min(ui::text_width(who, Font::BODY) + ui::px(2), line_w / 3) : 0;
        const int who_gap = who_w ? who_w + side_gap : 0;
        tight[i] = ui::text_width(w.title, Font::TITLE) > title_w;
        const int first_h = line_h + (wrap[i] ? title_h : 0);  // the time and the title, above the second line
        const bool second = !w.where.empty() || !w.until.empty() || w.sky;
        int row_h = first_h + (!second ? 0 : (pins && !w.where.empty()) || w.sky ? pinned_h : meta_h);
        // A day heading needs room for its first event under it. What does not fit goes on in the next column, under
        // its day's heading again; in the last column an event whose second line does not fit goes without.
        if (y + head_space + row_h > list_h) {
          if (y && col + 1 < cols) {
            ++col;
            y = 0;
            day = INT32_MIN;
            --i;
            continue;
          }
          if (second && y + head_space + first_h <= list_h) {
            row_h = first_h;
            ++f.squeezed;
          } else {
            break;
          }
        }
        if (new_day) {
          if (heads >= MAX_HEADS) break;
          y += y ? gap * 2 : 0;
          if (!dry) {
            lv_obj_t *head = heads_[heads];
            ui::set_text(head, capitals(day_name(w.day)));
            // The first heading leaves room on its right for the note that the list is not up to date, a heading on
            // the top line of the last column for the weather.
            int right = heads == 0 && !note.empty() ? note_room + ui::px(6) : 0;
            if (y == 0 && col == cols - 1) right += weather_room;
            if (heads == 0) {
              note_x = x0;
              note_y = y + (head_h - text_h) / 2;
            }
            place(head, x0, y + (head_h - text_h) / 2, col_w - right, text_h);
            shown(head, true);
          }
          ++heads;
          y += head_h + gap / 2;
          day = w.day;
        }
        if (!dry) {
          hits_[base + rows] = Hit{x0, y, col_w, row_h, order[i]};
          Row &row = rows_[base + rows];
          const lv_color_t colour = hue_color(slots_[e.slot].hue);
          fill(row.stripe, colour);
          // The row's box holds its parts, placed in it: `at` takes the tile's place and gives the box's.
          const int bx = x0, by = y;
          auto at = [&](lv_obj_t *part, int px_, int py_, int pw, int ph) { place(part, px_ - bx, py_ - by, pw, ph); };
          place(row.glow, x0, y, col_w, row_h);
          shown(row.glow, true);
          // What runs now stands on a soft ground, its time in the accent.
          lv_obj_set_style_bg_opa(row.glow, w.running ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
          at(row.stripe, x0, y + ui::px(2), stripe_w, row_h - ui::px(4));
          shown(row.stripe, true);
          ui::set_font(row.time, time_font);
          ui::set_color(row.time, w.running ? theme::ACCENT_ICON : theme::INK_SOFT);
          ui::set_text(row.time, w.time);
          ui::set_font(row.title, Font::TITLE);
          ui::set_text(row.title, w.title);
          if (names) {
            ui::set_text(row.who, who);
            lv_obj_set_style_text_color(row.who, colour, 0);
          }
          const int title_lines = wrap[i] ? 2 : 1;
          if (side) {
            at(row.time, x0 + inset, y + (line_h - time_h) / 2, column - ui::px(4), time_h);
            at(row.title, x0 + inset + column + lead, y + (line_h - title_h) / 2, title_w, title_h * title_lines);
            if (who_w) at(row.who, x0 + col_w - ui::px(4) - who_w, y + (line_h - meta_h) / 2, who_w, meta_h);
          } else {
            at(row.time, x0 + inset, y, line_w - who_gap - (bare ? note_room : 0), time_h);
            at(row.title, x0 + inset + lead, y + time_h, title_w, title_h * title_lines);
            if (who_w) at(row.who, x0 + col_w - ui::px(4) - who_w, y + (time_h - meta_h) / 2, who_w, meta_h);
          }
          shown(row.time, true);
          shown(row.title, true);
          shown(row.who, who_w > 0);
          const bool lower = row_h > first_h;
          const bool meta = lower && !(w.where.empty() && w.until.empty());
          bool pin = false;
          // The day's weather at the right end of the second line: its sign and its highest temperature.
          int sky_w = 0;
          if (row.sky) {
            const bool sky = lower && w.sky;
            const std::string sign = sky && w.sky->icon ? ui::icon(w.sky->icon) : "";
            const bool has_sign = !sign.empty() && ui::covers(sign.c_str(), Font::ICON_SMALL);
            const std::string temp = sky && !std::isnan(w.sky->high) ? degrees_text(w.sky->high) : "";
            const int mh = row_h - first_h;
            int x = x0 + col_w - ui::px(4);
            if (!temp.empty()) {
              const int tw = ui::text_width(temp, Font::BODY) + ui::px(2);
              x -= tw;
              ui::set_text(row.degrees, temp);
              at(row.degrees, x, y + first_h + (mh - meta_h) / 2, tw, meta_h);
            }
            if (has_sign) {
              const int sw = ui::text_width(sign, Font::ICON_SMALL);
              x -= sw + (temp.empty() ? 0 : ui::px(ui::large() ? 4 : 2));
              ui::set_text(row.sky, sign);
              at(row.sky, x, y + first_h + (mh - pin_h) / 2, sw, pin_h);
            }
            shown(row.degrees, !temp.empty());
            shown(row.sky, has_sign);
            if (!temp.empty() || has_sign) sky_w = x0 + col_w - ui::px(4) - x + side_gap;
          }
          if (meta) {
            const int mx = x0 + inset + column;
            const int mh = row_h - first_h;
            int room = std::max(0, line_w - (edge ? std::max(sky_w, edge + side_gap) : sky_w));
            bool placed = false;  // it starts with the place
            ui::set_text(row.meta, second_line(w.where, w.until, room, pins ? pin_room : lead, placed));
            pin = pins && placed;
            // A date is never cut: until when it goes on may stand in the free part of that column.
            if (!placed && ui::text_width(w.until, Font::BODY) > room - lead) room = std::max(0, line_w - sky_w);
            const int indent = pin ? pin_room : lead;
            at(row.meta, mx + indent, y + first_h + (mh - meta_h) / 2, room - indent, meta_h);
          }
          // One label for the sign beside the title and the pin under it, as far apart as the two lines are.
          // It is as wide as one of them, so the pin goes to a second line without a line break (which the font lacks).
          const uint32_t sign = signed_ ? w.sign : 0;
          if (sign || pin) {
            const int pin_y = y + first_h + (row_h - first_h - pin_h) / 2;
            const int title_y = side ? y + (line_h - title_h) / 2 : y + time_h;
            const int sign_y = std::max(y, title_y + (title_h - pin_h) / 2);
            const int top = sign ? sign_y : pin_y, bottom = (pin ? pin_y : sign_y) + pin_h;
            lv_obj_set_style_text_line_space(row.pin, sign && pin ? pin_y - sign_y - pin_h : 0, 0);
            ui::set_text(row.pin, (sign ? ui::icon(sign) : std::string()) + (pin ? ui::icon(PIN) : std::string()));
            at(row.pin, x0 + inset + column, top, pin_w, bottom - top);
          }
          shown(row.pin, sign || pin);
          shown(row.meta, meta);
        }
        ++rows;
        y += row_h + gap;
      }
      f.placed = rows;
      if (!dry) {
        used_rows = base + rows;
        used_heads = heads;
        hits_count_ = base + rows;
        if (!heads) note_y = y + gap;  // under the next event, when it is the only one
      }
      return f;
    };

    // The next event large only where the list keeps at least two events under it, or all there are.
    if (hero >= 0) {
      const int height = lay_hero((width_ - gutter * (max_cols - 1)) / max_cols, true);
      if (height > list_h || run(max_cols, true).placed < std::min(n, 2)) {
        hero = -1;
        choose();
      }
    }

    // Not even the first event under its heading: the events alone, with their day in place of the end and the name.
    if (n && !run(max_cols, true).placed) {
      bare = true;
      names = false;
      for (int i = 0; i < n; ++i) {
        const Event &e = events_[order[i]];
        if (words[i].day == today_) continue;
        words[i].time = day_name(words[i].day) + (e.all_day ? "" : " " + tessera::clock_text(e.start));
      }
    }

    // The fewest columns that hold every event with its place; else as many as the tile takes.
    int cols = max_cols;
    for (int c = 1; c < max_cols; ++c) {
      const Flow f = run(c, true);
      if (f.placed >= n && !f.squeezed) {
        cols = c;
        break;
      }
    }
    // A title too long for its line takes two, from the top, wherever the tile has the height left: never at the cost
    // of another event or its second line. Else it ends with dots; the details hold it whole.
    const Flow plain = run(cols, true);
    for (int i = 0; i < plain.placed; ++i) {
      if (!tight[i]) continue;
      wrap[i] = true;
      const Flow f = run(cols, true);
      if (f.placed < plain.placed || f.squeezed > plain.squeezed) wrap[i] = false;
    }
    const int col_w = run(cols, false).col_w;
    note_w = std::min(note_w, col_w / 2);

    // The note, on the first heading's line: before the weather when both share it.
    if (!note.empty()) {
      ui::set_text(note_, note);
      lv_obj_set_style_text_align(note_, LV_TEXT_ALIGN_RIGHT, 0);
      const int before = cols == 1 ? weather_room : 0;
      place(note_, note_x + col_w - note_w - before, note_y, note_w, text_h);
    }
    if (hero_when_) {
      shown(hero_sign_, hero >= 0 && hero_icon);
      shown(hero_when_, hero >= 0);
      shown(hero_track_, hero >= 0 && hero_runs);
      shown(hero_bar_, hero >= 0 && hero_runs);
    }
    shown(note_, !note.empty());
  }

  UpcomingEvents *plugin_;
  Slot slots_[SLOTS];
  int calendars_ = 0;
  int width_ = 0, height_ = 0;

  // The list, kept until a newer one comes.
  tessera::List<Event> events_;
  bool have_list_ = false, stale_ = false;
  int failures_ = 0;
  uint32_t asked_ = 0, asked_at_ = 0, next_ask_ = 0;

  // The tile's options, and what the paint depends on.
  int days_ = 14;
  bool show_place_ = true, show_end_ = true, dirty_ = true;
  bool show_names_ = true, show_all_day_ = true, show_sky_ = true;
  Signs signs_ = Signs::EVENT;
  bool next_large_ = false;
  uint32_t words_ = 0;  // a hash of the person's own words for the signs
  int32_t today_ = 0;
  uint32_t minute_ = 0;
  const char *dash_ = "-", *dot_ = ", ";  // short signs, chosen again at every paint

  Row rows_[MAX_ROWS];
  Hit hits_[MAX_ROWS];
  int hits_count_ = 0;
  lv_obj_t *heads_[MAX_HEADS]{};
  lv_obj_t *hero_sign_{}, *hero_when_{}, *hero_track_{}, *hero_bar_{};  // of the next event large

  // The question about the description of a tapped event, and which event it was.
  uint32_t notes_asked_ = 0;
  uint8_t notes_slot_ = 0;
  int64_t notes_key_ = 0;
  char notes_title_[52] = {};
  uint32_t where_asked_ = 0;  // the question where a tapped event's place is
  lv_obj_t *middle_{}, *note_{};

  // The weather, when an entity is chosen for it: its condition and temperature, and the two parts that show them.
  bool weather_on_ = false, weather_days_ = false;
  char weather_entity_[96] = {};
  Forecast forecast_[MAX_FORECAST];
  int forecast_count_ = 0;
  uint32_t forecast_asked_ = 0;
};

// ---- The plugin ----

void UpcomingEvents::setup() { add_tile("agenda", [this]() { return new AgendaTile(this); }); }

void UpcomingEvents::join(AgendaTile *tile) { tiles_.push_back(tile); }

void UpcomingEvents::leave(AgendaTile *tile) { tiles_.erase(std::remove(tiles_.begin(), tiles_.end(), tile), tiles_.end()); }

bool UpcomingEvents::settings(tessera::SettingsPage &page) {
  page.icon = "\U000F00ED";  // calendar
  // A row for each switch, on while the switch is missing (as the settings above read it).
  auto row = [&](const char *label, switch_::Switch *s) {
    page.toggle(text(label), [s]() { return !s || s->state; },
                [s](bool on) {
                  if (s) on ? s->turn_on() : s->turn_off();
                });
  };
  row("setting_location", show_location_);
  row("setting_end", show_end_);
  row("setting_weather", show_weather_);
  row("setting_names", show_names_);
  row("setting_all_day", show_all_day_);
  row("setting_map", show_map_);
  if (signs_) {
    page.choice(text("setting_signs"), {text("signs_event"), text("signs_place"), text("signs_both"), text("signs_none")},
                [this]() { return static_cast<int>(signs()); },
                [this](int i) { signs_->make_call().set_index(i).perform(); });
  }
  if (ui::large()) row("setting_next", next_large_);  // the small look has no room for it
  return true;
}

void UpcomingEvents::on_message(JsonObjectConst message) {
  for (AgendaTile *tile : tiles_) tile->answer(message);
}

}  // namespace esphome::upcoming_events
