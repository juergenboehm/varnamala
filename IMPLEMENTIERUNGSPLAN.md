# Implementierungsplan für Varṇamālā

**Alle sieben Meilensteine sind abgeschlossen.** Die Kriterien der [Spezifikation](SPEZIFIKATION.md) sind erfüllt. Die [technische Abnahme A1–A6](docs/M06.md) gilt für die Anwendung, die [inhaltliche Abnahme A7](docs/M07.md) für die Lerndatei zum Referenzfilm.

Die Meilensteinprotokolle dokumentieren [M01 · Wiedergabe](docs/M01.md), [M02 · Zuordnungsmodell](docs/M02.md), [M03 · Abschnittssteuerung](docs/M03.md), [M04 · Lernbetrieb](docs/M04.md), [M05 · Zeitmarkeneditor](docs/M05.md), [M06 · Technische Abnahme](docs/M06.md) und [M07 · Lerndatei](docs/M07.md).

## Technische Grundlage

- Linux, C++17, CMake ab 3.16, Qt 5.15.13 mit Widgets, Multimedia und MultimediaWidgets. Qt Test kommt für Tests hinzu.
- Auf dem Entwicklungsrechner liegen das Qt-Kit unter `$HOME/Qt/Qt5.15.13` und der Referenzfilm unter `$HOME/Videos/varnamala.webm`. GStreamer stellt WebM, VP8 und Opus bereit. Keine fest eingebauten Benutzerpfade, keine automatischen Downloads.
- Ein früher stummer Test ohne sichtbares Fenster dekodierte Bilder bei Sprüngen auf 120 s und zurück auf 30 s. Die gemeldeten Pausenpositionen lagen 1 bzw. 13 ms hinter den gewählten Endzeiten. Diese zwei Messungen erlauben keine Aussage über die sichtbaren und hörbaren Grenzen.
- Eigenes CMake-Projekt ohne Abhängigkeit von ToyLisp. Das Video bleibt extern. Testmedien und lokale Zuordnungen werden getrennt von Quellcode und synthetischen Testdaten gehalten.

## Projektaufteilung

| Bereich | Verantwortung |
| --- | --- |
| `src/app/` | Programmstart, Koordination der drei Bereiche, Dateiwechsel und Beenden |
| `src/model/` | Zeichenliste, Zeitintervalle, Validierung, Entwurf und Änderungsstatus |
| `src/storage/` | JSON mit QJsonDocument, Dateipfade, atomarer Austausch mit QSaveFile |
| `src/player/` | Wiederverwendbares VideoSegmentPlayer-Widget mit QVideoWidget, austauschbarer Wiedergabesteuerung und QMediaPlayer |
| `src/ui/` | Hauptfenster, Akṣara-Raster, Lernsteuerung, Zeitleiste und Zeitmarkeneditor |
| `tests/` | Qt-Test-Suiten, simulierte Wiedergabe, kleine synthetische Zuordnungen |
| `docs/` | Ergebnisse der Medienprüfung, Bedienungsanleitung und Abnahmeprotokoll |

Der Player kennt Medienzeiten und Wiedergabeaufträge. Er benötigt keine Sanskrit-Daten. Eine gemeinsame Steuerung verbindet die Zeichenauswahl und den Bedienbereich mit genau einem Player. QSettings speichert Fenstergeometrie, Positionen der Trennlinien, letzte Datei und Lernpräferenzen. Fachliche Daten liegen ausschließlich in der Zuordnungsdatei.

## M01 · Projekt einrichten und Wiedergabe prüfen

1. CMake-Ziele für Anwendung, Player und optionale Tests anlegen. Qt-Kit und Multimedia-Plugin bei der lokalen Inbetriebnahme prüfen.
2. Einen sichtbaren Player mit Dateiöffnung, Ton, Positionsanzeige, Sprung und einstellbarer Endzeit bauen. Erst nach Laden, bekannter Dauer und bestätigter Positionierbarkeit einen Abschnitt starten.
3. Am Originalfilm je eine frühe, mittlere und späte Schreibung auswählen. Je fünfmal aus beiden Richtungen anspringen. Anfang, Ende, Standbild, Ton, Reaktionszeit und gemeldete Positionen protokollieren. Auch den letzten Abschnitt bis zum Medienende prüfen.
4. Normales Tempo, 0,75× und 0,5× testen. Ein kurzes Positionsmeldeintervall als Ausgangspunkt verwenden und die tatsächliche Meldefrequenz messen.

**Ergebnis** · Nach 38 Messläufen und sieben abschließenden Sichtprüfungen bleiben QMediaPlayer und QVideoWidget mit OpenGL unter X11 die Grundlage. Für den Lernbetrieb sind 1,0× als Vorgabe sowie 0,75× und 0,5× freigegeben. Falls die endgültige Steuerung in M03 trotz geeigneter Grenzen den ersten Strich auslässt, das Standbild wechselt oder der nächste Laut hörbar wird, die Ursache eingrenzen und bei Bedarf einen direkten GStreamer-Segmentversuch durchführen.

