# Playtests, Bug-Reports und automatische Tests

Wie bei Siedler 4 PPC drei Ebenen:

| Ebene | Wer | Wo | Wofür |
|---|---|---|---|
| **Playtest** | du, von Hand | QEMU-VM (Mac OS 9.2.2, G3) oder PowerBook | Spielt es sich wie das Original? |
| **Regression** | Claude, automatisch | Linux-Host-Build | Bleibt alles, was schon ging, gleich? |
| **Abnahme** | Claude, automatisch | PowerBook G3 (`mac-hw-test`) | Ein Feature gilt erst als fertig, wenn es dort wie das Original läuft |

Bugs aus Playtests: GitHub-Issue mit den Labels `playtest` + `bug`
in `bertibertig/RA2-PPC` (Vorlage `.github/ISSUE_TEMPLATE/playtest-bug.yml`). Jeder Bug wird zu einem automatischen Test.

Die Werkzeuge (`tools/playtest.sh`, `tools/regress.sh`) kommen aus Siedler 4
PPC, sobald es einen ersten Build gibt (Phase 1).

## Playtest-Prüfliste

Was beim nächsten Anspielen geprüft werden soll. Pro Änderung ein Punkt
(prüfbar, mit Commit oder „noch nicht committet“). Abhaken, wenn es in der
VM oder auf dem PowerBook wie erwartet war; sonst Issue.

Angelegt 2026-11-27. Noch nichts zum Anspielen: Phase 0 (Analyse und
Werkzeuge) hat keinen Build. Der erste Punkt kommt mit Phase 1
(Testbild auf dem PowerBook).

- [ ] Phase-1-Testbild (d69de0d; seit m2.1 durch den Titelbildschirm ersetzt):
      RA2PPC startet aus den Startobjekten, schaltet auf 800x600, zeigt
      Farbbalken, Rampen und darüber „RA2 PPC Phase 1“, die 11 Archive
      (LANGUAGE.MIX … MOVIES01.MIX) und „RULES.INI 1165  ART.INI 1278
      AI.INI 241 sections“; beendet sich nach etwa 5 s; Menüleiste und
      Mauszeiger danach wieder da; RA2PPC-Debug.log ohne Fehler bis
      „WinMain done“.
- [ ] Titelbildschirm m2.1 (940fb9c): nach dem Start
      erscheint statt des Testbilds der Ladebildschirm des Originals
      (Freiheitsstatue, Zeppeline, Westwood-Logo), oben links
      „Wird geladen...“, unten rechts zwei Copyright-Zeilen in Weiß;
      bleibt etwa 8 s stehen; Farben wie im Windows-Original (keine
      Falschfarben, kein Versatz); RA2PPC-Debug.log mit
      „Load_Title_Screen: shown“.
- [ ] Hauptmenü-Hintergrund m2.2 (940fb9c): etwa 5 s nach
      dem Titelbild wechselt das Bild auf den Menürahmen: rechts oben die
      Box mit dem Warn-Bildschirm, darunter die Buttonspalte (leere
      Schächte), unten die Statusleiste, links die rote Radarkarte ohne
      TV-Rahmen und Logo (die Bink-Schleife fehlt noch); noch keine
      Buttons oder Texte; bleibt etwa 8 s; Log „Main menu background
      shown“.
- [ ] Mauszeiger m2.3 (65c4841): im Titelbild kein Zeiger;
      auf dem Menühintergrund der weiße Pfeil mit schwarzem Rand (wie
      unter Windows), folgt der Maus/dem Trackpad ohne Ruckeln und ohne
      Spuren; die Spitze sitzt genau an der Klickposition.
- [ ] Bink-Filme m2.4 (270f8f4): nach dem Titelbild (etwa
      5 s) läuft das Westwood-Logo (Weltkugel mit „W“, zentriert auf
      Schwarz, etwa 8,5 s, flüssig, ohne Farbfehler oder Blockartefakte,
      noch ohne Ton); danach der Menühintergrund, links im Fernseher das
      „Command & Conquer Alarmstufe Rot 2“-Logo über der Radarkarte mit
      laufendem Radarstrahl und eingeblendeten Szenen, als Schleife; bei
      640x480 der kleinere Fernseher. Log „Playing startup movie.“,
      „bink: closed at frame 129 of 129“, „Looping movie“.
- [ ] Ränder ab 1024x768 m2.5 (7d5ab8e): mit
      ScreenWidth=1024/ScreenHeight=768 in ra2.ini liegt der Menürahmen
      (800x600) mittig auf schwarzem Grund, ohne Reste anderer Bilder in
      den Rändern; das Westwood-Logo davor mittig auf Schwarz.
- [ ] Hardware-Tests über macdbg (machw.py autotest auf MacDbgAgent)
      (6853238): zuerst RA2-Ordner auf dem PowerBook anlegen
      (`macdbg mkdir`, `project_edit --name ra2 --mac-dir …`,
      `tools/upload_bundle.py`), dann ein Smoke-Skript
      (`tests/autotest/phase2-title.txt`) auf dem PowerBook laufen lassen;
      `.hw-out/RA2AUTOTEST.log` mit `result=pass`.
- [ ] Hauptmenü m3.1 (7972ae9): nach dem Westwood-Logo
      erscheint das Hauptmenü wie unter Windows: rechts oben
      „Hauptmenü“ (Schreibmaschinen-Einblendung), darunter das
      Warnungs-Kästchen mit Animation, die Knöpfe „Einzelspieler“,
      „Internet“, „Netzwerk“, „Videos & Team“, „Optionen“ und unten
      „Spiel beenden“ mit gelber Schrift, darunter „Version 1.006“; links
      der Fernseher läuft weiter. Bei 640x480, 800x600 und 1024x768
      (dort mittig auf Schwarz). Noch ohne Übergangsanimation, Klicks und
      Töne; das Menü schließt sich ohne Autotest nach 12 s (Log „port:
      main menu held 12000 ms, closing“).
- [ ] Menü-Navigation m3.2 (f2c259f): das Hauptmenü fährt
      mit der Knopf-Animation auf; Mauszeiger auf „Einzelspieler“ zeigt
      unten in der Statuszeile „Kampagne oder Gefecht starten.“; Klick
      darauf: Knopf gedrückt, Menü fährt zu, das Einzelspieler-Menü
      („Neue Kampagne“, „Einsatz laden“ ausgegraut, „Gefecht“,
      „Hauptmenü“) fährt auf. Escape dort bewirkt nichts (wie Windows).
      „Hauptmenü“ führt zurück; „Spiel beenden“ beendet das Spiel sofort
      (Rückfrage noch ohne Fenster, Log „unported: WWMessageBox 0x005B46B0 …“).
      Kein 12-s-Abbruch mehr; Töne noch stumm (m3.3).
- [ ] Menü-Sound m3.3 (98368a0): beim Westwood-Logo ist
      der Film-Ton zu hören; sobald das Hauptmenü auffährt, setzt die
      Menümusik („Grinder“) ein, leise (ScoreVolume 0.3), ohne Knacken
      oder Aussetzer, und wiederholt sich am Ende. Beim Auffahren eines
      Menüs ein „Schieben“-Geräusch, beim Klick auf einen Knopf ein
      kurzer Klick, beim Zufahren ein zweites Schieben; am Ende der
      Auffahrt kein Ton (wie Windows). Musik und Effekte laufen weiter,
      während die Maus bewegt wird; „Spiel beenden“ beendet die Musik.
      Mit anderen Werten für SoundVolume/ScoreVolume in ra2.ini werden
      Effekte bzw. Musik lauter oder leiser.
- [ ] Optionen-Steuerelemente m3.4 (e3d8fe3): Hauptmenü →
      „Optionen“ öffnet den Optionen-Dialog (vorläufige Port-Prozedur,
      Beschriftungen fehlen noch). Kontrollkästchen schalten per Klick um;
      Schieberegler springen per Klick und lassen sich ziehen; die
      Auflösungs-Liste klappt auf, hebt den Eintrag unter dem Zeiger hervor,
      übernimmt die Auswahl und schließt bei Klick daneben. Der Knopf für
      die Netzwerk-Optionen öffnet 0xD7: Gruppenrahmen, Eingabefeld nimmt
      Ziffern an, Backspace löscht; „OK“ führt zurück zu den Optionen,
      „Zurück“ ins Hauptmenü.
- [ ] Optionen-Dialog m3.4 (408665c): Hauptmenü →
      „Optionen“ zeigt die Beschriftungen wie unter Windows
      (Grafikdetails „Hoch/Niedrig“, Schwierigkeit „Leicht/Normal/
      Schwer“, Scrollgeschwindigkeit „Sehr langsam“ … „Sehr schnell“
      ändern sich beim Ziehen); die Lautstärke-Regler zeigen 0–10 und
      ändern Musik, Effekte (Piepton) und Sprache sofort. Eine andere
      Auflösung wählen: im Log „Testing display mode“, die Liste springt
      auf 640 x 480 zurück (Moduswechsel noch nicht portiert), das Bild
      bleibt sichtbar. „Hauptmenü“, Spiel beenden, neu starten: die
      geänderten Werte stehen in RA2.INI und wieder im Dialog.
      „Netzwerk“: Socket und Port eintippen, Tab springt ins nächste
      Feld, „OK“ zurück; ungültiger Socket gibt eine Warnung.
- [ ] Hauptmenü bei 800x600 länger stehen lassen (abde063):
      der TV-Film links beginnt etwa alle 29 s von vorn, ohne dass das
      Spiel hängen bleibt (früher fror der PowerBook dabei gelegentlich
      ein); Musik und Mauszeiger laufen über mehrere Durchläufe weiter.
- [ ] Kampagnenwahl m3.5 (0934d63): Einzelspieler, „Neue
      Kampagne“ zeigt den Fraktionsbildschirm (Adler, Ausbildungslager,
      Hammer und Sichel auf rotem Hintergrund, „Schwierigkeit“ mit
      Regler, „Zurück“); die Maus über einem Wappen lässt es animieren
      (blaue Pfeile beim Adler), die Statuszeile nennt die Kampagne und
      nach einer halben Sekunde spricht die Stimme („Alliierte“ usw.);
      der Regler zeigt Leicht/Normal/Schwer; „Zurück“ führt ins
      Einzelspieler-Menü. Ein Klick auf ein Wappen spielt die Stimme,
      im Log „unported: start the campaign ALL1“ (bzw. SOV1/TUT1), dann
      wieder das Einzelspieler-Menü. Auch bei 800x600: Wappen und Regler
      an ihren festen Plätzen in der Mitte.
- [ ] Einsatz laden m3.5 (0934d63): mit ALL01T.sav im
      Spielordner ist „Einsatz laden“ im Einzelspieler-Menü aktiv; der
      Dialog listet „[Operation: Einsamer Wächter]“ mit Datum und
      Uhrzeit der Datei (rot hinterlegt); „Laden“ schreibt „unported:
      load the saved game ALL01T.sav“ ins Log und der Dialog bleibt
      offen; „Zurück“ führt ins Einzelspieler-Menü. Ohne .sav-Datei ist
      der Knopf grau.
