#pragma once
#include <cstdint>
#include <cstring>
#include <string>

// The sign before an event's title, found by the words a person writes in a calendar. Nothing here is shown as text:
// a title without a known word gets no sign. Every sign is one of Tessera's own icons (design/icon-set.md); it has no
// scissors and no tooth, so a hairdresser gets none and a dentist the cross of every doctor.
namespace esphome::upcoming_events::signs {

// words: in capitals, folded (AE for Ä, SS for ß), between bars. A word stands alone in the title, "GRILL*" begins one,
// "*TURNEN" ends one, "*X*" is anywhere in it. rank: a precise sign (2) goes before a general one (1).
// place: its words count in an event's place as well.
struct Sign {
  uint32_t icon;
  uint8_t rank;
  bool place;
  const char *words;
};

static constexpr Sign SIGNS[] = {
    // plus, as a cross: doctors of every kind
    {0xF0415, 1, true,
     "*ARZT|*ARZTTERMIN|ARZT*|*AERZTIN|*AERZTE|ZAHN*|*ZAHN|ZAEHNE|DR|DRS|*PRAXIS|KLINIK*|*KLINIK|*KLINIKUM|"
     "KRANKENHAUS|IMPF*|*IMPFUNG|*UNTERSUCHUNG|VORSORGE*|U2|U3|U4|U5|U6|U7|U7A|U8|U9|J1|J2|MRT|*THERAPIE|"
     "*THERAPEUT|PHYSIO*|LOGOPAED*|ERGOTHERAPIE|KFO|KIEFER*|ORTHOPAED*|HAUTCHECK|HEBAMME|BLUTABNAHME|OP|DOCTOR|"
     "DOCTORS|DENTIST|DENTAL|HOSPITAL|CLINIC|GP|CHECKUP|VACCIN*|THERAPY|SURGERY|VET"},
    {0xF07C5, 2, true, "HNO|HNO*|HOERTEST|HOERGERAET*|HEARING|ENT"},              // ear-hearing
    {0xF0208, 2, true, "AUGEN*|OPTIKER*|SEHTEST|BRILLE|OPTICIAN|EYE|EYES"},       // eye
    {0xF00EB, 2, false, "*GEBURTSTAG|GEBURTSTAG*|GEB|BIRTHDAY|BIRTHDAYS|BDAY"},   // cake-variant
    {0xF1056, 1, false,
     "PARTY|*PARTY|*FEIER|*FEST|KARNEVAL|FASCHING|SILVESTER|KIRMES|EINSCHULUNG|CELEBRATION|FESTIVAL"},  // party-popper
    {0xF0E44, 2, false, "WEIHNACHT*|CHRISTMAS|XMAS|NIKOLAUS|WICHTELN|GESCHENK*|BESCHERUNG|HEILIGABEND"},  // gift
    {0xF070E, 1, false,
     "*TURNEN|*SPORT|SPORT*|*TRAINING|LAUFEN|JOGGEN|JOGGING|LAUFTREFF|YOGA|PILATES|FITNESS*|GYM|FUSSBALL*|HANDBALL*|"
     "TENNIS*|TISCHTENNIS|BASKETBALL*|VOLLEYBALL*|BALLETT|TANZEN|TANZ*|JUDO|KARATE|REITEN|KLETTERN|PUNKTSPIEL|RUN|"
     "RUNNING|FOOTBALL|SOCCER|WORKOUT|DANCE|DANCING|GYMNASTICS"},                 // run
    {0xF0606, 2, true, "SCHWIMM*|*SCHWIMMEN|SEEPFERDCHEN|FREIBAD|HALLENBAD|SWIM*|POOL"},  // pool
    {0xF00A3, 2, false, "FAHRRAD*|RADTOUR|RADFAHREN|BIKE|CYCLING"},               // bike
    {0xF0A43, 2, true, "HUND|HUNDE|HUNDE*|WELPE*|GASSI|DOG|DOGS|PUPPY"},          // dog
    {0xF011B, 2, false, "KATZE*|KATER|CAT|CATS|KITTEN"},                          // cat
    {0xF010B, 2, true,
     "AUTO|AUTOS|AUTOHAUS|*WERKSTATT|TUEV|REIFEN*|*REIFEN|KFZ*|FAHRSCHULE|FAHRSTUNDE|FAHRPRUEFUNG|WOHNWAGEN*|"
     "WOHNMOBIL*|INSPEKTION|CAR|MOT|TYRES|TIRES"},                                // car
    {0xF052C, 2, false, "ZUG|BAHN|BAHNHOF|ZUGFAHRT|BAHNFAHRT|TRAIN"},         // train
    {0xF00E7, 2, false, "BUS|SCHULBUS|REISEBUS|BUSFAHRT"},                        // bus
    {0xF001D, 2, false,
     "FLUG|ABFLUG|HINFLUG|RUECKFLUG|FLUGHAFEN|URLAUB|*URLAUB|URLAUBS*|REISE|FLIGHT|AIRPORT|VACATION|TRIP"},  // airplane
    {0xF05A8, 1, false, "FERIEN|*FERIEN|FERIEN*|FEIERTAG|HOLIDAY|HOLIDAYS"},      // white-balance-sunny
    {0xF0A79, 2, false, "MUELL*|*MUELL|*TONNE|TONNE*|SPERRMUELL|BINS|BIN COLLECTION|BIN DAY|TRASH|GARBAGE|RUBBISH"},  // trash-can
    {0xF044C, 2, false, "GELBER SACK|GELBE TONNE|WERTSTOFF*|ALTPAPIER|PAPIERTONNE|ALTGLAS|RECYCLING"},  // recycle
    {0xF0849, 1, false,
     "MEETING|*BESPRECHUNG|*VERSAMMLUNG|JHV|*SITZUNG|*VEREIN|VEREINS*|KONFERENZ|WORKSHOP|MITGLIEDER*|TREFFEN|"
     "*TREFFEN|STAMMTISCH|CONFERENCE"},                                           // account-group
    {0xF00D6, 1, false,
     "ARBEIT|*SCHICHT|BEWERBUNG*|VORSTELLUNGSGESPRAECH|BUERO|DIENSTREISE|WORK|SHIFT|INTERVIEW|OFFICE"},  // briefcase
    {0xF0A89, 1, false,
     "KITA|KINDERGARTEN|KIGA|HORT|KRABBELGRUPPE|*SCHULE|ELTERNABEND|ELTERNSPRECHTAG|ELTERNGESPRAECH|KLASSENFAHRT|"
     "KLASSENARBEIT|BABYSITTER|SCHOOL|PARENTS|DAYCARE|NURSERY"},                  // account-child
    {0xF068F, 2, false, "BABY|GEBURTSVORBEREITUNG"},                              // baby-carriage
    {0xF0322, 1, false, "ZOOM|TEAMS|ONLINE|WEBINAR|VIDEOCALL|VIDEOKONFERENZ"},    // laptop
    {0xF03F2, 1, false, "TELEFON*|TELKO|ANRUF|ANRUFEN|CALL|PHONE"},               // phone
    {0xF0387, 2, false, "CHOR|*CHOR|*KONZERT|KONZERT*|MUSIK*|CONCERT|MUSIC|CHOIR"},  // music-note
    {0xF0771, 2, false, "GITARRE*|GUITAR"},                                       // guitar-acoustic
    {0xF067D, 2, false, "KLAVIER*|PIANO"},                                        // piano
    {0xF0502, 2, false, "STAFFEL|SERIE|FOLGE|TV|SEASON|EPISODE"},                 // television
    {0xF0FCE, 2, true, "KINO*|FILM|FILMABEND|THEATER|MUSICAL|CINEMA|MOVIE*"},     // movie-open
    {0xF0A70, 1, true,
     "ESSEN|ABENDESSEN|MITTAGESSEN|FAMILIENESSEN|WEIHNACHTSESSEN|RESTAURANT*|DINNER|LUNCH|BRUNCH|BREAKFAST|PIZZA|"
     "FRUEHSTUECK*|PIZZERIA|TRATTORIA|RISTORANTE"},                               // silverware-fork-knife
    {0xF0E45, 2, false, "GRILL*|*GRILLEN|BBQ|BARBECUE"},                          // grill
    {0xF109F, 2, true, "KAFFEE*|CAFE|COFFEE"},                                    // coffee-maker
    {0xF02D1, 2, false, "HOCHZEIT*|*HOCHZEIT|JAHRESTAG|VALENTINSTAG|WEDDING|ANNIVERSARY"},  // heart
    {0xF02DC, 1, false,
     "UMZUG|HANDWERKER|SCHORNSTEINFEGER|HAUSVERWALTUNG|VERMIETER|BESICHTIGUNG|WOHNUNGS*|PLUMBER|ELECTRICIAN"},  // home
    {0xF00E2, 1, false, "PUTZEN|FENSTERPUTZER|REINIGUNG|HAUSPUTZ|CLEANING|CLEANER"},  // broom
    {0xF024A, 1, false, "GARTEN|GARTENARBEIT|GAERTNER*|RASEN*|GARDEN|GARDENER"},  // flower
    {0xF03D3, 1, false, "PAKET*|LIEFERUNG|DELIVERY|PARCEL"},                      // package
    {0xF0114, 1, false, "BANK|BANKTERMIN|STEUER*|TAX"},                           // cash
    {0xF0297, 1, false, "SPIELEABEND|GAMING"},                                    // gamepad-variant
};

// The signs of an emoji a person puts in the title.
static constexpr struct { uint32_t emoji, icon; } EMOJI[] = {
    {0x1F9B7, 0xF0415}, {0x1FA7A, 0xF0415}, {0x1F48A, 0xF0415}, {0x1F489, 0xF0415}, {0x1F3E5, 0xF0415},
    {0x1F442, 0xF07C5}, {0x1F441, 0xF0208}, {0x1F453, 0xF0208}, {0x1F382, 0xF00EB},
    {0x1F370, 0xF00EB}, {0x1F389, 0xF1056}, {0x1F38A, 0xF1056}, {0x1F381, 0xF0E44}, {0x1F384, 0xF0E44},
    {0x1F3C3, 0xF070E}, {0x1F938, 0xF070E}, {0x26BD, 0xF070E},  {0x1F3C0, 0xF070E}, {0x1F3BE, 0xF070E},
    {0x1F3D0, 0xF070E}, {0x1F483, 0xF070E}, {0x1F3CA, 0xF0606}, {0x1F6B4, 0xF00A3}, {0x1F6B2, 0xF00A3},
    {0x1F436, 0xF0A43}, {0x1F415, 0xF0A43}, {0x1F429, 0xF0A43}, {0x1F43E, 0xF0A43}, {0x1F431, 0xF011B},
    {0x1F408, 0xF011B}, {0x1F697, 0xF010B}, {0x1F699, 0xF010B}, {0x1F682, 0xF052C}, {0x1F686, 0xF052C},
    {0x1F68C, 0xF00E7}, {0x2708, 0xF001D},  {0x1F3D6, 0xF05A8}, {0x1F334, 0xF05A8}, {0x1F5D1, 0xF0A79},
    {0x267B, 0xF044C},  {0x1F465, 0xF0849}, {0x1F4BC, 0xF00D6}, {0x1F3EB, 0xF0A89}, {0x1F392, 0xF0A89},
    {0x1F476, 0xF068F}, {0x1F4BB, 0xF0322}, {0x1F4DE, 0xF03F2}, {0x260E, 0xF03F2},  {0x1F3B5, 0xF0387},
    {0x1F3B6, 0xF0387}, {0x1F3B8, 0xF0771}, {0x1F3B9, 0xF067D}, {0x1F4FA, 0xF0502}, {0x1F3AC, 0xF0FCE},
    {0x1F37F, 0xF0FCE}, {0x1F3AD, 0xF0FCE}, {0x1F37D, 0xF0A70}, {0x1F374, 0xF0A70}, {0x1F355, 0xF0A70},
    {0x1F356, 0xF0E45}, {0x2615, 0xF109F},  {0x2764, 0xF02D1},  {0x1F48D, 0xF02D1}, {0x1F3E0, 0xF02DC},
    {0x1F9F9, 0xF00E2}, {0x1F33B, 0xF024A}, {0x1F337, 0xF024A}, {0x1F4E6, 0xF03D3}, {0x1F4B6, 0xF0114},
    {0x1F3AE, 0xF0297},
};

// The next character of UTF-8 text, and `at` moved behind it.
inline uint32_t next_char(const char *text, size_t size, size_t &at) {
  const auto byte = [&](size_t i) { return i < size ? static_cast<unsigned char>(text[i]) : 0u; };
  const unsigned c = byte(at);
  const int more = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : 0;
  uint32_t code = more == 3 ? c & 0x07 : more == 2 ? c & 0x0F : more == 1 ? c & 0x1F : c;
  ++at;
  for (int i = 0; i < more && (byte(at) & 0xC0) == 0x80; ++i) code = code << 6 | (byte(at++) & 0x3F);
  return code;
}

// A character the screen's fonts do not have: an emoji, or what belongs to one (its skin, its joiner, its look).
inline bool is_emoji(uint32_t code) {
  return (code >= 0x1F000 && code <= 0x1FAFF) || (code >= 0x2600 && code <= 0x27BF) || code == 0xFE0F || code == 0x200D ||
         code == 0x20E3;
}

inline uint32_t emoji_sign(const char *text) {
  const size_t size = strlen(text);
  for (size_t at = 0; at < size;) {
    const uint32_t code = next_char(text, size, at);
    if (!is_emoji(code)) continue;
    for (const auto &e : EMOJI)
      if (e.emoji == code) return e.icon;
  }
  return 0;
}

// Between two words: any sign that is no letter and no digit (a letter beyond ASCII has bytes from 0x80 on).
inline bool gap(const std::string &text, size_t at) {
  if (at >= text.size()) return true;
  const unsigned char c = static_cast<unsigned char>(text[at]);
  return c < 0x80 && !((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z'));
}

// Where `word` (with its stars) is in the folded `text`: the start of the word it is in, or npos.
inline size_t find_word(const std::string &text, const char *word, size_t size) {
  const bool open_left = size && word[0] == '*';
  if (open_left) ++word, --size;
  const bool open_right = size && word[size - 1] == '*';
  if (open_right) --size;
  if (!size) return std::string::npos;
  for (size_t at = text.find(word, 0, size); at != std::string::npos; at = text.find(word, at + 1, size)) {
    if (!open_left && at && !gap(text, at - 1)) continue;
    if (!open_right && !gap(text, at + size)) continue;
    while (at && !gap(text, at - 1)) --at;
    return at;
  }
  return std::string::npos;
}

// The sign of a folded text: the precise one before a general one, then the first in it, then the longer word.
inline uint32_t find(const std::string &text, bool place) {
  uint32_t icon = 0;
  uint8_t rank = 0;
  size_t where = 0, length = 0;
  for (const Sign &sign : SIGNS) {
    if (sign.rank < rank || (place && !sign.place)) continue;
    for (const char *word = sign.words; *word;) {
      const char *bar = strchr(word, '|');
      const size_t size = bar ? static_cast<size_t>(bar - word) : strlen(word);
      const size_t at = find_word(text, word, size);
      if (at != std::string::npos &&
          (sign.rank > rank || at < where || (at == where && size > length))) {
        icon = sign.icon;
        rank = sign.rank;
        where = at;
        length = size;
      }
      word += size + (bar ? 1 : 0);
    }
  }
  return icon;
}

}  // namespace esphome::upcoming_events::signs
