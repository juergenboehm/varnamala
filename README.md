# Varṇamālā · वर्णमाला

Varṇamālā spielt zu jedem zugeordneten Akṣara die passende Schreibung aus einem lokalen Video ab. Im [Lernmodus](docs/M04.md) stehen das Video und die Bedienung links und die Zeichen rechts. Der Film bleibt unverändert. Die Zeitmarken liegen in einer [JSON-Zuordnung](docs/M02.md). Im [Bearbeitungsmodus](docs/M05.md) lassen sich Zeichen erfassen und Abschnitte am laufenden Film markieren.

**Für den Einstieg** brauchst Du ein lokales Video. Der Lehrfilm selbst ist nicht im Repository enthalten. Für die passende Filmfassung gibt es eine [geprüfte Zuordnung mit 49 Zeichen](examples/M07.json). Mit einem eigenen Video kannst Du [eine neue Zuordnung anlegen](#zeichen-und-zeiten-erfassen).

## Bauen und starten

Voraussetzungen sind Linux, C++17, CMake ab 3.16, Qt 5.15 mit Widgets, Multimedia und MultimediaWidgets sowie das Qt-Multimedia-Plugin für GStreamer. Für das Referenzvideo werden WebM, VP8 und Opus benötigt. Die Tests verwenden zusätzlich Qt Test.

Für die Schrift empfiehlt sich Noto Serif Devanagari. Unter X11 nutzt die Anwendung standardmäßig die [eingebettete Fensterausgabe mit EGL](docs/M04.md#videoausgabe-unter-x11). Die GStreamer-Ausgabe lässt sich mit `gst-inspect-1.0 glimagesink` prüfen. Bestehende, nicht leere Vorgaben für `GST_GL_PLATFORM`, `QT_GSTREAMER_WINDOW_VIDEOSINK` und `QT_GSTREAMER_WIDGET_VIDEOSINK` haben Vorrang. Auf einem System ohne EGL lässt sich GLX für einen Start mit `GST_GL_PLATFORM=glx ./build/varnamala` wählen. Die frühere Widget-Ausgabe lässt sich über `QT_GSTREAMER_WIDGET_VIDEOSINK=glimagesink` aktivieren.

Bei VP8 bevorzugt Varṇamālā unter X11 den Softwaredecoder `vp8dec`, um grüne Standbilder bei Feinsprüngen zu vermeiden. Mit `gst-inspect-1.0 vp8dec` lässt sich seine Verfügbarkeit prüfen. Fehlt er, wählt GStreamer einen anderen verfügbaren Decoder. Eine eigene VP8-Vorgabe in `GST_PLUGIN_FEATURE_RANK` hat Vorrang.

Das Repository klonen und ins Projektverzeichnis wechseln.

```sh
git clone https://github.com/juergenboehm/varnamala.git
cd varnamala
```

Zum Bauen sollte `qmake` auf das gewünschte Qt-5-Kit verweisen.

```sh
cmake -S . -B build -DCMAKE_PREFIX_PATH="$(qmake -query QT_INSTALL_PREFIX)"
cmake --build build --parallel
./build/varnamala
```

Als Argument ist eine lokale JSON-Datei oder ein Video möglich. Ohne Argument öffnet die Anwendung die letzte Zuordnung, falls vorhanden. Die Wiedergabe startet erst auf Anforderung. Für einen Build ohne Qt Test beim Konfigurieren `-DBUILD_TESTING=OFF` ergänzen.

### Entwicklung mit CLion

Das Projektverzeichnis mit der `CMakeLists.txt` öffnen. Das Debug-Profil kann ein eigenes Verzeichnis wie `cmake-build-debug` verwenden. Der Terminal-Build in `build` bleibt davon unabhängig. Falls CMake das Qt-Kit nicht findet, im Profil die Option `-DCMAKE_PREFIX_PATH=<Qt-Installationsverzeichnis>` setzen. Den Wert liefert `qmake -query QT_INSTALL_PREFIX`.

Git verwaltet das Projektverzeichnis mit der `CMakeLists.txt`. CLion-Einstellungen in `.idea/`, Build-Verzeichnisse wie `cmake-build-debug/` und `build/` sowie persönliche CMake-Profile in `CMakeUserPresets.json` bleiben lokal. Für eigene Zuordnungen den Ordner `local/` anlegen. Die Vorlagen unter `examples/` gehören zum Repository.

Das Startziel ist `varnamala`. Die Testziele heißen `test_mapping`, `test_playback`, `test_player` und `test_editor`. Für alle vier Testsuiten eignet sich CTest, etwa mit `(cd cmake-build-debug && ctest --output-on-failure)`.

## Lernen

Das [Abnahmeprotokoll](docs/M07.md) enthält die 49 Zeichen in 13 Lautgruppen mit IAST sowie die Angaben zur Filmfassung. Die Zeitmarken passen nur zu dieser Fassung.

Beim ersten Start mit dem Referenzfilm die Vorlage öffnen. Wenn der Film in einem anderen Ordner liegt, `varnamala.webm` im Dialog auswählen und die Verknüpfung bestätigen. Mit **Datei → Speichern unter …** die eigene Kopie als `local/M07.json` ablegen.

```sh
mkdir -p local
./build/varnamala examples/M07.json
```

Die gespeicherte Arbeitskopie lässt sich direkt starten.

```sh
./build/varnamala local/M07.json
```

1. **Zuordnung öffnen** (Strg+O) lädt eine andere JSON-Datei.
2. Rechts ein Zeichen anklicken oder mit Tab und den Pfeiltasten ansteuern und mit Eingabe aktivieren. Dasselbe Zeichen startet bei erneutem Anklicken von vorn. Einträge ohne Zeitmarken sind gesperrt. **IAST** blendet die Umschrift im Raster ein oder aus.
3. Links unten stehen das ausgewählte Zeichen, seine Umschrift und die Wiedergabefunktionen. **Von vorn** startet den Abschnitt jederzeit neu. **Pause** und **Fortsetzen** unterbrechen ihn und setzen ihn fort. Mit Fokus im Video schaltet die Leertaste zwischen diesen Funktionen um.
4. **Wiederholen** und **Schreibpause** steuern die Lernschleife. Ausschalten während der Wartezeit verhindert den nächsten Durchlauf. Tempo, Pausenlänge, Lautstärke und IAST-Anzeige sowie Fenstergröße und Trennlinien werden beim Beenden gespeichert. Die Wiederholung bleibt beim nächsten Start zunächst aus.

## Zeichen und Zeiten erfassen

1. **Datei → Neue Zuordnung aus Video** (Strg+N) öffnet einen Film mit leerer Zeichenliste im Bearbeitungsmodus. Für eine vorhandene Zuordnung **Modus → Bearbeitungsmodus** (Strg+E) einschalten. Bei Bedarf die horizontale Trennlinie nach oben ziehen.
2. Rechts **Zeichen hinzufügen** oder ein vorhandenes Zeichen wählen. Links unten Devanāgarī und IAST eingeben und eine Lautgruppe wählen oder eintippen. Die [13 Standardgruppen](SPEZIFIKATION.md#zeichen-erfassen) stehen von Anfang an zur Auswahl. Das Raster ordnet sie automatisch an. Eigene Gruppen folgen am Ende. Für ein neues Zeichen sind beide Zeitmarken zunächst leer.
3. Mit **Frei abspielen** den Film starten und mit derselben Taste **Halt** an der gewünschten Stelle anhalten. **Frei abspielen** setzt die Wiedergabe dort fort. Alternativ auf der Zeitleiste suchen. Bei Bedarf die Position mit **−** und **+** um 33 oder 100 ms verschieben. **Anfang (I)** übernimmt die aktuelle Position. **Ende (O)** markiert die erste nicht mehr zum Abschnitt gehörende Zeit. Die Buchstabentasten wirken außerhalb der Eingabefelder.
4. Zum Korrigieren direkt in die Zeitfelder schreiben oder die Tasten daneben verwenden. **Probe abspielen** prüft genau den angezeigten Abschnitt einmal. **Zeitmarken entfernen** leert beide Felder und behält das Zeichen.
5. **Übernehmen** übernimmt den Entwurf in die Liste. **Verwerfen** stellt den bisherigen Eintrag wieder her. Mit ↑ und ↓ unter dem Raster lässt sich ein Eintrag innerhalb seiner Lautgruppe verschieben. **Löschen …** entfernt ihn nach Bestätigung.
6. **Datei → Speichern** (Strg+S) schreibt die gesamte Liste als JSON. **Strg+E** führt anschließend zurück zum Lernen. Die [Kurzanleitung zu M05](docs/M05.md) enthält drei erprobte Beispielzeiten.

## Einen Ausschnitt prüfen

1. **Modus → Wiedergabeprüfung** (Strg+T) öffnet die temporäre Prüfung. Änderungen in dieser Ansicht werden nicht in die Zuordnung übernommen. Zum dauerhaften Ändern der Zeitmarken Strg+E verwenden.
2. Mit dem Schieberegler eine Stelle im Film suchen. Beim Loslassen springt der Player zur gewählten Position und pausiert.
3. **Anfang (I)** und **Ende (O)** übernehmen die aktuelle Position. Alternativ beide Zeiten als `mm:ss.mmm` eingeben. **Zum Anfang** zeigt die Startstelle.
4. **Abschnitt abspielen** startet am eingetragenen Anfang. Mit **Wiederholen** beginnt der Abschnitt nach einer **Schreibpause** von 0 bis 30 Sekunden erneut. Vorgabe sind zwei Sekunden und ausgeschaltete Wiederholung. Ausschalten während der Pause verhindert den nächsten Start.
5. **Probe abspielen** spielt den Abschnitt auch bei gesetztem Häkchen genau einmal. **Frei abspielen** startet die Wiedergabe ab der aktuellen Position ohne Abschnittsgrenze. Die Taste wechselt dabei zu **Halt**. Ein Sprung mit dem Schieberegler beendet die Abschnittsprüfung.
6. Die erste Taste wechselt je nach Zustand zwischen **Wiedergabe**, **Pause**, **Fortsetzen**, **Erneut** und **Abbrechen**. Bei Fokus im Video hat die Leertaste dieselbe Funktion. **Abbrechen** hält das Standbild und lässt die Wiederholung für den nächsten manuellen Start eingeschaltet.
7. Unter **Tempo** stehen 1,0× (Vorgabe), 0,75× und 0,5× zur Wahl. Das Tempo verändert die Dauer der Schreibpause nicht.

## Grenzen der Wiedergabe

- **Zeitauflösung** · Die Zeitmarken sind ganze Millisekunden. Bei 30 Bildern pro Sekunde entspricht ein Schritt von 33 ms ungefähr einem Bild. Sprung und Halt sind nicht bildgenau. Die Endmarke mit etwas Abstand zum nächsten Bildwechsel wählen und die Probe ansehen.
- **Ton** · Die gemeldete Position kann vom hörbaren und sichtbaren Halt abweichen. Der Referenzfilm enthält an den geprüften Stellen durchgehende Musik. Bei anderen Filmen mit gesprochenen Zeichen jede Grenze auch nach Gehör prüfen.
- **Plattform** · Geprüft wurde Linux unter X11 mit Qt 5.15.13 und GStreamer. Andere Treiber, Wayland und ein Wechsel der physischen Monitoranordnung wurden nicht geprüft. Die VP8-Softwaredekodierung kann die CPU stärker belasten.

## Tests

```sh
(cd build && ctest --output-on-failure)
```

CTest benötigt weder Referenzfilm noch Desktop. Für die vollständigen Tests ist FFmpeg mit libvpx erforderlich. Die Tests erzeugen temporäre stumme WebM-Clips für die Prüfung von Bedienung und Medienende. Fehlt der Encoder, werden die betreffenden Fälle übersprungen.

Die [technische Abnahme M06](docs/M06.md) vergleicht Lernmodus und Probe im gemeinsamen Hauptfenster. Der sichtbare Test mit Ton dauert etwa 75 Sekunden, benötigt keine Eingaben und verwendet eigene temporäre Einstellungen. Bitte auf den ersten Strich und das fertige Zeichen bei इ, ट, ह und ज्ञ achten.

```sh
./build/acceptance_check "$HOME/Videos/varnamala.webm"
```

Für die kurze [Sichtprüfung der Steuerung](docs/M03.md) öffnet sich für etwa 30 Sekunden ein Videofenster mit Ton. Die einzelnen Schritte laufen automatisch ab.

```sh
./build/media_check --steuerung "$HOME/Videos/varnamala.webm"
```

Unter X11 prüft ein stummer Test das Bild bei 100 Sprüngen im [Bearbeitungsmodus](docs/M05.md#feinsprünge-unter-x11). Das Testfenster währenddessen sichtbar und unverdeckt lassen.

```sh
./build/media_check --feinschritte "$HOME/Videos/varnamala.webm"
```

Ohne Zusatzoption wiederholt das Programm die 38 [Messungen aus M01](docs/M01.md) und schreibt Messwerte als CSV. Das dauert etwa vier Minuten. Alle Aufrufe von `media_check` erwarten die in der [Spezifikation](SPEZIFIKATION.md) beschriebene Videofassung.

```sh
./build/media_check "$HOME/Videos/varnamala.webm" > build/messung.csv
```