- [ ] Gefecht m3.5 (9f00d61, teilweise): Einzelspieler,
      „Gefecht“ zeigt den Gefechtsbildschirm mit dem Spielernamen
      („[Neuer Spieler]“ oder dem Namen aus RA2.INI), sieben Zeilen für
      Computergegner (Zeile 1 „Leichter Gegner“, die anderen „Leer“),
      den Reglern Spielgeschw./Startkapital/Anzahl Einheiten und den
      Kästchen Kurzes Spiel, MBF erneut bereit, Kisten, Superwaffen. Die
      Liste eines Gegners öffnet sich (Leer, Leichter, Mittlerer,
      Schwerer Gegner); die Statuszeile nennt die Wahl. „Zurück“ führt
      ins Einzelspieler-Menü und die Wahl bleibt beim nächsten Öffnen
      erhalten. „Spiel starten“ ohne Gegner meldet „mindestens zwei
      Spieler“; mit Gegner steht im Log „unported: start the skirmish“.
      Noch nicht da: Länder, Farben, Flaggen, Karte, Vorschau, „Karte
      wählen“.
- [ ] Beenden-Frage m3.6 (9d1d033): Hauptmenü → „Spiel beenden“
      zeigt die Frage „Soll Alarmstufe Rot 2 wirklich beendet werden?“
      im Bild mit dem Soldaten (wie unter Windows) mit „OK“ und
      „Abbrechen“; „Abbrechen“ führt zurück ins Hauptmenü, „OK“ beendet
      das Spiel. Optionen → „Netzwerk“ → ungültigen Socket eintippen:
      die Warnung erscheint im selben Bild, der Netzwerk-Dialog bleibt
      dahinter sichtbar.
- [ ] Videos & Team m3.6 (4fd3059): Hauptmenü → „Videos &
      Team“ zeigt Kurzvorschau, Videos abspielen, Team ansehen,
      Hauptmenü. „Kurzvorschau“ spielt den Vorschau-Film bildschirmfüllend,
      Escape bricht ihn ab und es geht zurück in das Menü.
      „Videos abspielen“ zeigt die Liste „Video auswählen“ (Intro-Video
      und die Einsatz-Filme der schon gespielten Einsätze); „Video
      abspielen“ spielt den markierten Film, danach kommt die Liste
      wieder; „Zurück“ führt ins Menü.
- [ ] Team ansehen m3.6 (4fd3059): Videos & Team → „Team
      ansehen“: schwarzer Bildschirm, die Namen laufen gelb von unten
      nach oben (oben und unten weich ausgeblendet), die Credits-Musik
      läuft; Escape bricht ab, danach wieder das Menü mit der
      Menümusik. Ohne Escape läuft der Abspann bis zum Ende durch.
- [ ] Escape bei Filmen m3.6 (4fd3059): beim Start
      überspringt Escape den Westwood-Film und das Intro; auch die Filme
      aus „Videos & Team“ lassen sich mit Escape abbrechen.
- [ ] Ausgegraute Knöpfe m3.6 (4fd3059): ohne Spielstand
      steht im Einzelspieler-Menü „Einsatz laden“ in dunklem Rot und
      reagiert nicht; „Netzwerk“ im Hauptmenü bleibt ohne Netzwerk wie
      unter Windows im Hauptmenü.
- [ ] Gefecht vollständig m3.5 (428f348): der Gefechtsbildschirm zeigt
      Land (Amerika mit Flagge, Gegner „Zufällig (???)“ mit ???-Flagge),
      Farbe (blaues Farbfeld ohne Text, Gegner „???“), Spielmodus
      „Schlacht“, Karte „Insel des Krieges (2)“ und ihre Vorschau oben
      rechts; bei einer Karte für zwei Spieler nur eine Gegnerzeile.
      Land- und Farblisten öffnen sich (Farben als Farbfelder, belegte
      Farben fehlen bei den anderen Spielern); eine andere Wahl ändert
      Flagge bzw. Farbe und bleibt nach „Zurück“ erhalten (RA2.INI
      [MultiPlayer] Side/Color).
- [ ] Karte wählen m3.5 (428f348): „Karte wählen“ öffnet den Dialog
      mit Spielmodus (Schlacht, Jeder gegen jeden) und Kartenliste
      (177 Karten inkl. der *.mmx-Pakete, z. B. „Sturm in der
      Vorstadt (2)“), die Vorschau wechselt mit der Auswahl;
      „Karte verwenden“ übernimmt Karte und Vorschau in den
      Gefechtsbildschirm, „Abbrechen“ lässt die alte Karte. Eine
      größere Karte (z. B. 2-4 Spieler) zeigt mehr Gegnerzeilen; zu
      viele Gegner für eine kleine Karte → Rückfrage „KI-Spieler
      entfernen“; zu wenige Plätze beim Start → Meldung „Szenario zu
      klein“. „Karte erstellen“ schreibt nur „unported“ ins Log.
      Ladezeit beim Programmstart (Kartenliste) auf dem PowerBook
      messen.
- [ ] Combo-Felder m3.5 (428f348): Auswahlfelder (Gefecht, Optionen:
      Auflösung) sind 1 px niedriger als vorher, gleich hoch wie unter
      Windows; aufgeklappte Listen sitzen weiter direkt unter dem Feld.
- [ ] Kein Hängen bei Übergängen (14a10b4): mit
      eingeschalteten Tooltips Gefecht → „Karte wählen“ mehrmals
      hintereinander, auch Videos & Team → „Team ansehen“; die Spalte
      schließt sich jedes Mal und der nächste Bildschirm erscheint
      (früher blieb das Bild auf dem PowerBook manchmal im Übergang
      stehen, Klicks gingen verloren).
- [ ] Gefecht starten m4.1 (945202b): Einzelspieler → Gefecht →
      „Spiel starten“ mit „Insel des Krieges (2)“: der Ladebildschirm
      erscheint (Fallschirmspringer-Bild bei Amerika, oben der
      Einheitenname in Schwarz auf blauem Balken, Beschreibung, „Wird
      geladen...“, Fortschrittsbalken mit Flagge und Spielername, rechts
      Karte und Flagge mit Ländername); der Balken läuft bis zum Ende
      (Farben des Balkens noch nicht in der Spielerfarbe); die Musik
      läuft während des Ladens weiter; danach zurück im
      Einzelspieler-Menü. RA2PPC-Debug.log mit „Map summary:“ (100×100,
      TEMPERATE, 19900 Zellen, 407 Overlays, 2 Startpunkte). Ladezeit
      auf dem PowerBook messen; anderes Land (z. B. Russland) zeigt den
      sowjetischen Bildschirm.
- [ ] Zweimal hintereinander laden m4.1 (dd9692d): nach dem ersten
      Laden erneut Gefecht, eine kleinere Karte wählen (z. B. „Sturm in
      der Vorstadt“), „Spiel starten“: lädt ohne Absturz, „Map
      summary:“ nennt die Zellen der neuen Karte ((2·Breite−1)·Höhe).
- [ ] Seitenleiste beim Spielstart m4.3 (8478f4d): Gefecht als Alliierter
      starten: oben „10000“ (zählt von 0 hoch), darunter Rahmen mit
      Alliierten-Logo (kein Radar), Diplomatie- und Optionsknopf,
      Reparieren/Verkaufen, vier Bau-Reiter, leere Bauleiste,
      Energieleiste links (leer), unten die Befehlsleiste mit ihren
      Knöpfen; bei 640x480 und 800x600 wie im Original.
- [ ] Spielfeld und Scrollen m4.2/m4.6 (90e58bf): Gefecht mit „Insel
      des Krieges (2)“ starten: nach dem Laden erscheint das Gelände um
      den Startpunkt (Gras, Sand, Klippen mit Höhen, Beleuchtung wie
      unter Windows; noch ohne Einheiten, Bäume, Overlays, Nebel und
      Seitenleiste). Pfeiltasten scrollen gleichmäßig, am Kartenrand
      bleibt die Ansicht stehen; Zeiger an den Bildschirmrand scrollt in
      diese Richtung. Escape führt zurück ins Hauptmenü (nur im Port).
      Bildrate beim Scrollen auf dem PowerBook messen.
- [ ] Häuser und Starteinheiten m4.4 (5ec56ae): Gefecht mit
      der Standardkarte starten; RA2PPC-Debug.log zeigt
      „Create_Multiplayer_Houses: 4 houses“, „[Units]: 5 of 5“,
      „[Structures]: 25 of 25“, „Start units: … budget …“ und „Finished
      unit generation“; kein Absturz, danach zurück im Menü (noch nichts
      gezeichnet). Ladezeit gegenüber m4.1 vergleichen.
- [ ] Ladezeit auf dem G3 (ca0676e): auf dem PowerBook
      Gefecht mit „Insel des Krieges (2)“ starten: der Ladebildschirm
      läuft in etwa 7 s durch (vorher fast 2 Minuten), das Spielfeld
      sieht aus wie vorher. Während des Ladens bleibt der Mac
      bedienbar genug, dass andere Programme (MacDbgAgent, Finder)
      weiterlaufen; Mausklicks während des Ladens lösen danach nichts
      Unerwartetes aus. Ein zweites Gefecht nach Escape lädt ebenso
      schnell; Speichern/Laden der Einstellungen (RA2.INI) geht weiter.
- [ ] Objekte zeichnen m4.4/m4.5 (003e006): Gefecht mit der
      Standardkarte starten (Autotest phase4-objects). MCV, fünf Panzer
      und die Infanterie stehen in der Hausfarbe auf dem Gelände, Panzer
      mit Turm und waagerechtem Rohr, alle mit Schatten (der Schatten liegt
      nicht auf der Einheit selbst); keine Lebensbalken. Beim Scrollen
      wandern die Einheiten mit dem Gelände, Klippen verdecken Einheiten
      dahinter. Neutrale Gebäude (Zivilgebäude) und die Einheiten der
      Computergegner erscheinen beim Scrollen in ihren Farben. Bildrate
      mit Einheiten im Bild auf dem PowerBook messen (Voxel-Cache: nur das
      erste Bild jeder Ausrichtung kostet).
- [ ] Zivilgebäude (10ea639): im Gefecht auf der Standardkarte zur Stadt
      südwestlich des Startpunkts scrollen; die Hochhäuser und Häuser
      (CAMIAM*, CATEXS*, CANEWY* …) erscheinen, teils mit Schadensbild,
      nicht unsichtbar. Erstes Erscheinen lädt die Grafik nach (kurzes
      Stocken möglich, auf dem PowerBook messen).
- [ ] Kartenbild m4.2 Teil 2 (88aeaf8, b1a3e8e, ba485a5): Gefecht mit
      der Standardkarte starten. Die Ansicht steht mittig über den
      eigenen Starteinheiten. Erz- und Edelsteinfelder sind beleuchtet
      und mit Schatten zu sehen, ebenso Mauern, Brücken und
      Schmauchspuren (Smudges). Noch fehlen Bäume und andere
      Geländeobjekte. Schwarzer Nebel mit weichen Kanten verdeckt alles
      außerhalb der Sicht. Bei 640x480 und 800x600 wie unter Windows.
      Beim Scrollen über Erzfelder auf dem PowerBook die Bildrate
      messen.
- [ ] Bäume und Geländeobjekte (85a0f71): Gefecht, „Karte
      wählen“, die zweite Karte der Liste (MP06T2) nehmen und starten.
      Bäume, Laternen und andere Geländeobjekte stehen mit Schatten auf
      der Karte, auch nach dem Scrollen (Pfeiltasten, Bildschirmrand)
      ohne Lücken oder doppelte Bilder; Einheiten können nicht in
      Baumzellen stehen. Bei 640x480 und 800x600 wie unter Windows (bis
      auf die Blickrichtung der Infanterie und den Mauszeiger).
