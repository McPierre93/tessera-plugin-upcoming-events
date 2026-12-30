# Upcoming Events

**Keine Cloud nötig.** Termine, Kalender und Wetter kommen aus deinem eigenen Home Assistant und bleiben bei dir zu
Hause. Nichts davon geht ins Internet, außer du schaltest ein Extra ein: die kleine Karte in den Details eines Termins,
die von OpenStreetMap kommt. Sie ist anfangs ausgeschaltet, und nur ihretwegen trägt das Plugin den Hinweis auf einen
Cloud-Dienst.

Die nächsten Termine aus bis zu sieben Home-Assistant-Kalendern als eine Liste auf einer Kachel, nach Tagen geordnet
("Heute", "Morgen", "Di, 22.12."). Jeder Termin zeigt Uhrzeit, Titel und Ort (hinter einer Stecknadel) und einen
Streifen in der Farbe seines Kalenders.

- Eine einzelne Zelle zeigt den nächsten Termin, 2x1 zwei oder drei, 2x2 fünf bis sieben, eine hohe Kachel eine lange
  Liste. Eine breite Kachel (vier Zellen auf einem 10-Zoll-Display oder die ganze Seite) verteilt die Liste auf Spalten,
  von links nach rechts gelesen: bis zu zwanzig Termine.
- Ein laufender Termin zeigt "jetzt" auf einem zart gefärbten Grund, ein ganztägiger "ganztägig". Ein Termin über
  mehrere Tage zeigt "bis Mi, 23.12." und steht unter Heute, solange er läuft.
- Was nicht passt, wird weggelassen; gescrollt wird nicht.
- Gibt es keine Termine, steht dort, wie weit die Kachel geschaut hat: "Keine Termine in den nächsten 14 Tagen", mit
  deiner Einstellung bei **Tage voraus**.
- Ist Home Assistant nicht erreichbar, behält die Kachel ihre letzte Liste und zeigt oben in der Ecke "nicht aktuell".

![Vom nächsten Termin auf einer Zelle bis zur langen Liste auf einer ganzen Seite](images/every-size.png)

![Die Liste folgt dem Aussehen deines Displays, hell oder dunkel](images/light-and-dark.png)

![Tippe auf einen Termin für Uhrzeit, Ort, Beschreibung und eine kleine Karte der Umgebung](images/tap-for-details.png)

## Einrichten

1. Füge das Plugin in Tessera zu einem Display hinzu. Das Display baut einmal seine Firmware.
2. Platziere im Layout die Kachel **Upcoming Events** aus der Gruppe Plugins, in jeder Größe von einer einzelnen Zelle
   bis zur ganzen Seite.
3. Öffne in den Einstellungen der Kachel **Kalender 1** und wähle einen Kalender. Gib ihm eine Farbe und, falls sein
   eigener Name lang ist, einen kürzeren (ab zwei Kalendern steht der Name farbig neben jedem Termin). Genauso kannst
   du bis zu sechs weitere Kalender hinzufügen.
4. Optional: Stelle ganz oben **Tage voraus** ein (1 bis 60, voreingestellt 14) und wähle unter **Wetter** eine
   Wetter-Entität. Neben jedem Termin steht dann das Wetter seines Tages (Symbol und Höchsttemperatur) aus der
   Tagesvorhersage. Das gilt für jede Kachel einzeln und braucht keinen neuen Build. Stelle **Wetter zeigen** auf
   **Aus** oder lass **Wetter** leer, um es auszublenden: Dann wird es weder angezeigt noch abgefragt und braucht keinen
   Platz.
5. Optional: **Ort anzeigen**, **Endzeit anzeigen**, **Wetter anzeigen**, **Kalendernamen anzeigen**, **Ganztägige
   Termine anzeigen**, **Karte anzeigen** und **Nächster Termin groß** (anfangs alle an, außer der Karte und dem großen
   Termin) sowie **Symbole** gelten für alle Upcoming-Events-Kacheln eines Displays. Du findest sie direkt auf dem Display (obere Leiste gedrückt halten, Einstellungen, Plugins), in
   Tessera in den Details des Plugins unter Plugins beim Display oder in Home Assistant. Eine Änderung braucht keinen
   neuen Build.

## Symbole und der nächste Termin groß

- **Symbole** bestimmt, welche die Liste zeigt: **Nur Termin** (so ist es anfangs) eins vor dem Titel, **Nur Ort** eine
  Stecknadel vor dem Ort, **Beides** oder **Keine**.
- Das Symbol des Termins wird an den Wörtern im Titel erkannt, bisher auf Deutsch und Englisch: bei
  "Zahnarzt" oder "Arzt" ein Kreuz, bei "Geburtstag" eine Torte, bei "Kinderturnen" ein Läufer, bei "Restmüll" eine Tonne.
  Das genaue Symbol geht vor dem allgemeinen, sonst zählt das erste im Titel. Ohne bekanntes Wort gibt es kein Symbol, und
  der Titel bleibt auf einer Linie mit den anderen.
- Auch ein Emoji im Titel bestimmt das Symbol. Das Emoji selbst wird nicht angezeigt.
- Eigene Wörter trägst du in Home Assistant beim Gerät des Displays unter **Upcoming Events own symbol words** ein, jedes
  mit einem Wort, das ein Symbol hat, oder mit einem Emoji: `JHV = Verein, Rex = Hund, Skat = 🎮`. Höchstens 250
  Zeichen.
- Die Symbole sind die von Tessera. Eine Schere und einen Zahn gibt es dort nicht: Der Friseur bekommt keins, der Zahnarzt
  das Kreuz.
