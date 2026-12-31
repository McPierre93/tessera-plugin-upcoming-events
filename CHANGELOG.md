# Changelog

## 1.3.2 - 2026-12-31
- A symbol before an event's title, found by its words: a cake for a birthday, a cross for a doctor, a car for the garage,
  in German and English so far. An emoji in the title gives it too, and **Upcoming Events own symbol words** in Home
  Assistant takes words of your own. An event without a known word gets none, and every title starts at the same place.
- **Symbols** chooses which ones the list shows: **Event only** (to start with), **Place only**, **Both** or **None**. So the
  pin before a place is gone from the list after the update; **Place only** brings back the list as it was. The 2.8-inch
  screens have no room for the events' symbols and keep the pin, unless you choose **None**.
- **Next event large** (off to start with): today's next event stands large at the top, with the time left until it, its
  place and the weather, and a bar while it runs.
- The calendars' names and the weather have a column of their own at the right of a tile. Titles and places end before it,
  also on days the forecast does not have yet, so the list keeps one tidy edge.
- A place too long for its line loses only its last parts, from comma to comma ("Harbour Street 12, Hamburg" for
  "Harbour Street 12, Hamburg, Germany"), not everything after the first.

## 1.3.1 - 2026-12-30
- The plugin speaks Dutch, French, Spanish, Italian, Polish, Portuguese, Hungarian and Russian too, on the screen and in
  the Tessera editor, beside English and German. A screen takes its language with the update.
- The day headings are in capitals in every one of these languages.
- The page Read me is in German too.
- The description and the top of the page Read me say that no cloud is needed: only the optional map uses one.
- **Show map** is off on a screen that gets the plugin for the first time, so nothing leaves your home until you turn it on.
  A screen that has the plugin keeps the setting it has.
- A tile without events says how far it looked: "No events in the next 7 days", with the days set as **Days ahead**. Where
  that does not fit, it says "No events" as before.
- A single cell on a small screen (2.8 inches) shows the next event, with its day beside the time, where it was empty.

## 1.3.0 - 2026-12-30
- Three more settings of the screen, for all its tiles: **Show weather**, **Show calendar names** and **Show all-day
  events**. Like the three there were, they are switches on the screen itself (hold the top bar, Settings, Plugins), in
  the plugin's details in Tessera and in Home Assistant, and take effect at once. All start on, so nothing changes until
  you turn one off. The update builds the screen once.
- With **Show weather** off, the tiles ask Home Assistant for no forecast.
- The screen's settings call the plugin **Upcoming Events** instead of `upcoming_events`.
- A long title takes two lines where the tile has the height left, never at the cost of another event.
- A place too long for its line is shortened at its first comma ("Rathausmarkt" for "Rathausmarkt, Hamburg"), and the
  end date of an event of several days is no longer cut. The details still show the whole place.
- An event's details no longer lose the end of a line that is a little too long: it goes on on the next line.

## 1.2.0 - 2026-12-29
- The weather is the forecast beside each event alone: the weather now in the tile's top right corner is gone, as a
  weather tile of its own shows it better. **Show the weather** is **Beside the events** (the default) or **Off**; a
  tile set to one of the choices of 1.1.0 shows the weather beside its events.
- **Off** shows no weather, asks for none and keeps no room for it, with the weather entity still chosen.
- The map in an event's details can be read: two tiles side by side across the details, about as large as
  OpenStreetMap draws them (two rows where there is the height), with the place between a quarter and three quarters
  of the width, and no rounded corners between them.
- The picture on the Plugins page is made by Tessera's own tool, with the real firmware, from English examples with the
  weather in `preview.yaml`.

## 1.1.0 - 2026-12-29
- The weather beside each event: its day's sign and highest temperature, from the weather entity's daily forecast,
  as far ahead as the forecast goes. **Show the weather** in a tile's options keeps it beside the events, in the top
  right corner, or both (the default). The app asks once before the update, as the plugin now asks Home Assistant for
  the forecast.
- The picture on the Plugins page shows the weather, and a new one in the README a tapped event with its map. The
  README says that the label Cloud comes from the map alone.

## 1.0.0 - 2026-12-29
- Weather: choose a weather entity in a tile's options, and the tile shows the weather now (its sign and temperature)
  in its top right corner. Leave it empty to hide it; empty is the default, and the tile then looks as before.
- **Show location** and **Show end time** are settings of the screen again, for all its tiles, so the weather has a
  place among a tile's options; **Show map** joins them. All three start on: if you had turned one of the first two
  off on a tile, turn it off once more in the plugin's details on the screen's Plugins tab. The update builds the
  screen once, for the three settings.
- A map in an event's details: the streets around its place, with a pin on it, from OpenStreetMap. For it, the place
  of a tapped event goes to OpenStreetMap (README, "Privacy"); the setting **Show map** turns it off. The app asks once
  before the update, as the plugin now uses a service outside your home.
- A place written on several lines shows whole in an event's details, its lines joined with commas, instead of ending
  after its first line.

## 0.3.2 - 2026-12-29
- The plugin says it was made with AI: the Plugins page shows it, and the update asks once before it is built.

## 0.3.1 - 2026-12-24
- The README says which screens the plugin was tested on.

## 0.3.0 - 2026-12-23
- Tap an event for its details: a popup with its calendar, its whole title, when it is, its place and its
  description. A tap beside the events asks for the list again, as a tap anywhere did before.
- A picture on the Plugins page (`store.png`), and two more in the README.

## 0.2.3 - 2026-12-23
- A pin stands before an event's place, and the place comes first on its line (before "until ...").

## 0.2.2 - 2026-12-22
- A wide tile uses columns only when the events do not fit in one: a short list takes the whole width, so titles
  and places are no longer cut with room to spare.

## 0.2.1 - 2026-12-20
- The plugin and its tile are called **Upcoming Events** in every language, and its id is `upcoming_events` (was
  `termine`). Tessera takes it as another plugin: remove the old one from the screen, add this one and set its tile up
  again.

## 0.2.0 - 2026-12-20
- The tile takes any size the screen's grid offers, not only up to 2x4. A wide tile puts the list in up to three
  columns and shows up to twenty events.
- Each event says whose it is: the calendar's name in its colour at the right of the line, in place of the legend at
  the foot.
- An event's title is larger and bold; its place stays on the line under it.
- **Days ahead**, **Show location** and **Show end time** are options of each tile now, in the inspector beside the
  calendars, in place of settings for the whole screen. A tile has room for seven calendars (was eight). A tile set up
  before starts with 14 days and both shown.

## 0.1.0 - 2026-12-20
- First version: the coming events of up to eight calendars as one list by day, each calendar in a colour you choose.
- Settings for the screen: **Days ahead**, **Show location** and **Show end time**.