- [ ] Kein Zufallsabsturz beim Zeichnen (a4c3a2f): auf dem PowerBook
      dreimal hintereinander ein Gefecht auf der Standardkarte starten
      und jeweils eine Minute in alle Richtungen scrollen (Pfeiltasten
      und Bildschirmrand). Kein Absturz und kein „unerwartet beendet“;
      Gebäude ohne Fundament (Bib) zeigen keine Grafikreste darunter.
- [ ] Flüssigere Taktikansicht (539910c): Gefecht auf
      MP06T2 starten. Bei stehender Ansicht und beim Scrollen mit
      Pfeiltasten und Bildschirmrand läuft das Bild auf dem PowerBook
      flüssig (etwa 30 Bilder/s beim Scrollen), ohne Streifen, Reste
      alter Einheiten oder Lücken am Rand. Während das Guthaben
      hochzählt, ruckelt die Ansicht nicht mehr. Seitenleiste und
      Mauszeiger werden sauber aktualisiert.
- [ ] Kampf (Testmodus, a4071f5): Autotest
      `phase5-combat.txt` (RA2_COMBAT_TEST=fight) auf dem PowerBook.
      Die Einheiten des Computers stehen neben den eigenen; Panzer
      schießen mit Mündungsfeuer, die Granaten fliegen im Bogen und
      explodieren am Ziel, GIs feuern (MG-Blitze, Einschläge).
      Getroffene Einheiten verlieren Stärke, zerstörte verschwinden mit
      Explosion. Kein Absturz, keine stehenbleibenden Explosionsreste;
      das Bild ruckelt während des Gefechts nicht merklich.
- [ ] Kampagnenstart Alliierte (466b127): Einzelspieler,
      Neue Kampagne, das Alliierten-Emblem anklicken. Die erste Mission
      (Freiheitsstatue, New York) startet ohne Ladebild und ohne Video
      direkt im Spiel: Seitenleiste der Alliierten, 5500 Credits, Blick
      auf die Statue mit den GIs, Umgebung aufgedeckt. Nach etwa 15
      Sekunden springt die Ansicht zu den vier sowjetischen
      Dreadnoughts im Wasser. Escape führt zurück ins Hauptmenü. Kein
      Absturz (Autotest `phase5-all01.txt`).
- [ ] Kampagnenstart Sowjets (466b127): dasselbe mit dem
      Sowjet-Emblem. Die erste Mission (Washington) startet mit der
      sowjetischen Seitenleiste, 7000 Credits, Blick auf den Brunnen
      mit dem Denkmal. Danach nochmals die alliierte Kampagne starten:
      die zweite Mission nach der ersten läuft ohne Absturz (Autotest
      `phase5-sov01.txt`).
- [ ] Eine Spiellogik für Kampf und Auslöser (Merge m5.1 mit m5.3/m5.6,
      837d056): Kampf, Auslöser und Teams laufen jetzt in
      LogicClass::AI mit einem gemeinsamen Bildzähler. Die drei
      Autotests oben (`phase5-combat.txt`, `phase5-all01.txt`,
      `phase5-sov01.txt`) noch einmal auf dem PowerBook: dasselbe Bild
      wie vorher, und in ALL01 springt die Ansicht wieder nach etwa 15
      Sekunden. Gebäude werden jetzt wie im Original vor Bäumen mit
      gleicher Tiefe gezeichnet (BuildingClass::Sort_Y, c992e51):
      in MP06T2 auf Gebäude neben Bäumen achten, nichts flackert.
- [ ] Einheiten auswählen und Befehle geben (m5.1, fabb30f):
      Gefecht auf MP06T2 starten. Linksklick auf einen eigenen Panzer
      wählt ihn aus (Logzeile „Select: action 7 … 1 selected“), ein
      Linksklick auf freien Boden gibt einen Fahrbefehl („Adding event
      MEGAMISSION … mission Move“, gleich danach „Executing event
      MEGAMISSION“). Die Einheit fährt noch nicht los (Bewegung kommt mit
      m5.2). Shift+Klick schaltet die Auswahl einer Einheit um, ein
      Rahmen mit gedrückter linker Taste wählt alle eigenen Einheiten
      darin aus („Band box … N selected“), Rechtsklick hebt die Auswahl
      auf. S (Stopp), X (Zerstreuen), D (Aufbauen) erzeugen die
      Ereignisse IDLE, SCATTER und DEPLOY für die Auswahl. Klicks auf
      Gegner oder Bäume wählen sie nicht aus. Auswahlrahmen und
      Mauszeiger-Symbole fehlen noch.
- [ ] Spiellogik läuft im Hintergrund (m5.1, fabb30f): im
      Gefecht eine Minute nichts tun. Kein Absturz, kein Hänger; das
      Bild bleibt wie vorher (Erzminen animieren sich ab und zu), das
      Scrollen ist nicht langsamer als vor m5.1. Beim Verlassen mit
      Escape steht im Log „Logic: N frames, … us per frame“; auf dem
      PowerBook den Wert notieren.
- [ ] Einheiten fahren und laufen (m5.2, d900b30): im
      Gefecht einen Panzer anklicken, dann eine freie Stelle; er dreht
      sich auf der Stelle und fährt hin (Turm zeigt in Fahrtrichtung,
      danach wieder nach vorn). Dasselbe mit einem GI (Laufanimation,
      Blickrichtung) und mit einem Ziel hinter einem Baum oder Gebäude:
      er geht außen herum. Im Log „Move: … arrived at …“ mit der
      Größe des Voxel-Bildspeichers; auf dem PowerBook die Logikzeit
      pro Frame („Logic: …“) notieren und auf Ruckeln beim Befehl achten.
- [ ] Bauhof aufbauen (m5.4, 9ca7d6b): im Gefecht das MCV anklicken und
      noch einmal darauf klicken. Es dreht sich, verschwindet, und der
      Bauhof baut sich Stück für Stück auf (gut eine Sekunde). Danach
      erscheinen in der Seitenleiste Kraftwerk, Raffinerie und Kaserne.
- [ ] Kraftwerk bauen und setzen (m5.4, 9ca7d6b): auf „Kraftwerk“
      klicken. Die Uhr läuft halbdurchsichtig über das Bild, das Geld
      zählt in 15er-Schritten herunter (800 insgesamt; Bauzeit mit der
      Stoppuhr notieren und mit dem Original vergleichen), dann steht
      „Bereit“. Auf das Bild
      klicken, dann auf eine freie Stelle neben dem Bauhof: das Kraftwerk
      baut sich dort auf. Rechtsklick auf das Bild während des Baus hält
      an („Halt“), noch ein Rechtsklick bricht ab und gibt das Geld
      zurück.
- [ ] Kaserne und GI (m5.4, 9ca7d6b): Kaserne bauen und setzen, dann
      einen GI. Er kommt aus der Kaserne heraus. Im Log nach Escape
      „Logic: …“; auf dem PowerBook die Logikzeit notieren und darauf
      achten, ob die Uhr ruckelt.
- [ ] Energieleiste (m5.4, d648f80): nach dem Kraftwerk füllt sich die
      Leiste links neben den Bildern von unten grün und gelb, nur ein
      kleines Stück ganz unten ist rot (wie im Original). Vorher war sie
      ganz rot.
- [ ] Erz wächst (m5.4, c1adafc): im Gefecht einige Minuten warten. Das
      Erz an den Minen wird dichter und breitet sich langsam aus; kein
      Absturz.
- [ ] Computergegner baut eine Basis (m5.5, 5096a43): Gefecht auf
      MP06T2 gegen einen Computergegner (leicht) starten und nichts tun.
      Sein MCV fährt nach etwa einer Sekunde los und baut sich zum
      Bauhof auf; danach entstehen in seiner Basis nacheinander
      Kraftwerk, Kaserne, Raffinerie, Waffenfabrik, ein zweites
      Kraftwerk, Tesla-Spule und Radar (Reihenfolge notieren). Gebäude
      stehen nicht übereinander und nicht im Wasser.
- [ ] Computergegner greift an (m5.5, 4f8e128): dasselbe
      Gefecht einige Minuten weiterlaufen lassen. Nach gut zwei Minuten
      sammelt sich eine Gruppe seiner Rekruten vor seiner Basis, zieht
      in Richtung der eigenen Basis und greift die eigenen GIs an
      (Schüsse, Treffer, Verluste). Ohne Erzsammler (kommt mit m5.8)
      geht ihm danach das Geld aus; er baut dann nichts mehr. Auf dem
      PowerBook die Logikzeit pro Frame („Logic: …“ nach Escape)
      notieren und auf Ruckeln achten.
- [ ] Sammler (m5.8, 2e06996): als Sowjets Raffinerie
      bauen und setzen. Ein Sammler fährt heraus, sammelt Erz (alle
      19 Frames ein Ballen), fährt voll zur Raffinerie, dockt an, und
      das Geld steigt um 1000. Danach fährt er wieder zum Erz.
- [ ] Platzierungsgitter (m5.8, 24a8942): beim Setzen
      eines Gebäudes liegen unter dem Mauszeiger grüne Felder; Felder
      auf Gebäuden, Wasser oder Erz sind rot, außerhalb der Bauweite
      alle rot.
- [ ] Ausgang der Fabriken (m5.8, 2e06996): Infanterie
      läuft aus der Kaserne heraus, ein Panzer fährt aus der
      Waffenfabrik heraus und bleibt nicht im Tor stehen.
- [ ] Verkaufen (m5.8, 2e06996): ein verkauftes Gebäude
      lässt ein bis fünf Überlebende (Rekruten, Techniker, manchmal ein
      Ingenieur) zurück.
- [ ] Reparatur (m5.8, 2e06996): Reparieren kostet
      schrittweise Geld und hört auf, wenn das Geld fehlt.
- [ ] Superwaffen-Symbol (m5.9, dba9334): ein Gefecht mit
      Superwaffen; sobald Wettersteuerung, Raketensilo, Eiserner Vorhang
      oder Chronosphäre stehen, erscheint ihr Symbol in der zweiten
      Leiste. Es lädt (Uhr), zeigt dann „Bereit“, bei zu wenig Strom
      „Halt“; ein verkauftes Gebäude nimmt das Symbol mit.
- [ ] Gewittersturm (m5.9, dba9334): Symbol anklicken, Ziel
      anklicken (Rechtsklick bricht ab). Nach etwa 17 Sekunden ziehen
      Wolken auf, Blitze schlagen etwa 12 Sekunden lang um das Ziel ein
      und beschädigen Gebäude und Einheiten.
- [ ] Atomrakete (m5.9, dba9334): die Rakete steigt aus dem
      Silo, kommt über dem Ziel herunter und explodiert mit großem
      Schaden (Strahlung fehlt noch).
- [ ] Eiserner Vorhang und Chronosphäre (m5.9, dba9334):
      Fahrzeuge im 3x3-Feld nehmen 50 Sekunden keinen Schaden;
      die Chronosphäre versetzt Fahrzeuge vom ersten zum zweiten
      angeklickten Ort (sofort, ohne die Animation des Originals).
- [ ] Sieg und Niederlage (m5.9, dba9334): im kurzen Spiel
      den Bauhof verkaufen (keine Gebäude, kein MBF): alle eigenen
      Einheiten explodieren, kurz danach kommt die Ergebnistafel
      („Ergebnis Gefecht“, Spieler, Vernichtet, Verluste, Gebaut,
      Punkte, Zeit). „Weiter“ führt zurück ins Menü. Dasselbe als
      Sieger, wenn der Gegner keine Gebäude mehr hat.