- **Nächster Termin groß** zeigt den nächsten Termin von heute mit Uhrzeit groß oben: "In 25 Min.", Titel, Uhrzeit, Ort und
  Wetter, und während er läuft, wie lange noch. Dafür müssen darunter noch zwei weitere Termine passen. Sonst, und an
  Tagen ohne weiteren Termin, zeigt die Kachel nur die Liste.
- Auf Displays mit 2,8 Zoll ist für den großen Termin und die Terminsymbole zu wenig Platz. Dort steht die Stecknadel vor
  dem Ort, außer du stellst **Symbole** auf **Keine**.

## Gut zu wissen

- Die Kachel fragt Home Assistant nach den Terminen (`calendar.get_events`, eine Abfrage für alle ihre Kalender), wenn
  sie erscheint, alle 15 Minuten, kurz nach Mitternacht und wenn du neben die Termine tippst. Schlägt eine Abfrage
  fehl, folgt der nächste Versuch nach 1, dann nach 2 und danach alle 5 Minuten.
- Tippe auf einen Termin für seine Details: ein Fenster mit Kalender, ganzem Titel, Zeit, Ort und Beschreibung. Die
  Beschreibung wird erst in diesem Moment abgefragt, nur für diesen Termin, und erscheint kurz danach (ihre ersten
  48 Bytes, denn so kommen die Antworten von Home Assistant auf dem Display an).
- Ein langer Titel bekommt zwei Zeilen, wenn auf der Kachel Platz ist. Ein Ort, der nicht in seine Zeile passt,
  verliert seine letzten Teile, von Komma zu Komma. Kalendernamen und Wetter haben rechts ihre eigene Spalte, Titel und
  Orte enden davor.
- Ist **Karte anzeigen** an, zeigen die Details eines Termins mit Ort auch eine kleine Karte der Umgebung mit einer
  Stecknadel. Die Suche von OpenStreetMap findet den Ort, ihre Kartenbilder zeichnen ihn. Kennt sie den Ort nicht (etwa
  einen Namen statt einer Adresse), erscheint keine Karte, ebenso auf Displays ohne Platz oder Speicher für Bilder (dem
  CYD).
- Das Wetter neben einem Termin stammt aus der Tagesvorhersage der Wetter-Entität (`weather.get_forecasts`) und wird mit
  den Terminen abgefragt: so viele Tage voraus, wie der Wetterdienst liefert (oft 5 bis 10), für die ersten 16 Termine
  einer Kachel. Eine Wetter-Entität ohne Tagesvorhersage zeigt keines. Das aktuelle Wetter zeigt das Plugin nicht; dafür
  gibt es eigene Wetterkacheln.
- Ein Ort über mehrere Zeilen (so schreibt der Kalender eines Handys eine Adresse) steht in einer Zeile, mit Kommas
  verbunden.
- Uhrzeiten erscheinen in der Zeitzone und im Uhrzeitformat des Displays (24 Stunden oder AM/PM).
- Die Antwort von Home Assistant erreicht das Display auf etwa 3 KB begrenzt: Titel und Orte enden nach 48 Bytes, und
  bei vielen Terminen fallen die spätesten jedes Kalenders weg. Die Kachel zeigt dann nichts nach dem letzten Termin,
  bei dem sie sicher ist, damit dazwischen keiner fehlt. Verringere **Tage voraus**, wenn ein voller Kalender die
  anderen verdrängt.
- Die Farben sind die Farben des Displays, die dem jeweiligen Namen am nächsten kommen, im hellen Aussehen etwas
  dunkler.
- Außer für die Karte, die anfangs aus ist, verlässt nichts dein Zuhause: Das Plugin spricht nur mit Home Assistant,
  über die Tessera-App.

## Datenschutz

Der Hinweis auf einen Cloud-Dienst in der Tessera-App kommt allein von der Karte. Das Plugin funktioniert ohne sie
vollständig, und solange du **Karte anzeigen** nicht einschaltest, verlässt nichts dein Zuhause.

Termine, Kalender, Wetter und Vorhersage bleiben bei dir: Das Plugin fragt Home Assistant über die Tessera-App danach.

Nur die Karte fragt einen Dienst außerhalb: Tippst du auf einen Termin mit Ort und **Karte anzeigen** ist an, schickt
die Tessera-App diesen Ort (seinen Text, ohne Titel, Zeit oder Kalender) an die Suche von OpenStreetMap
(`nominatim.openstreetmap.org`) und lädt die Kartenbilder rund um den gefundenen Ort (`tile.openstreetmap.org`). Die App
merkt sich die Antwort einen Monat lang, fragt also nach einem Ort in dieser Zeit nur einmal. OpenStreetMap sieht dabei
die Internetadresse deines Anschlusses, wie jede Website, die du öffnest: siehe die [Datenschutzerklärung der
OpenStreetMap Foundation](https://osmfoundation.org/wiki/Privacy_Policy) (auf Englisch). **Karte anzeigen** ist aus, bis
du es einschaltest; solange wird nichts gesendet.

## Getestet auf

- Guition JC8012P4A1C, 10,1 Zoll (1280 x 800)
- Guition ESP32-S3-4848S040, 4 Zoll (480 x 480)

Auf einem anderen Display ausprobiert? Schreib mir in einem Issue, wie es lief.

## Sprachen

Deutsch, Englisch, Niederländisch, Französisch, Spanisch, Italienisch, Polnisch, Portugiesisch, Ungarisch und Russisch.
Alle außer Deutsch und Englisch hat ein KI-Assistent übersetzt, noch ohne Prüfung durch Muttersprachler. Klingt etwas in
deiner Sprache falsch, schreib mir in einem Issue.

## Mit KI gemacht

Dieses Plugin wurde mit einem KI-Assistenten (Claude) geschrieben und auf den Displays oben getestet.