## M02 · Zuordnungsmodell und Speicherung

**Ergebnis** · Die Bibliothek `varnamala_mapping` erkennt fehlende Videodateien und unterstützt die bestätigte Neuverknüpfung sowie den Abbruch eines Dateiwechsels. Beide Testsuiten haben bestanden. Die zugehörigen Dateidialoge folgen in M04, die Bearbeitung und die Speicheraktionen in M05.

1. Datentypen für Zeichen, optionales Zeitpaar und eine geordnete Liste pro Video festlegen. Zeitwerte intern als qint64 in Millisekunden führen.
2. Strukturprüfung und Prüfung gegen die geladene Videodauer trennen. Gruppierung, NFC-Vergleich, Zeitformatierung und Hinweise bei Überschneidungen implementieren.
3. JSON zunächst in ein temporäres Modell einlesen. Bei fehlendem Video eine neue Verknüpfung anbieten. Erst nach erfolgreicher Prüfung den aktiven Stand austauschen.
4. Atomar ohne direkten Schreibfallback speichern. Identität mit dem Video auch bei Pfadaliasen prüfen. Erst nach erfolgreichem Abschluss Dateipfad und gespeicherten Vergleichsstand aktualisieren.

**Prüfung** · Leere und teilweise gefüllte Listen, mehrteilige Zeichen, doppelte Zeichen, fehlende Einzelgrenzen, negative und gebrochene Werte, direkt angrenzende Bereiche, Ende gleich Dauer, fehlerhaftes JSON und unbekannte Versionen abdecken. Speichern unter anderem Verzeichnis, abgebrochene Neuzuordnung und simulierten Schreibfehler prüfen (A5, A6).

## M03 · Abschnittssteuerung absichern