- [ ] Fallschirmjäger in SOV01 (m5.7, 20b8d75): kurz nach dem Start
      fliegen vier Transportflugzeuge vom Kartenrand heran, werfen 22
      Rekruten an Fallschirmen ab, die Rekruten landen und die Flugzeuge
      fliegen wieder aus der Karte.
- [ ] Luftangriff (m5.7, 501b5a3): ein Harrier greift ein Ziel an, fliegt
      an, feuert seine Rakete und fliegt ohne Munition aus der Karte (nur
      mit dem Test-Schalter RA2_SPAWN_TEST, bis Flugfelder gebaut werden
      können).
- [ ] Raketentruppe (m5.7, bc77346): hebt ab, fliegt zum Ziel, bremst ab
      und schwebt dort (landet nicht); Schatten am Boden.
- [ ] Kirov (m5.7, bc77346): steigt langsam auf größere Höhe, dreht träge,
      fliegt langsam zum Ziel und schwebt dort.
- [ ] Nighthawk/Hind (m5.7, bc77346): fliegt zum Ziel und landet dort;
      zwei auf dieselbe Zelle → einer weicht in eine Nachbarzelle aus.
- [ ] Schiffe (m5.7, 5749bcc): Dreadnoughts fahren auf Befehl über Wasser,
      drehen langsam und bleiben vor Land stehen; Kielwasser hinter dem
      Schiff (in ALL01 nur mit RA2_SHIP_ORDER).
- [ ] Schwebefahrzeuge (m5.7, 7861dd0): Amphibien-Transporter fahren über
      Wasser, schweben mit leichtem Auf und Ab und fahren zurück ans Ufer.
- [ ] Chrono-Legionär (m5.7, dcf3cba): springt per Teleport zum Ziel, mit
      Effekt an Start und Ziel; danach je nach Sprungweite kurz
      eingefroren, Befehle in dieser Zeit werden ignoriert.
- [ ] V3-Werfer (m5.7, 155dddc): Rakete richtet sich auf, steigt mit
      Rauchspur, fliegt im Bogen und schlägt am Ziel ein; nach etwa 400
      Frames neue Rakete.
- [ ] Dreadnought-Raketen (m5.7, 1c2699a): zwei Raketen nacheinander,
      fliegen waagerecht und stürzen steil auf das Ziel.
- [ ] Transporter (m5.7, 575969f): Rekruten/GIs steigen in Flakpanzer
      bzw. IFV ein (laufen hin und verschwinden); Deploy-Taste entlädt sie
      nacheinander zum Heck hinaus.
- [ ] Scatter-Taste X (m5.7, 575969f): Infanterie und Fahrzeuge weichen
      auf eine freie Nachbarzelle aus.
- [ ] Logzeilen (m5.7, 9272e16): im RA2PPC-Debug.log stehen Abwurf-,
      Lande- und Flugzeilen nur einmal je Art, nicht pro Objekt und Frame;
      die Logikzeit auf dem PowerBook ist nicht höher als vor m5.7.
- [ ] Bildrate (perf, Phase 5, 4278a30): im Gefecht und beim Bauen
      bleibt das Spiel auf dem PowerBook (640x480) flüssig; beim Setzen
      eines Gebäudes und nach dem Start einer Produktion kein Ruckler mehr.
- [ ] Aufgedeckter Schatten (perf, Phase 5, 4278a30): wenn Einheiten
      Schatten aufdecken, wird der neue Rand sauber gezeichnet (keine
      Kanten oder Reste alter Bilder).
- [ ] Debug-Log (perf, Phase 5, 4278a30): RA2PPC-Debug.log ist nach dem
      Beenden vollständig; mit `log_flush=line` in options.cfg wird jede
      Zeile sofort geschrieben.
- [ ] KI-Einnahmen (skirmish-ai, 24a7d04): Gefecht MP06T2 gegen einen
      Computer-Gegner; die KI stellt ihre Raffinerie auf ebenen Boden, ihr
      Sammler fährt zum Erz, liefert ab (+1000) und ihr Geld steigt.
- [ ] KI-Verteidigung (skirmish-ai, 24a7d04): die KI baut Verteidigungs-
      anlagen (Flak, Tesla-Spule) auf die Seite ihrer Basis, die am
      wenigsten geschützt ist; Werften nur am Wasser.
- [ ] KI-Angriff und Ende (skirmish-ai, 24a7d04/43fdd1e/c87db9c/f2e46f3): die KI bildet
      Teams, greift die Basis des Spielers an, ihre Einheiten bekämpfen
      Gegner in der Nähe; ein untätiger Spieler verliert das Gefecht
      (bekannt: nicht bei jedem Spielverlauf, manche KI-Teams bleiben an
      ihrem Sammelpunkt stehen, docs/todo.md).
- [ ] Zweiter Sammler (skirmish-ai, b58ced3): ein in der
      Waffenfabrik gebauter Sammler (KI und Spieler) fährt voll zur
      Raffinerie, dockt an und liefert ab; vorher blieb er am Warteplatz
      neben der Raffinerie stehen.
- [ ] Wachreichweite (skirmish-ai, 3b450c6/e0d7cbd): im Gefecht greifen
      wachende Einheiten Gegner in Waffenreichweite an, im Bereich-Wachen
      bis zur doppelten Reichweite, und laufen danach zurück; Beschuss
      einer Bodenzelle stürzt nicht ab. In der Kampagne wachen Einheiten
      vorerst ohne eigene Zielsuche (wie bisher).
- [ ] KI-Starteinheiten (skirmish-ai, 43fdd1e): nach dem Aufbau des
      Bauhofs sammeln sich die KI-Einheiten bei der Basis und bewachen
      danach den Bereich (greifen Eindringlinge an).
- [ ] SOV01-Start (Kampagne, 31fc61a): nach etwa 5 s fallen Fallschirmjäger,
      laufen zum Treffpunkt und lösen „Eingabe frei“ aus; das MCV fährt
      selbst zum Bauplatz und baut den Bauhof auf.
- [ ] Produktionsschlange (Kampagne, 31fc61a): mehrere Rekruten in die
      Infanterieschlange legen; nach jedem fertigen kommt der nächste,
      keiner verschwindet aus der Schlange.
- [ ] Hochbrücke (Kampagne, 31fc61a): in SOV01 Infanterie über die Brücke
      nördlich der Basis zum Pentagon schicken; sie läuft über die Brücke,
      nicht um sie herum oder ins Wasser.
- [ ] Tanya (ALL01, eb36a5a): nach der ersten Bewegung geht sie, wohin man
      sie schickt, und läuft nicht zu ihrem Startpunkt zurück; sie
      schwimmt von Liberty Island weg.
- [ ] Sieg und Niederlage (Kampagne, 0654d64, 1c74de1): SOV01 nach dem
      Fall der vier Pentagon-Gebäude „Sieg“ und zurück ins Menü; ALL01
      nach Tanyas Tod „Mission gescheitert“ und zurück ins Menü
      (Punkte und nächste Mission fehlen noch).
- [ ] Missionsfehlschlag durch Tod (Kampagne, 1c74de1): in ALL01 Tanya
      sterben lassen; kurz darauf „Mission gescheitert“.
- [ ] Zerstörte Brücken (Kampagne 2, 980af74, eefee91): in SOV01 und
      ALL01 sind beim Start die Brücken eingestürzt wie im Original;
      Einheiten suchen sich einen anderen Weg oder bleiben davor stehen.
- [ ] Brückenreparatur (Kampagne 2, 980af74): in SOV01 einen Ingenieur
      bauen und in das Brückenhäuschen bei der zweiten Brücke schicken;
      „Brücke repariert“, das Brückendeck ist wieder da, der Ingenieur
      verschwindet, Infanterie läuft danach über die Brücke.
- [ ] Nächste Mission (Kampagne 2, 2113cf9): SOV01 gewinnen; danach
      startet direkt SOV02 (Kuba/Florida), nicht das Hauptmenü
      (Missionsauswahl-Bildschirm, Filme und Punkte fehlen noch).
- [ ] Mission wiederholen (Kampagne 2, 2113cf9): ALL01 verlieren; der
      Kasten „Diesen Einsatz wiederholen?“ erscheint; „Ja“ startet ALL01
      neu, „Nein“ führt ins Hauptmenü.
- [ ] Missionsereignisse (Kampagne 2, eefee91, 3193f70): in ALL01
      wechselt das Fort am Anfang den Besitzer, Kisten liegen bereit,
      die Seitenleiste springt bei den Hinweisen auf den richtigen Reiter
      und das genannte Gebäude blinkt; Zivilisten geraten in Panik und
      laufen davon; feindliche Teams greifen Wegpunkte und Gebäude an
      (Freiheitsstatue, Bauhof); bei „Jubel“ jubelt die Infanterie.
- [ ] Schadensereignisse (Kampagne 2, eefee91): Auslöser „angegriffen“
      und „halb / stark beschädigt“ feuern schon beim ersten Treffer,
      nicht erst bei der Zerstörung (z. B. Hinweise beim ersten Beschuss
      eines markierten Gebäudes).
- [ ] Zweite Mission ohne Absturz (Kampagne 2, 63c9b6e): SOV01 gewinnen
      und in SOV02 Luftkissenfahrzeuge übers Wasser fahren lassen (die
      Bugwelle erscheint), ebenso ALL01 verlieren, „Ja“ und weiterspielen;
      kein Absturz.
- [ ] Großer Marschbefehl (Kampagne 2, a5f2bd9): in SOV01 nach der
      Brückenreparatur alle ~50 Rekruten auf einmal zum Pentagon
      schicken; das Spiel stockt kurz (Wegsuche, auch im Original), die
      Dauer des Stockens auf dem PowerBook notieren.
- [ ] Transporter in ALL01 (Kampagne 3, 759cf5c): nach dem Start fahren
      die Landungsboote/Transporter mit den Einheiten an, laden aus und
      ziehen sich zurück („Transport Retreat“); die ausgeladenen Einheiten
      bleiben stehen und wachen.
- [ ] Missionsauswertung (Kampagne 3, 1d3f83d): ALL01 (und SOV01)
      gewinnen; vor der nächsten Mission erscheint die Auswertung mit
      Rang-Titel und Text, „Besiegte Gegner“, Ø-Zeit (Sollzeit) und
      benötigter Zeit, Bild der Seite (Adler bzw. Sowjet-Emblem) und
      kleiner Animation oben rechts; die Musik „Score“ läuft; „Weiter“
      startet die nächste Mission. (Der Ton der Animation folgt in Phase 6.)
- [ ] Auslöser am Missionsanfang (Kampagne 3, fd0ccbd): in SOV01 und
      ALL01 laufen die Startereignisse (Eingabesperre, Umgebungsgeräusche,
      Panik der Zivilisten) wie im Original ab; keine Auffälligkeit
      erwartet, nur auf Fehler achten.
- [ ] Zweite Mission auf dem PowerBook (Kampagne Speicher, bcf1807):
      ALL01 gewinnen, Auswertung mit „Weiter“ schließen; ALL02
      (Schneelandschaft) lädt ohne Absturz und lässt sich einige Minuten
      spielen; ebenso SOV01 → SOV02. Kein Absturz, keine fehlenden
      Grafiken im Schnee.
- [ ] Veteranen und Schwierigkeit (m5.3-Abschluss, 0839055): Einheiten
      mit Abschüssen werden befördert (Rangabzeichen, mehr Feuerkraft und
      Panzerung); der Computergegner auf „Schwer“ teilt mehr aus als auf
      „Leicht“.
