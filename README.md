# Upcoming Events

**No cloud needed.** Your events, calendars and weather come from your own Home Assistant and stay in your home. Nothing
leaves it, unless you turn on one extra: the small map in an event's details, which comes from OpenStreetMap. It is off
to start with, and the only reason for the label Cloud.

The coming events of up to seven Home Assistant calendars as one list on a tile, grouped by day ("Today",
"Tomorrow", "Tue 22 Dec"), each with its time, title and place (after a pin), and a stripe in the colour of its
calendar.

- A single cell shows the next event; 2x1 two or three, 2x2 five to seven, a tall tile a long list. A wide tile (four
  cells across on a 10-inch screen, or the whole page) puts the list in columns, read from left to right: up to twenty
  events.
- An event that runs now says "now" on a soft ground; a whole-day event says "all day"; an event of several days says
  "until Wed 23 Dec", and stands under Today while it runs.
- What does not fit is left out; there is no scrolling.
- The calendars' names and the weather have a column of their own at the right; titles and places end before it. A long
  title takes two lines where the tile has the height, a long place loses its last parts, from comma to comma.
- Without events it says how far it looked: "No events in the next 14 days", with the **Days ahead** you set.
- When Home Assistant cannot be asked, the tile keeps its last list and says "not up to date" in its top corner.

![From the next event on a single cell to a long list on a whole page](images/every-size.png)

![The list follows the look of your screen, light or dark](images/light-and-dark.png)

![Tap an event for its time, its whole place, its description and a small map of the streets around it](images/tap-for-details.png)

## Set up

1. Add the plugin to a screen in Tessera. The screen builds once.
2. In Layout, place the **Upcoming Events** tile from the library's Plugins group, at any size from a single cell to
   the whole page.
3. In the inspector, open **Calendar 1** and choose a calendar. Give it a colour, and a name if the calendar's own is
   long (with two calendars or more, the name stands in its colour beside each event). Do the same for up to six
   more calendars.
4. Optional: at the top of the inspector, set **Days ahead** (1 to 60, default 14) and choose a **Weather** entity.
   The tile then shows beside each event the weather of its day (its sign and highest temperature) from the entity's
   daily forecast. Each tile has its own, and a change needs no build. Set **Show the weather** to **Off**, or leave
   **Weather** empty, to hide it: the tile then shows no weather, asks for none and keeps no room for it.
5. Optional: **Show location**, **Show end time**, **Show weather**, **Show calendar names**, **Show all-day events**,
   **Show map** and **Next event large** (all on to start with, except the map and the next event large) and **Symbols**
   are settings of the screen, for all its tiles of Upcoming Events: on the screen's own settings page (hold the
   top bar, Settings, Plugins), in the plugin's details on the screen's Plugins tab in Tessera, or in Home Assistant. A
   change needs no build.

## Symbols and the next event large

- **Symbols** chooses which ones the list shows: **Event only** (to start with) one before the title, **Place only** a pin
  before the place, **Both** or **None**.
- The event's symbol is found by the words of its title, in German and English so far: "dentist" or "doctor" a cross,
  "birthday" a cake, "football" a runner, "bins" a bin. The precise one goes before the general one, then the first in
  the title counts. Without a known word there is no symbol, and the title stays in line with the others.
- An emoji in the title chooses the symbol as well, and is not shown itself.
- Words of your own go into the text **Upcoming Events own symbol words** of the screen's device in Home Assistant, each
  with a word that has a symbol, or an emoji: `JHV = meeting, Rex = dog, Skat = 🎮`. At most 250 characters.
- The symbols are Tessera's own. It has no scissors and no tooth, so a hairdresser gets none and a dentist the cross.
- **Next event large** shows today's next event with a time large at the top: "In 25 min", its title, time, place and
  weather, and while it runs how much is left. It needs a tile with room for two more events under it; else, and on days
  without another event, the tile shows the list alone.
- The 2.8-inch screens have too little room for the next event large and the events' symbols. They show the pin before a
  place, unless **Symbols** is **None**.

## Good to know

- The tile asks Home Assistant for the events (`calendar.get_events`, one call for all of its calendars) when it
  appears, every 15 minutes, just after midnight, and when you tap beside the events. Failed asks are tried again after
  1, 2 and then every 5 minutes.
- Tap an event for its details: a popup with its calendar, its whole title, when it is, its place and its description.
  The description is asked for at that moment, for that event alone, and shows a moment later (its first 48 bytes, as
  Home Assistant's answers reach the screen).
- With **Show map** on, the details of an event with a place also show a small map of the streets around it, with a
  pin on the place: OpenStreetMap's search finds the place, and its map tiles draw it. A place it does not know (a
  name rather than an address) shows no map, and a screen without room or memory for pictures (the CYD) shows none.
- The weather beside an event comes from the weather entity's daily forecast (`weather.get_forecasts`), asked with the
  events: as many days ahead as the weather service gives (often 5 to 10), the first 16 events of a tile. A weather
  entity without a daily forecast shows none. The weather now is not shown: for that, use a weather tile of its own.
- A place written on several lines (as a phone's calendar writes an address) is shown on one, its lines joined with
  commas.
- Times are shown in the screen's time zone and in its clock format (24 hours or AM/PM, as the screen is set).
- Home Assistant's answer reaches the screen bounded to about 3 KB: titles and places are cut at 48 bytes, and with many
  events the latest ones of each calendar are dropped. The tile then shows nothing after the last event it is sure of,
  so no event is missing in between. Lower **Days ahead** if a busy calendar crowds out the others.
- The colours are the screen's own theme colours nearest to each name, a little darker on the light look.
- Apart from the map, which is off to start with, nothing leaves your home: the plugin talks to Home Assistant only,
  through the Tessera app.

## Privacy

The label Cloud in the Tessera app comes from the map alone: the plugin works fully without it, and unless you
turn on **Show map**, nothing leaves your home.

The events, the calendars, the weather and its forecast stay in your home: the plugin asks Home Assistant for them
through the Tessera app.

Only the map asks a service outside: when you tap an event that has a place, and **Show map** is on, the Tessera app
sends that place (its text, without the event's title, time or calendar) to OpenStreetMap's search
(`nominatim.openstreetmap.org`), and loads the map tiles around the place it found (`tile.openstreetmap.org`). The app
keeps the answer for a month, so a place is asked about once. OpenStreetMap sees your home's internet address, as any
website you open does: see the [OpenStreetMap Foundation's privacy policy](https://osmfoundation.org/wiki/Privacy_Policy).
**Show map** is off until you turn it on; while it is off, nothing is sent.

## Tested on

- Guition JC8012P4A1C, 10.1 inches (1280 x 800)
- Guition ESP32-S3-4848S040, 4 inches (480 x 480)

Tried it on another screen? Tell me in an issue how it went.

## Languages

English, German, Dutch, French, Spanish, Italian, Polish, Portuguese, Hungarian and Russian. All but English and
German were translated with an AI assistant and not yet read by a native speaker: if a word is off in yours,
tell me in an issue.

## Made with AI

This plugin was written with an AI assistant (Claude) and tested on the screens above.