**Ergebnis** · Alle drei Testsuiten, die 38 Vergleichsmessungen und der Steuerungstest mit dem Referenzfilm waren erfolgreich. Der Nutzer hat Zeichenwechsel, Pause und Wiederholung in der [Sichtprüfung](docs/M03.md#sichtprüfung) bestätigt.

1. Laden, bereit, Positionieren, freie Wiedergabe, Abschnittswiedergabe, manuelle Pause, Abschnittsende, Wiederholungspause und Fehler als explizite Zustände behandeln.
2. Bei neuer Auswahl alte Timer und ausstehende Aktionen entwerten. Während eines Sprungs nur den jüngsten Folgewunsch behalten. Positionssignale des vorherigen Abschnitts dürfen den neuen Abschnitt weder starten noch beenden. Da Qt-Positionsmeldungen keine Auftragsnummer tragen, Sprünge koordinieren und die erreichte Zielposition vor Freigabe prüfen. Bei Zeitüberschreitung mit verständlicher Meldung anhalten.
3. Endgrenze nur bei aktiver Abschnittswiedergabe überwachen. Die Medienposition bleibt bei verändertem Tempo maßgeblich. Wiederholungspausen laufen in realer Zeit. Medienende und Erreichen der Endgrenze dürfen zusammen nur einen Übergang auslösen.
4. Freien Lauf, einmalige Probe und Lernwiedergabe über dieselbe Steuerung anbieten. Beim Moduswechsel alle automatischen Neustarts abbrechen.

**Prüfung** · Mit einer simulierten Medienquelle und kontrollierbaren Zeitgebern verzögerte Meldungen, A–B–A, Rückwärtssprünge, Pause beim Sprung, ausbleibende Positionierung, Dateiaustausch und Abbruch der Schleife reproduzieren. Danach M01 mit der endgültigen Steuerung wiederholen (A2–A4).

## M04 · Hauptfenster und Lernbetrieb

**Ergebnis** · Der Nutzer hat die Fensteraufteilung, den Neustart und das Schließen mit stabiler, warnungsfreier Bildausgabe abgenommen. Das gemeinsame Hauptfenster und der Lernbetrieb sind mit einer [Zuordnung für vier Zeichen](examples/M04.json) benutzbar. Die [technischen Prüfungen und die Schritte für die Sichtprüfung](docs/M04.md) sind dokumentiert. Speichern und Rückfrage bei ungesicherten Dateiänderungen wurden für neue und neu verknüpfte Zuordnungen aus M05 vorgezogen.

1. Ein `QMainWindow` mit Menü- und Statusleiste aufbauen. Ein horizontaler `QSplitter` enthält links einen vertikalen `QSplitter` mit Player oben und Bedienbereich unten sowie rechts die durchgehende Akṣara-Spalte. Alle drei Bereiche bleiben fest integriert. Bei beiden Splittern das vollständige Einklappen der Bereiche verhindern.
2. Rechts ein scrollbares, gruppiertes Raster mit geeigneter Devanāgarī-Schrift, IAST, Auswahlmarkierung und Tastaturnavigation aufbauen. Fehlende Schriftunterstützung erkennbar machen.
3. Links unten Transportfunktionen, Tempo und Wiederholung mit dem Player verbinden. Aktuelles Zeichen und Status synchron anzeigen.
4. Fenstergeometrie und beide Splitter-Zustände speichern und beim Start im sichtbaren Bereich wiederherstellen. Dateidialoge und Start ohne vorhandene Zuordnung umsetzen.

**Zwischenstand** · Mit einer kleinen, am Film geprüften Zuordnung ist die Anwendung zum Lernen benutzbar. Beide Trennlinien verschieben und die Aufteilung nach einem Neustart prüfen, nach Möglichkeit auch bei geänderter Monitoranordnung. Tastatur, Skalierung, kleine Fenstergrößen und wiederholte Zeichenwechsel testen (A1–A4).

## M05 · Zeitmarkeneditor und Erfassung

**Ergebnis** · Der Nutzer hat die Feinsprünge ohne grüne Bilder, die automatische Gruppenfolge und den Wechsel zwischen „Frei abspielen“ und „Halt“ bestätigt und M05 abgenommen. Die vier Testsuiten, die Erfassung von drei Einträgen und die [Bildprüfung bei 100 Sprüngen](docs/M05.md#feinsprünge-unter-x11) bestanden. Die [Anleitung zur Erprobung](docs/M05.md) beschreibt Erfassung, Korrektur, Speicherung und Neustart.

1. Im Bearbeitungsmodus den Bedienbereich links unten um Zeitleiste und Zeitmarkeneditor erweitern. Die rechte Akṣara-Spalte behält ihre volle Höhe. Zeichen anlegen, bearbeiten, gruppieren, verschieben und löschen. Auswahl lädt einen separaten Entwurf.
2. Freies Abspielen, Ziehen auf der Zeitleiste und Feinsprünge realisieren. Beim Ziehen Positionsrückmeldungen von der Mausposition trennen. Nach Loslassen den endgültigen Sprung ausführen. Erst danach I und O freigeben.
3. Zeitfelder, Bereichsmarkierung, Dauer, Grenzkorrektur und verständliche Validierung verbinden. Die einmalige Probe liest den Entwurf direkt. Eine Probe darf weder das Modell ändern noch eine Lernschleife aktivieren.
4. Übernehmen, Verwerfen, Zeitpaar entfernen und Speichern implementieren. Beim Wechsel zuerst den Entwurf und anschließend gegebenenfalls den Dateistand klären. Dieselbe Prüfung beim Schließen des Hauptfensters und beim Beenden über das Menü ausführen.
5. Als ersten Praxistest drei Zeichen vom leeren Dokument bis zur erneuten Wiedergabe nach Programmneustart erfassen.

**Prüfung** · Vorläufig nur eine Marke setzen, Grenzen vertauschen, korrigieren, Probe starten, verwerfen, erneut erfassen und speichern. Alle Abbruchwege einschließlich Schließen des Hauptfensters und Beenden über das Menü prüfen. Nach einem Schreibfehler muss eine erneute Speicherung möglich bleiben (A1, A3, A5, A6).

## M06 · Technische Abnahme und Dokumentation

**Ergebnis** · Die Tests in Debug und Release, die Skalierungsprüfung und der sichtbare Durchlauf mit Ton sind bestanden. Der Nutzer bestätigte die Lernwiedergabe und die Probe bei allen vier Zeichen sowie den unauffälligen Ton. Das [Abnahmeprotokoll](docs/M06.md) dokumentiert A1–A6.

- Automatisierte Modell-, Speicher-, Steuerungs- und Oberflächentests per CTest ohne Referenzfilm und ohne Netzwerk ausführen. Den sichtbaren Test mit Ton separat auf dem Linux-Desktop durchführen.
- Die Kriterien A1–A6 der Spezifikation einzeln protokollieren. Für Medienfehler Abschnitt, Sprungrichtung, Tempo und beobachtetes Verhalten festhalten.
- README mit Voraussetzungen, Build- und Testbefehlen sowie Kurzanleitung zur Erfassung erstellen. Bekannte Einschränkungen bei Zeitauflösung, Ton und Plattformen dokumentieren.

**Freigabe** · A1–A6 sind erfüllt. Die geprüften Geschwindigkeiten 1,0×, 0,75× und 0,5× stehen im Lernbetrieb zur Verfügung.

## M07 · Lehrvideo vollständig erschließen

**Ergebnis** · Der Nutzer hat alle 49 Abschnitte in 13 Lautgruppen geprüft und die [Lerndatei](examples/M07.json) abgenommen. Mit der Bestätigung von ह, क्ष, त्र und ज्ञ ist auch A7 erfüllt.

Das [Abnahmeprotokoll](docs/M07.md) dokumentiert den Zeichenbestand, die Auswahl der Zeitgrenzen und die Prüfung am Lehrfilm. Die [49 Messungen](docs/M07-messung.csv) stimmen mit den Einträgen der Lerndatei überein. Das Originalvideo bleibt unverändert und wird nicht mit der Anwendung ausgeliefert.