- [ ] Rauch und Partikel (m5.3-Abschluss, f096133): beschädigte
      Fahrzeuge (gelb) qualmen grau durchscheinend, Gas-, Feuer- und
      Funkensysteme der Waffen erscheinen, zerstörte Fahrzeuge werfen
      Trümmer; Explosionen und Rauch sind durchscheinend gezeichnet.
- [ ] Tesla und Prisma (m5.3-Abschluss, 5ac0ad0): Teslaspulen feuern
      zackige Blitze, Prismatürme einen Laser in Hausfarbe; zerstörte
      Gebäude geben Überlebende frei und rauchen/brennen nach;
      Testskript phase5-fight läuft durch.
- [ ] Infanterie-Tod (m5.3-Abschluss, 297a226): von Kugeln getroffene
      Soldaten spielen ihre Sterbeanimation (Die1/Die2) zu Ende, statt
      sofort zu verschwinden, und werden dabei nicht mehr beschossen
      oder ausgewählt.
- [ ] Kisten (Phase 5 Abschluss, skirmish-start, b2d6b84):
      im Gefecht mit „Kisten“ an liegt zu Beginn eine Kiste auf der
      Karte; eine Einheit, die darüberfährt oder -läuft, sammelt sie ein
      (Geld, neue Einheit, Panzerung, Tempo, Feuerkraft, Veteran,
      Karte aufgedeckt, Basis geheilt); danach erscheint irgendwo eine
      neue Kiste.
- [ ] Computergegner Startgeld (Phase 5 Abschluss, skirmish-start,
      b2d6b84): ein schwerer (brutaler) Computergegner startet
      mit dem Fünffachen des Startgelds und greift nach der
      AIHateDelays-Zeit an; leicht/mittel ohne Bonus.
- [ ] Spielmenü (Phase-5-Abschluss ui, 3193881): Escape im Gefecht öffnet
      das Menü im Sidebar-Rahmen (Fortsetzen, Spielsteuerung, Laden,
      Speichern, Löschen, Mission abbrechen); „Fortsetzen“ spielt weiter,
      während das Menü offen ist, läuft das Spiel nicht weiter.
- [ ] Spielsteuerung im Spiel (3193881): Spielgeschwindigkeit und
      Scrollrate verstellen, „Zurück“ übernimmt sie (das Spiel läuft
      danach schneller/langsamer) und sie sind nach einem Neustart noch
      gesetzt.
- [ ] Mission abbrechen (3193881): die Frage „Verlassen“/„Zurück“;
      „Verlassen“ beendet das Gefecht ohne Auswertung und führt zurück in
      die Gefechts-Einstellungen (nicht ins Hauptmenü).
- [ ] Auswertung nach dem Gefecht (3193881): hinter der Tabelle das Bild
      der eigenen Seite (rot für Sowjets, blau für Alliierte); „Weiter“
      führt zurück in die Gefechts-Einstellungen.
- [x] Bauuhr (Phase-5-Abschluss ui; PowerBook-Lauf 20261201-202758 zeigt sie):
      beim Bauen und beim Laden einer Superwaffe liegt ein heller Schleier
      über dem Bild, der sich im Uhrzeigersinn öffnet, dann „Bereit“.
- [ ] Blockierte Einheiten greifen an (2d29669): steht ein feindliches
      Fahrzeug, ein Soldat oder eine Mauer im Weg, bleibt die Einheit
      nicht zitternd stehen, sondern greift das Hindernis an; große
      Gefechte (phase5-fight) laufen auf dem PowerBook flüssiger.
- [ ] Schnellere Wegsuche bei großen Befehlen (a71c5e3, 845793d): ~50
      Rekruten auf einmal losschicken (Sowjet-Mission 1) – kein spürbarer
      Ruckler beim Befehl, die Wege sind dieselben wie vorher.
- [ ] FPS-Zähler (36ffcb2): `show_fps=1` in options.cfg oder Befehl-F im
      Spiel – oben links steht „FPS nn nnMS“ (gelb auf schwarz), Befehl-F
      blendet ihn wieder aus, ohne Reste. Mit und ohne Zähler läuft das
      Spiel gleich schnell (PowerBook Gefecht: 37,6 / 37,8 fps).
- [ ] Bildschirmauflösung nach dem Spiel (c24b8f9): Spiel normal beenden, über
      das Menü verlassen und (Test) mit Befehl-Wahl-Esc abbrechen – danach
      steht das PowerBook wieder auf 1024x768. Nach einem Absturz oder
      Sofort-Beenden stellt der nächste Start (oder `tools/machw.py
      restore-display`) die Desktop-Auflösung wieder her.
- [ ] KI-Angriffe im Gefecht (92c670c, a733c00): Gefecht auf „Insel des
      Krieges“ (MP06T2) gegen einen Computergegner, selbst nichts tun.
      Sammler und Soldaten fahren über die Hochbrücke neben der KI-Basis,
      ohne neben der Fahrbahn hängen zu bleiben. Die KI-Trupps sammeln
      sich nordöstlich ihrer Basis und ziehen dann weiter zum Spieler, statt
      dort stehen zu bleiben. Panzer schießen eine Mauer im Weg kaputt
      und fahren danach weiter. Keine Marine-Trupps auf der Landkarte.
- [ ] KI-Angriffe, zweite Runde (d413a62, e3e48a2):
      Gefecht auf „Insel des Krieges“ gegen einen leichten
      sowjetischen Computergegner, selbst nichts tun. Die KI stellt nur
      einmal einen Infanterietrupp an ihre Raffinerie, der dort stehen
      bleibt. Nach dem Eisernen Vorhang (ab etwa 5 Minuten) zieht ein Trupp
      aus zwei Nashorn-Panzern los, der Vorhang leuchtet auf ihnen, und
      sie greifen den Spieler an. KI-Soldaten, die den KI-Sammlern im
      Weg stehen, gehen zur Seite. Nach dem Technologiezentrum baut die KI
      normale Kraftwerke, keine Atomreaktoren.
- [ ] KI-Basisaufbau und Treffer in vollen Zellen (77a8d48, 7152b43):
      Gefecht auf „Insel des Krieges“ gegen einen leichten sowjetischen
      Computergegner, selbst nichts tun. Die KI baut ihre Gebäude mit
      einer Zelle Abstand dicht um ihren Bauhof (erstes Kraftwerk westlich
      davon, Kaserne südlich). Ihre beiden Sammler kommen auch nach 10
      Minuten noch an den Gebäuden vorbei und liefern weiter ab, statt um
      ein Kraftwerk zu kreisen. Stehen mehrere Soldaten in einer Zelle und
      einer stirbt, treffen Schüsse die anderen dort weiterhin. Kein
      einzelner eingegrabener GI überlebt einen ganzen Angriff unverletzt.
      Die KI besiegt den passiven Spieler in unter 20 Minuten.
- [ ] SOV01 auf dem PowerBook (4422f1d): Mission spielen, bis die Fallschirm-
      jäger landen (~30 s) – kein spürbarer Ruckler mehr beim ersten
      Schuss (RA2Voxel.dat war auf dem Mac veraltet). Beim Befehl an ~50
      Rekruten auf einmal ist ein Ruckler von etwa einer halben Sekunde
      bekannt (offen).
- [ ] Phase-5-Abschluss (m5.10): ein ganzes Gefecht gegen die KI auf dem
      PowerBook spielen – die KI baut ihre Basis, sammelt Erz, greift nach
      4–6 Minuten mit Panzern und dem Eisernen Vorhang an; ALL01 und SOV01
      bis zum Sieg, Auswertung und Start der nächsten Mission.
- [ ] m6.4 Musik im Spiel (643aeba): Gefecht starten – nach
      dem Laden spielt sofort Musik (zufälliger Titel); Esc →
      Spieloptionen → Sound zeigt Lautstärken, die Titelliste der eigenen
      Seite („01 - Grinder [2:28]“ …), Zufällig/Wiederholen schließen sich
      aus; Titel wählen + Wiedergabe wechselt mit Ausblenden, Stop
      schaltet die Musik bis zur nächsten Wiedergabe ab.
- [ ] m6.5 Intro (b17b082): Videos & Team → Videos abspielen →
      Intro-Video: Lippen und Explosionen passen zum Ton bis zum Ende
      (4 Minuten), kein Stocken; danach zurück in der Filmliste.
- [ ] EVA-Sprache (m6.2, fbc909e): ALL01 beginnt mit EVA_EstablishBattlefield-
      Control in der alliierten Stimme, dann die Missionsansage zur Statue
      (Mis_A1_EvaProtectStatue); SOV01 dieselbe erste Ansage in der
      sowjetischen Stimme und EVA_ReinforcementsHaveArrived bei den
      Fallschirmjägern. Klar
      verständlich, ohne Knacksen oder Aussetzer, Lautstärke folgt dem
      Sprach-Regler der Optionen.
- [ ] EVA im Gefecht (m6.2, fbc909e): MCV aufbauen → NewConstructionOptions;
      Gebäude fertig → ConstructionComplete; Einheit fertig → UnitReady
      (spricht derzeit bei jeder Einheit, die Radar-Unterdrückung fehlt
      noch); Sidebar: Bauauftrag → Building / Training (Infanterie),
      Rechtsklick → OnHold, nochmal → Canceled; zweites Gebäude, während
      eines fertig wartet → UnableToComply; Gebäude verkaufen →
      StructureSold; Superwaffe mit Ziel → SelectTarget; MCV ohne Platz →
      CannotDeployHere.
      Mehrere Meldungen kurz nacheinander werden der Reihe nach (mit
      kurzer Pause) gesprochen, nicht übereinander.
- [ ] EVA bei Filmen und Spielende (m6.2, fbc909e): eine laufende Ansage
      pausiert während eines Films und geht danach weiter; YouAreVictorious /
      YouHaveLost wird noch ganz gesprochen, bevor die Auswertung
      erscheint; nach dem Verlassen eines Spiels spricht EVA nichts mehr
      aus der alten Partie.
- [ ] Gegnerische Superwaffe im Gefecht (m6.2, fbc909e): baut die KI einen
      Atomsilo / Eisernen Vorhang / Chronosphäre / Wetterkontrolle, meldet
      EVA ihn (…Detected; bei der Wetterkontrolle sagt das Original
      WeatherDeviceReady).

- [ ] Missionsfilme (m6.1, 2be92ce): Neue Kampagne →
      Alliierte: vor dem Ladebildschirm läuft der Einsatzfilm von ALL01
      (~1:44, Vollbild mit Ton), Escape
      überspringt ihn, danach Ladebildschirm und Karte normal; ebenso
      SOV01 (~1:42) bei den Sowjets. ALL01 gewinnen: nach Auswertung und
      Kartenwahl läuft der Briefing-Film von ALL02 (~1:22). Ton und Bild
      synchron, kein Ruckeln, Musik danach wieder an.
- [ ] Mission verloren → „Mission wiederholen?“ Ja (m6.1, 2be92ce):
      der Einsatz- bzw. Briefing-Film der Mission läuft vor
      dem Neustart noch einmal (laut game.exe; im Original gegenprüfen).
- [ ] Letzte Mission (ALL12/SOV12) gewinnen (m6.1, 2be92ce):
      die Zwischen- und Siegfilme laufen, danach der Abspann
      (Credits) statt direkt zurück ins Menü.
- [ ] Bekannt offen (m6.1): die kleinen Funkfilme im Radar („Eingehende
      Übertragung“, z. B. ALL01 kurz nach dem Start, ALL02 nach ~30 s)
      fehlen noch – das Radar spielt sie nicht ab.
- [ ] Gefechtsgeräusche (m6.3, bbbb849): Schüsse, Explosionen und Todesschreie
      kommen von der Stelle im Bild (links/rechts im Stereobild), werden
      leiser, je weiter das Geschehen vom Bildausschnitt weg ist, und
      verstummen außerhalb der Reichweite.
- [ ] Einheitenstimmen (m6.3, bbbb849): Auswahl, Bewegungs- und Angriffsbefehl
      werden beantwortet – bei Rahmenauswahl oder Befehl an eine Gruppe
      antwortet nur eine Einheit. Eigene Einheiten schreien beim Tod und
      melden sich manchmal bei halber Lebensenergie.
- [ ] Fahrgeräusche (m6.3, bbbb849): Panzer/Drohnen machen beim Anfahren
      bzw. Fahren ihr Geräusch, das beim Anhalten ausklingt.
- [ ] Gebäude (m6.3, bbbb849): Aufbaugeräusch beim Platzieren, Verkaufsgeräusch,
      Schadens- und Einsturzgeräusch.
- [ ] Kisten und Beförderung (m6.3, bbbb849): jede Kiste hat ihr Geräusch;
      eine Veteranen-Kiste macht Einheiten zu Veteranen (nicht mehr
      sofort Elite), mit Beförderungsgeräusch und EVA-Meldung.
- [ ] Sonstiges (m6.3, bbbb849): Klick beim Bauauftrag in der Seitenleiste,
      Fehlerton bei voller Bauschlange, Ein-/Aussteigen in Transporter,
      Chronosprung (Ab- und Ankunft), Fallschirmabwurf, V3-Start,
      Umgebungsgeräusche aus Triggern (Aktion 99/116). Bildrate auf dem
      PowerBook im großen Gefecht beobachten.
- [ ] Auswertung einer Kampagnenmission (m6.4, a7274e6): beim
      Einlaufen des Emblems klingt das Emblem-Geräusch (Schleife) zur
      SCORE-Musik; „Weiter“ beendet es, es hallt nicht in die Kartenwahl
      nach.
- [ ] Neustart einer Mission über Esc → Neustart (m6.4, a7274e6): danach bietet der Sound-Dialog nur die Titel der
      ersten Mission (Musik späterer Missionen wieder gesperrt), wie im
      Original.
- [ ] Großes Gefecht mit Ton auf dem PowerBook (m6.5, a7274e6): Skirmish mit Musik, EVA und vielen Schüssen läuft
      flüssig (~35 fps gemessen); kurze Hänger nur, wenn sehr viele
      Geräusche gleichzeitig beginnen. Kein Knacksen im Ton.
- [ ] Mauszeiger im Gefecht (playtest-fixes-1, 66be138): im
      Gefecht der animierte Spielzeiger statt des Windows-Pfeils; über
      eigenen Einheiten Auswahl, über freiem Gelände mit ausgewählter
      Einheit die grünen Bewegungspfeile, über Gegnern das Fadenkreuz,
      über dem ausgewählten MBF der Aufbauen-Zeiger (bzw. „geht nicht“,
      wenn der Platz nicht reicht), am Bildrand die Scrollpfeile, über
      der Seitenleiste der normale Pfeil; nach dem Spielmenü wieder der
      Spielzeiger.
- [ ] MBF aufbauen (playtest-fixes-1, 66be138): MBF anklicken,
      dann noch einmal auf das MBF klicken → es baut sich zum Bauhof auf.
- [ ] Auswahlanzeige (playtest-fixes-1, 66be138): ausgewählte
      Einheiten zeigen über sich den Lebensbalken (grün/gelb/rot),
      Gebäude die schrägen Pips am Fundament; nach Bewegen und Scrollen
      bleiben die Einheiten ausgewählt.
- [ ] Befehlslinien (playtest-fixes-1, 66be138): nach einem
      Bewegungsbefehl erscheint kurz (etwa 1–2 s) eine grüne Linie zum
      Ziel, nach einem Angriffsbefehl eine rote; abschaltbar in den
      Spieloptionen.
- [ ] Spiel speichern (m7.2 Speicherreihenfolge, ae7c344 und Folgecommit):
      im Gefecht Esc → „Speichern“ → „Speichern“ → „Einsatz
      gespeichert.“; danach zeigt die Liste im Speichern- und
      Laden-Dialog den neuen Spielstand mit Beschreibung („Gefecht“
      bzw. dem Missionsnamen).
- [ ] Spiel laden (Phase 7, 2642729): einen eben
      gespeicherten Stand über Esc → „Laden“ wählen; Einheiten,
      Gebäude, Geld und die Bauleiste (Symbole, laufende Produktion)
      sind wie beim Speichern, das Spiel läuft weiter.
- [ ] Windows-Spielstand laden (Phase 7, 2642729): eine
      unter Windows gespeicherte .SAV-Datei (Gefecht und Kampagne,
      etwa ALL01T.sav) in den Spielordner legen, über „Laden“ öffnen;
      Lage wie unter Windows, das Spiel läuft weiter.
- [ ] Spielstand löschen (Phase 7, cb5e1e6): Esc → „Einsatz
      löschen“, einen Stand wählen, „Löschen“: die Rückfrage zeigt
      „Diesen Einsatz löschen?“ mit der Beschreibung, „Ja“ entfernt ihn
      aus der Liste.
- [ ] Nach dem Laden (Phase 7, 8a907bb, 8baec40): Kraftwerk und
      Bauhof zeigen ihre Animationen in normalen Farben (nicht bunt
      verrauscht); die Befehlsleiste unten (Buttons) und die Radar-Knöpfe
      sind vollständig und lassen sich anklicken — besonders auf dem Mac.
- [ ] Gefechtsmodi (m7.4, be3aa32): im Gefecht-Setup unter „Karte
      wählen“ stehen genau „Schlacht“ und „Jeder gegen jeden“; mit
      „Jeder gegen jeden“ startet das Gefecht, und alle Computergegner
      greifen auch einander an.
- [ ] Gefechtseinstellungen (m7.4, be3aa32): Startgeld, Einheiten,
      Kisten, Superwaffen und kurzes Spiel aus dem Setup gelten im Spiel;
      der Spielgeschwindigkeits-Regler ändert das Tempo merklich.
- [ ] Alle Gefechtskarten (m7.4, be3aa32): einige Karten aus jeder
      Landschaft (gemäßigt, Schnee, Stadt) und einige der
      Zusatzkarten (*.mmx, etwa „Tower“, „PowdrKeg“) mit voller
      Spielerzahl starten; jeder Computer baut seine Basis.
- [ ] Geschosse und Rauch (m7.4, eaf6268): auf Karten wie MP03T4
      sind Geschosse und abgedunkelte Effekte hinter Gebäuden richtig
      verdeckt und nicht unsichtbar.
- [ ] Karte EB2 (m7.4, 8818e52): kurz nach dem Start explodieren an
      acht Stellen der Karte Sprengsätze (Rauch und Schaden).
- [ ] Häuser und Szenario-Logik im Spielstand (m7.2 Agent C, noch nicht
      committet): einen Spielstand mitten im Gefecht (die KI hat Basis
      und erste Teams) und einen in ALL01 laden: Geld, Superwaffen-
      Ladung, Bauschleifen der Fabriken, die Teams der KI (ziehen
      weiter los) und die Missionsauslöser (z. B. die nächste
      Funkmeldung in ALL01) laufen weiter wie vor dem Speichern.
      Bäume und Animationen fehlen noch nach dem Laden (andere Klassen).
- [ ] Bäume, Animationen und Effekte im Spielstand (m7.2 Agent J,
      b552cb4): mitten in einem Gefecht mit Explosionen und
      fliegenden Geschossen speichern und wieder laden; ALL01T.sav und
      eine eigene Kampagnen-Speicherung laden: die Bäume stehen wie
      beim Speichern (keine doppelten, keine fehlenden, auch gefällte
      fehlen weiter), Explosionen, Rauch und Feuer laufen weiter,
      Geschosse fliegen weiter und treffen; kein Absturz kurz nach dem
      Laden aus einem laufenden Spiel (auch wenn dort Schlachtschiffe
      oder V3-Werfer standen).
- [ ] Ingenieur erobert (phase7-campaigns, 4ca91d3): ALL02 – Ingenieur
      auf die Kapelle schicken → er geht hinein, die Kapelle gehört dem
      Spieler, Ziel 1 erfüllt.
- [ ] Verbündete wechseln die Seite (phase7-campaigns, c96b312): ALL02 –
      die abgesprungenen Truppen werden nach der Landung steuerbar
      (Teamskript-Aktion 20); ALL08 – Tanya, GIs und Ingenieure nach dem
      Absprung steuerbar, die Mission geht nicht sofort verloren.
- [ ] Kein Absturz nach Teams mit Tag (phase7-campaigns, ed6281b): ALL02
      bis zum Sieg spielen, kein Absturz, wenn Trigger auslaufen.
- [ ] Angriff auf Gebäude (phase7-campaigns, d3bb357): Einheiten auf ein
      feindliches Gebäude ansetzen → sie fahren heran und schießen (ALL04:
      Zerstörer gegen den Psi-Verstärker).
- [ ] C4 (phase7-campaigns, cbe99ff): Tanya oder ein Navy SEAL auf ein
      feindliches Gebäude schicken → sie läuft hin, legt C4, läuft weg,
      kurz darauf explodiert das Gebäude.
- [ ] Kampagnenende (phase7-campaigns, eb5cfc6): SOV12 gewinnen → Abspann
      (Endfilm und Credits).
- [ ] Spione (ALL05, 609f079): Tanya räumt die drei Wehrpflichtigen am
      Sandsackdurchgang weg, dann die Spione auf das Kampflabor schicken
      → sie gehen hinein und verschwinden, „Kampflabor infiltriert“-Kette
      läuft, die Karte wird größer („Resize Player View“), die Silos
      sind danach erreichbar.
- [ ] Basisbau der KI nach Kartenvorgabe (SOV03, 609f079): Ingenieur in
      das alliierte Kampflabor schicken (vorher das Tor bei 100,47
      zerstören) → das Labor wird verkauft, an seiner Stelle entsteht das
      Psi-Leuchtfeuer, es gehört kurz danach dem Spieler, der Countdown
      läuft, Mission gewonnen.
- [ ] Anfahrt auf Gebäude (ALL05, b611ad5): Einheiten auf
      ein ummauertes Gebäude ansetzen → sie fahren auf eine Stelle in
      Waffenreichweite außerhalb der Mauer und schießen (Grizzly gegen
      die Atomraketensilos).
- [ ] Mauer durchbrechen (ALL05, b611ad5): mit dem
      befreiten Grizzly auf den Gefängniszaun feuern → das Zaunstück
      verschwindet und der Panzer kann durch die Lücke fahren.
- [ ] Zerstörer auf ein Ufergebäude (ALL04, b611ad5): Zerstörer auf den
      Psi-Verstärker ansetzen → sie fahren bis in Reichweite (nicht unter
      die Brücke) und zerstören ihn.
- [ ] Missionswechsel ALL04 → ALL05 (b611ad5): ALL04 gewinnen, während
      die KI noch etwas baut → ALL05 lädt ohne Absturz.
- [ ] Raketentruppe gehorcht (ALL02, 97f4a46): die
      Raketensoldaten nach „Rocketeers Become USA“ auf die Verteidiger
      ansetzen → sie verlassen ihren Schwebepunkt und greifen an.
- [ ] SOV03 mit Basis und Armee (97f4a46): Basis bauen,
      sieben Rhinos und Wehrpflichtige mit Yuris Psi-Einheiten zuerst
      gegen Tor und Bunker, dann gegen die Laborwachen schicken → die
      Wachen fallen (Yuri übernimmt einen Grizzly), der Ingenieur
      erreicht das Labor, das Leuchtfeuer entsteht, Mission gewonnen.
- [ ] Automatische Zielwahl in der Kampagne (agent G, d42e81e): in jeder
      Kampagnenmission schießen eigene und feindliche Einheiten im
      Bewachen-Modus ohne Befehl auf Gegner in Reichweite (auch
      Gebäude wie Tesla-Spulen und Bunker); nach einem Bewegungsbefehl
      feuern sie unterwegs; Ingenieure, Hunde ohne Ziel und unbewaffnete
      Einheiten greifen nichts von selbst an. SOV01: Wehrpflichtige an
      der zweiten Brückenhütte räumen die Feinde weg, bevor der Ingenieur
      hineingeht.
- [ ] Bauleiste zählt die Warteschlange (agent G, cee486c):
      20 Wehrpflichtige in Auftrag geben → die Zahl 20 steht auf dem
      Bild, kein Absturz.
- [ ] SOV05 spielbar (agent G, cee486c): Wehrpflichtige und
      Crazy Ivans kämpfen sich die Straße bis zum Turm frei, die
      Tesla-Soldaten erreichen den Turm, danach Sieg.
- [ ] Flak trifft Flieger (agent G, cee486c): Flakgeschütz
      oder Flakpanzer gegen Harrier/Flugzeuge → die Flieger nehmen
      Schaden und stürzen ab (Explosionsschaden in der Luft). Bekannt
      offen: gegen schwebende Raketentruppen (SOV07) platzen die
      Granaten zu tief.
- [ ] Gedankenkontrolle (Agent I, d5a72ed): Yuri auf eine feindliche
      Einheit ansetzen → kein Schaden, die Einheit wechselt die Farbe und
      gehört Yuris Seite; ausgewählter Yuri zeigt eine Linie zum Opfer;
      stirbt Yuri, kehrt das Opfer zur alten Seite zurück. SOV09: die
      Yuris übernehmen den Präsidenten → Sieg.
- [ ] Speichern mit Gedankenkontrolle (Agent I, d5a72ed): in SOV09 nach
      einer Übernahme speichern und laden → das Opfer bleibt kontrolliert,
      die Linie ist wieder da.
- [ ] Kirows nach dem Intro (Agent I, 01fbf22): SOV11 – nach dem
      Missionsstart beide Kirows auf Yuris Gebäude (CARUS03) ansetzen →
      sie fliegen hin und bombardieren es, „Yuri besiegt“, Sieg. Über
      Yuris Basis (Mitte der Karte) übernehmen Yuris die Kirows; im
      Bogen westlich herum fliegen.
- [ ] Flak gegen Raketeure (b894bfe): SOV07 – Flakgeschütze und
      Flaksoldaten um das Labor; die zwei Raketeure (um Bild 6000)
      werden in ihrer Flughöhe getroffen (Flakwolken auf Höhe der
      Raketeure, nicht darunter) und abgeschossen, das Labor hält.
      Auch prüfen: Flak gegen Kirows (SOV11) und Flugzeuge.
- [ ] SOV11 mit wirksamer Flak (9175b8f): zuerst mit
      Rekruten, Rhinos und Apokalypse die zwei Flakgeschütze bei der
      Startecke (70,123/72,121) zerstören, dann die Kirows westlich
      um die übrige Flak und Yuris Basis zu CARUS03 fliegen → Sieg.
- [ ] Stromausfall durch Spion (ALL05, fc0a14b): einen Spion in ein
      sowjetisches Kraftwerk schicken → EVA meldet die Infiltration, die
      Tesla-Spulen dieses Hauses schießen etwa 1000 Takte lang nicht
      (ca. 70 s bei normaler Geschwindigkeit), danach wieder.
- [ ] Verkleidete Spione (ALL05, 0155cfe/d41d1a6): Spion auf einen
      Wehrpflichtigen ansetzen → er sieht wie ein sowjetischer Soldat aus
      und Tesla-Spulen, Soldaten und Streifen beschießen ihn nicht; ein
      unverkleideter Spion wird beschossen.
- [ ] ALL05 wie gedacht gewinnen (362a038): Spione
      verkleiden, Kraftwerk 104,102 → Tanya räumt das Tor, zwei Spione
      ins Kampflabor; neue Spione: wieder Kraftwerk, Tanya zum Gefängnis;
      die anderen beiden nacheinander ins orange Kraftwerk 50,68, der
      Grizzly bricht den Zaun, zerstört das Silo 56,63 und fährt an den
      Spulen vorbei nach Norden (49,22); ein Spion der dritten Gruppe ins
      gelbe Kraftwerk 60,32, der Grizzly zerstört das Silo 65,40 → Sieg.
- [ ] Superwaffen-Countdowns (0795dfe): im Gefecht (Superwaffen an) baut
      der Gegner Atomraketensilo oder Eisernen Vorhang → unten rechts in
      der Kartenansicht erscheint „Atombombe 10:00“ bzw. „Eiserner Schutz
      05:00“ in seiner Farbe auf schwarzem Kasten und zählt herunter;
      bereit (00:00) blinkt die Zeile im Sekundentakt. Eigene Superwaffen
      ebenso. Spielstand speichern und laden → die Zeilen sind wieder da.
      Wird das Gebäude zerstört, verschwindet die Zeile.
- [ ] SOV07 mit Stromreserve (6428eb4): sieben eigene Kraftwerke
      südlich und westlich der Basis bauen, dazu Raffinerie, Radar, vier
      Flakgeschütze, fünf Tesla-Spulen, Waffenfabrik. Der GI-Überfall um
      Bild 8600 zerstört die Kraftwerke 76,70 und 72,73 → kurz „Wenig
      Energie“, Spulen und Flak schweigen, bis das nächste Kraftwerk
      steht; danach wieder Strom, das Labor hält bis „Massive Last
      Attempt“ → Sieg. Prüfen: ist die Leistung nur eine Einheit unter
      dem Verbrauch, schalten alle Spulen, Flak und Radar ab (wie im
      Original).
- [ ] Fallschirmjäger laufen nicht in der Luft (2e65236): Fallschirm-
      Einheiten (SOV09 „Initial Drop“, ALL02-Gegenschlag, eigene
      Fallschirmjäger) schweben senkrecht herunter und laufen erst nach
      der Landung los; ein Befehl während des Falls wird nach der
      Landung ausgeführt.
- [ ] Yuri behält seinen Sklaven (e361c2c): SOV09 – Yuri
      neben feindlichen Einheiten stehen lassen → er übernimmt eine und
      behält sie, statt reihum die nächste zu übernehmen (die alte wäre
      sonst frei). Mit Befehl auf ein neues Ziel wechselt er.
- [ ] SOV09 auf dem neuen Weg (e361c2c): die Yuris bei
      49,60 außerhalb der Prismatürme warten lassen, sie übernehmen die
      SEALs; dann den Präsidenten übernehmen → Sieg.
- [ ] SOV05 zu Ende (2e65236): nach dem Turm die restlichen Truppen von
      Land 14 aufreiben, auch IFV und zwei Bunker bei 74..76,46 abseits
      der Straße → Sieg (um Takt 10000).
- [ ] Einsatz aus dem Hauptmenü laden (4f3bbc7): Einzelspieler →
      „Einsatz laden“ → einen Spielstand wählen → „Laden“ → das Spiel
      startet am gespeicherten Stand und läuft weiter (statt zurück ins
      Einzelspielermenü): Seitenleiste mit den Bauoptionen, Befehlsleiste,
      Radar-Knöpfe, Guthaben, Farben der Landschaft und die Musik wie beim
      Laden im Spiel. Prüfen mit einem eigenen Gefecht-Spielstand, einem
      Windows-Spielstand und einem Kampagnen-Spielstand (z. B. ALL01);
      nach dem Ende eines geladenen Gefechts kommt die Gefechtseinstellung,
      nach einer Kampagne das Hauptmenü.
- [ ] Abwehrstellungen feuern weiter (90b2049, 0776d42): SOV07 –
      Flak und Tesla-Spulen nehmen nach dem ersten Abschuss das nächste
      Ziel, statt untätig stehen zu bleiben; ALL03 – Geschütztürme rund um
      die Sowjetbasis beschießen die IFVs, bis die Verstärkung kommt.
- [ ] Flak trifft nur Luftziele, Bodengeschütze keine Raketenmänner
      (fed3205): ALL02 – Flakgeschütze schießen nicht auf Bodentruppen,
      die Wachen der Kapelle nicht auf die Raketenmänner.
- [ ] SOV03 Psi-Leuchtfeuer (395313b, c0f797c): Pionier ins alliierte Labor →
      das Labor wird verkauft, das Leuchtfeuer erscheint an seiner
      Stelle und wechselt zum Spieler; mit Flak (Raketenmänner!) halten,
      bis der Timer abläuft → Sieg.
- [ ] SOV01 Pentagon (ddb8651): die Truppen über die reparierte Brücke
      schicken und alle vier Pentagon-Teile angreifen → Sieg.
- [ ] Farbmodus-Warnung beim Start (22b6590): Bildschirm im
      Kontrollfeld Monitore auf „Millionen“ stellen, `display_mode=native`
      in options.cfg, RA2 starten → Hinweis „Der Bildschirm steht auf
      Millionen Farben“ mit „Umschalten“, „Weiter“, „Beenden“.
      „Umschalten“: das Spiel läuft in Tausenden Farben, nach dem Beenden
      steht der Bildschirm wieder auf Millionen; „Weiter“: Spiel startet
      ohne Umschalten; „Beenden“: Programm endet sofort. Mit
      `display_mode=switch` (Standard) und einem Treiber mit Tausenden kommt
      keine Frage. `color_check=no_thousands` zeigt die zweite Frage
      („Grafiktreiber bietet keine Tausende Farben“, „Weiter“/„Beenden“),
      `color_check=0` schaltet die Prüfung ab. (G4: Umschalten und
      Zurückstellen geprüft; QEMU: zweite Frage geprüft.)
- [ ] Programmsymbol (b31afa0): RA2PPC zeigt im Finder das
      Stern-Symbol der Windows-Version (aus `game.exe` beim Build,
      `tools/make_icon.py`), im Ordner, auf dem Schreibtisch-Alias und in
      „Informationen“ (groß und klein), statt des leeren Programmsymbols.
      (G4: Alias auf dem Schreibtisch zeigt das Symbol, startet das Spiel
      bis ins Hauptmenü.)
- [ ] Teilweises Neuzeichnen (Phase-8-Versuch, Branch phase8-hw-spike, 86038fb):
      mit `render_dirty=1` in options.cfg ein
      Gefecht spielen. Einheiten, Explosionen, Rauch, Mauszeiger und
      Auswahlrahmen hinterlassen keine Spuren oder Reste; nach dem
      Scrollen und am Rand der aufgedeckten Fläche keine alten Bildteile;
      das Spiel läuft spürbar flüssiger als ohne den Schalter. Mit
      `render_dirty=check` meldet RA2PPC-Debug.log „0 with unrecorded
      writes“ und „0 with a stale primary“.
- [ ] 1024x768 im Spiel (Phase 8, phase8-hw-spike 86038fb): in den Optionen
      1024x768 wählen (oder ra2.ini `[Video] ScreenWidth=1024,
      ScreenHeight=768`); das Menü steht mittig auf Schwarz, im Gefecht
      füllt die Karte den Bildschirm, die Seitenleiste reicht bis unten,
      die Leiste unten liegt am Rand; Scrollen an allen vier Rändern.
- [ ] Teilweises Neuzeichnen mit Tesla-Spulen und Prisma-Türmen (Phase 8,
      44efa66): mit `render_dirty=1` ein Gefecht, in dem Tesla-Spulen,
      Prisma-Türme oder Tesla-Soldaten feuern; die Blitze und Laserstrahlen
      verschwinden nach dem Schuss vollständig, keine Linienreste auf dem
      Gelände. Funken (Einschläge) hinterlassen keine Punkte.
- [ ] Ton im großen Gefecht (Phase 8, 7215481): viele Explosionen und
      Schüsse auf einmal; jeder Ton beginnt sofort und spielt ganz, ohne
      Aussetzer, Knackser oder Wiederholung eines Stücks nach etwa einer
      halben Sekunde; das Bild ruckelt beim Einsetzen vieler Töne weniger
      als vorher.
- [ ] Speicher (Phase 8, ad62aad): im Finder „Informationen“ → Speicher
      zeigt „Bevorzugte Größe“ 122880 KB und „Minimale Größe“ 98304 KB; bei
      1024x768 ein langes Gefecht ohne Absturz oder Abbruch.
- [ ] Bildschirm nach dem Beenden (Phase 8, 6d4a2a0): Spiel beenden (auch
      nach 1024x768 oder 800x600); der Schreibtisch, die Menüleiste und
      offene Finder-Fenster sind sofort vollständig neu gezeichnet, keine
      Reste des Spielbilds und kein weißes Fenster.
- [ ] Millionen Farben (Phase 8, 6d4a2a0): Monitore auf Millionen,
      `display_mode=native`, bei der Farbfrage „Weiter“; die Farben im
      Spiel sehen aus wie in Tausenden Farben (keine Farbstiche, Gelb und
      Grün der Seitenleiste wie sonst), das Spiel läuft gleich flüssig.
- [ ] Yuri's Rache startet (Phase 9, m9.1, 8194d29): eigener
      Build `retro68/build-yuri-debug` (RA2_YURI), eigener Ordner mit den
      YR-Archiven (ra2md.mix, langmd.mix, expandmd01.mix, mapsmd03.mix,
      movmd03.mix, multimd.mix, thememd.mix, *.yro) neben denen von RA2.
      Startet ohne RA2MD.INI in 800x600; das Hauptmenü zeigt im Fernseher
      „Alarmstufe Rot 2 – Yuris Rache“, unten „Version 1.001“, „Spiel
      beenden“ abgesetzt unten rechts. Einzelspieler-Menü (Neue Kampagne,
      Einsatz laden, Gefecht) und zurück; „Spiel beenden“ fragt „Soll Yuris
      Rache wirklich beendet werden?“ vor Yuri im Gewitter in seinen
      richtigen Farben (keine weißen Flecken).
- [ ] Yuris Rache Menüs (Phase 9, m9.2, 85951d6): Neue
      Kampagne zeigt den roten Stadt-Hintergrund ohne weiße Flecken, oben
      das Alliierten-Adler-Emblem, darunter „Klicken Sie auf das
      Alliierten-Icon …“, in der Mitte den Schwierigkeitsregler, unten das
      Sowjet-Emblem mit seinem Hinweis; Maus über einem Emblem spielt es
      einmal ab und hält. Gefecht zeigt den Fallschirm-Hintergrund, die
      Dialoge (Gefecht, Optionen) sitzen oben links wie im Original, die
      Rahmen von Reglern, Listen und Auswahlfeldern sind hellgrau
      abgesetzt (nicht rot). „Einsatz laden“ ist grau, solange nur RA2-
      Spielstände da sind. RA2 (deutscher Build) unverändert rot gerahmt.
- [ ] Yuris Rache Sklavenminer (Phase 9, m9.3, c688308):
      Gefecht als Alliierte gegen einen Computer-Yuri. Die Yuri-Raffinerie
      (bzw. der Sklavenminer) lässt fünf Sklaven heraus, die zum Erz laufen,
      schaufeln, zurücklaufen und verschwinden; Yuris Geld steigt um je
      100. Ohne Erz in der Nähe wird die Raffinerie wieder zum Minenfahrzeug,
      fährt zum Erz und baut sich dort auf. Ein zerstörter Sklavenminer
      lässt seine Sklaven frei (sie gehören dann dem Zerstörer). Ein eigener
      Sklavenminer (als Yuri) arbeitet genauso.
- [ ] Yuris Rache Gefecht (Phase 9, m9.3, 38b251c):
      Gefecht zeigt in den Spalten Start „???“ (einzeilig) und Team „---“
      beim Spieler und „D“ beim Computer; leere Zeilen ohne Start/Team.
      „Karte wählen“ bietet Schlacht, Jeder gegen jeden, Team-Bündnis.
      Seite „Yuri“ wählen (Yuri-Flagge) und starten: Seitenleiste und
      Radar im Yuri-Stil (Yuri-Logo im Radar), Ansagen mit Yuris
      EVA-Stimme, das Spiel endet nicht sofort („Kurzes Spiel“ an).
      Amerika und Russland unter YR mit ihrer eigenen Seitenleiste.
- [ ] Gefecht als Sowjet (Phase 9, m9.3, 38b251c, auch der
      deutsche RA2-Build): Russland/Kuba/Libyen/Irak gewählt zeigt im
      Spiel die sowjetische Seitenleiste (vorher immer die alliierte).
- [ ] YR-Bildsymbole (Phase 9, dd6c333): Alliierte Mission 1 zeigt im
      Infanterie-Reiter den Panzerjäger mit Bild statt „MISSING CAMEO“.
- [ ] Yuris Rache Superwaffen (Phase 9, m9.3, d84db77):
      Gefecht als Yuri. Psycho-Dominator: Yuri-Kopf über dem Ziel, bei
      etwa einem Fünftel der Animation Ring am Boden, Einheiten im Umkreis
      wechseln zu Yuri (mit Ring über dem Kopf), EVA-Ansage; ein zweiter
      Dominator ist während des ersten nicht platzierbar. Genetischer
      Mutator: Infanterie im Ziel wird zu Brutes des Schützen. Psycho-
      Enthüller (Psi-Radar): Gebiet um das Ziel wird aufgedeckt.
      Kraftfeld (alliiertes Techlabor): Gebäude im Umkreis unverwundbar,
      eigener Strom kurz aus, Ausklang-Ton vor Ende. Die KI setzt
      Dominator, Mutator, Atomrakete, Sturm und Fallschirme selbst ein.
- [ ] Yuris Rache Gatling (Phase 9, m9.3, d0bf93f): Gatling-
      Panzer (Yuri) und Gatling-Geschütz feuern erst langsam, nach einigen
      Sekunden Dauerfeuer schneller (Stufe 2, 3), der Feuerton wird zum
      durchgehenden Rattern; ohne Ziel fallen sie rasch auf die erste
      Stufe zurück. Gegen Flugzeuge schießen sie mit der Flak-Waffe.
- [ ] Yuris Rache Gedankenkontrolle (Phase 9, m9.3, d0bf93f):
      Mastermind übernimmt mehrere Einheiten (drei ohne
      Schaden), ab der vierten blinkt er, nimmt regelmäßig Schaden, Funken
      sprühen und die Überlast-Stimme kommt; stirbt er, kehren alle Opfer
      mit dem „Befreit“-Ton zu ihrem Besitzer zurück. Über jedem Opfer
      dreht sich der lila Ring. Yuri Prime übernimmt auch Gebäude und
      lässt das vorige Opfer los. Der Computer schickt übernommene
      Einheiten teils in den Grinder (Geld für ihn) oder auf Jagd.
- [ ] Klonfabrik (Phase 9, m9.3, d0bf93f; auch RA2): mit
      Klonfabrik kommt jeder Infanterist aus der Kaserne ein zweites Mal
      aus der Klonfabrik (zwei Fabriken: zweimal).
- [ ] Yuris Rache Alliierte Mission 1 (Phase 9, m9.4, cc33f87): Kampagne Alliierte, ALL01 bis zum Sieg spielen. Die
      Verstärkungen kommen an ihren Wegpunkten (nicht oben links), die
      Pioniere übernehmen die Kraftwerke, danach meldet sich die Stromversorgung,
      der Dominator auf Alcatraz wird zerstört, Sieg und Punkteschirm,
      danach startet ALL02.
- [ ] Yuris Rache Sowjet Mission 1 (Phase 9, m9.4, cc33f87): Seeteil mit U-Booten/Kraken bis zur Landung; Boris
      kommt, blinkt und meldet sich, danach geht das Briefing weiter
      (vorher blieb es nach Boris stehen). Prüfen, ob die gelandeten
      Panzer und Pioniere Befehlen folgen.
- [ ] Trigger mit „wenig Strom“ (Phase 9, m9.4, auch RA2, cc33f87): Missionen, die auf niedrigen Strom reagieren, lösen
      jetzt wirklich bei Strommangel aus; wiederholende Trigger feuern
      nicht mehr jedes Bild.
- [ ] Yuris Rache KI (Phase 9, m9.3, 42d97e7): Gefecht
      gegen eine leichte Yuri-KI auf „Alamo“ ohne eigenes Eingreifen. Die
      KI baut Yuri-Kraftwerke (nicht die sowjetischen), die Sklaven
      laufen nicht fest (kein Stau vor der Raffinerie, keine wartenden
      Grüppchen), leer geerntete Sammler ziehen weiter, und die KI greift
      an und gewinnt (Original: Bild ~20900, Host: 21170).
- [ ] Yuris Rache Spielstände (Phase 9, m9.4, 32a8ec7):
      Einen mit dem Original (Yuris Rache 1.001) gespeicherten Gefecht-
      Spielstand ins Spielverzeichnis legen; „Einsatz laden“ zeigt ihn,
      Laden startet das Gefecht mit Einheiten, Gebäuden, Geld und
      Seitenleiste wie beim Speichern, das Spiel läuft weiter (KI baut und
      greift an, Sklavenminer arbeiten, Gedankenkontrolle bleibt). Im Spiel
      speichern, über das Menü wieder laden: gleicher Stand. Bekannt offen:
      Kartenauslöser können nach dem Laden erneut auslösen. Deutscher
      RA2-Build: Windows-Spielstände laden unverändert.
- [ ] Englische Fassung aus der Steam-Version (Phase 9, m9.5, e788e42):
      Mac-Build `build-english-debug` mit den Steam-Daten (Ordner
      RA2-PPC-EN, Archive als Aliase auf den deutschen Ordner). Menüs,
      Gefecht und Missionen auf Englisch, Datum/Uhrzeit in Spielständen
      im US-Format („12/8/2026 10:56:09 AM“), Fenstertitel „Red Alert 2“.
- [ ] Yuris Rache auf Englisch (Phase 9, m9.5, noch nicht committet:
      nur Build-Ordner `build-yuri-english-debug`): Menüs englisch.
