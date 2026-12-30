# Varṇamālā · वर्णमाला

Fachliche Spezifikation · Abgenommener Stand M01–M07 · [Implementierungsplan](IMPLEMENTIERUNGSPLAN.md)

## Ziel und Umfang

Varṇamālā zeigt die Schreibung einzelner Devanāgarī-Akṣaras aus einem lokalen Lehrvideo. Ein Klick auf ein Zeichen spielt genau den dafür vorgesehenen Lernabschnitt ab. Im selben Programm lassen sich die Abschnitte anlegen, prüfen und korrigieren. Das Video bleibt unverändert. Alle Funktionen arbeiten offline.

Die erste Fassung ist eine eigenständige Linux-Desktopanwendung unter dem Projektnamen `varnamala`. Sie benötigt weder ToyLisp noch dessen Dienste. Eine spätere Einbindung des Players in andere Qt-Anwendungen bleibt möglich.

**Referenzmaterial** ist die lokal vorhandene Datei `$HOME/Videos/varnamala.webm` (VP8, 1920 × 1080, 30 Bilder/s, Opus stereo, ca. 11:31,289). Dieser Pfad ist ein Beispiel für den Entwicklungsrechner. Das Video bleibt außerhalb des Projekts. Zeichenbestand, Reihenfolge, IAST und Zeitgrenzen sind am Video zu prüfen. Die [technische Abnahme](docs/M06.md) erfolgte mit [vier Zeichen](examples/M04.json). Die [Lerndatei für diese Filmfassung](examples/M07.json) und ihre inhaltliche Abnahme sind in [M07](docs/M07.md) dokumentiert.

## 1. Fenster und Bedienung

Ein einziges Hauptfenster enthält drei fest integrierte Bereiche. Die rechte Spalte nimmt die gesamte Höhe zwischen Menü- und Statusleiste ein. Zwei verschiebbare Trennlinien regeln die Spaltenbreite und die Höhe des Videos über dem Bedienbereich. Kein Bereich lässt sich als eigenes Fenster ablösen.

```text
┌───────────────────────────────────┬──────────────────┐
│                                   │                  │
│              Video                │     Akṣaras      │
│                                   │                  │
├───────────────────────────────────┤  Zeichenraster   │
│  Wiedergabe und ggf. Zeitmarken   │                  │
└───────────────────────────────────┴──────────────────┘
```

- **Rechts** steht das scrollbare, nach Lautgruppen gegliederte Zeichenraster mit großer Devanāgarī-Schrift und zuschaltbarer IAST-Beschriftung. Das aktuelle Zeichen ist hervorgehoben.
- **Links oben** erscheint das Video mit erhaltenem Seitenverhältnis.
- **Links unten** stehen das gewählte Zeichen, IAST, Wiedergabestatus und die Steuerung für Wiedergabe, Pause, Neustart, Wiederholung und Tempo. Im Bearbeitungsmodus erweitert sich dieser Bereich um Zeitleiste und Zeitmarkeneditor.

Die Menüleiste bietet Dateiaktionen und den Moduswechsel an. Beim Wechsel bleiben Video und Zeichenauswahl erhalten. Die Anwendung speichert Fenstergeometrie und Positionen der Trennlinien lokal. Bei veränderter Monitoranordnung öffnet sich das Hauptfenster im sichtbaren Bereich. Wird das Beenden abgebrochen, bleibt das Hauptfenster geöffnet.

Die Oberfläche ist deutsch. Alle Schaltflächen sind per Tastatur erreichbar. Pfeiltasten bewegen den Rasterfokus, Eingabe aktiviert das Zeichen. Leertaste im Videobereich pausiert oder setzt fort. Texteingaben behalten ihre normalen Tastaturfunktionen.

## 2. Lernmodus

1. Beim ersten Start stehen „Zuordnung öffnen“ und „Neue Zuordnung aus Video“ bereit. Später wird die letzte Datei nach Möglichkeit ohne automatischen Wiedergabestart geöffnet.
2. Ein Klick auf ein zugeordnetes Zeichen startet dessen Abschnitt mit Ton. Erneutes Anklicken startet ihn von vorn. Ein anderes Zeichen ersetzt die bisherige Auswahl sofort, auch während eines Sprungs oder einer Wiederholungspause.
3. Am Ende pausiert das Video. Das letzte Bild des Abschnitts soll als Schreibvorlage sichtbar bleiben. „Erneut“ beginnt am Anfang. „Fortsetzen“ nach manueller Pause bleibt im Abschnitt.
4. Eine optionale Schleife wiederholt den Abschnitt mit einer einstellbaren Schreibpause von 0 bis 30 Sekunden. Vorgabe sind ausgeschaltete Wiederholung und zwei Sekunden Pause. Ausschalten während der Wartezeit verhindert den nächsten Start.
5. Vorgabe ist normales Tempo. 0,75× und 0,5× werden nach erfolgreicher Prüfung des Wiedergabesystems angeboten. Eine Änderung der Geschwindigkeit verändert keine Zeitmarken.
6. Noch unzugeordnete Zeichen sind sichtbar, ausdrücklich gekennzeichnet und im Lernmodus deaktiviert. Ohne gültiges Video bleibt die Wiedergabe gesperrt.

## 3. Bearbeitungsmodus für Zeitmarken

Der Modus ist ausdrücklich einzuschalten. Der Wechsel hält die Wiedergabe an und beendet jede Schleife. Eine neue Zuordnung beginnt mit einem frei gewählten Video und einer leeren Zeichenliste. Auch eine teilweise erfasste Liste lässt sich speichern und später fortsetzen.

### Zeichen erfassen

„Zeichen hinzufügen“ erfasst Devanāgarī, IAST und Lautgruppe. Das editierbare Auswahlfeld bietet bereits für das erste Zeichen alle Standardgruppen an. Die feste Reihenfolge im Auswahlfeld und im Raster lautet Vokale, Diphthonge, Anusvāra, Visarga, Gutturale, Palatale, Retroflexe, Dentale, Labiale, Halbvokale, Zischlaute, Hauchlaut und Konjunkte. Das Raster zeigt nur belegte Gruppen. Eigene Gruppen folgen in der Reihenfolge ihres ersten Auftretens.

Innerhalb einer Gruppe lassen sich die Zeichen mit ↑ und ↓ verschieben. Die Auswahl eines Zeichens lädt dessen Daten ohne automatisches Abspielen. „Zeitmarken entfernen“ behält das Zeichen. „Zeichen löschen“ entfernt nach Bestätigung den gesamten Eintrag.

### Einen Abschnitt bestimmen

| Aktion | Ergebnis |
| --- | --- |
| „Frei abspielen“ / „Halt“ | Startet den freien Lauf ab der aktuellen Position. Dieselbe Taste zeigt „Halt“ und hält das Bild dort an. „Frei abspielen“ setzt den Lauf an dieser Stelle fort. |
| Auf der Zeitleiste suchen | Das ganze Video ist zugänglich, auch vor und nach einem vorhandenen Abschnitt. |
| Pause und Feinschritt | Sprung um ±33 ms oder ±100 ms, begrenzt auf die Videodauer. |
| „Anfang setzen“ (I) | Übernimmt die gemeldete aktuelle Medienposition als Anfang. |
| „Ende setzen“ (O) | Übernimmt die Position als erste nicht mehr zum Abschnitt gehörende Zeit. |
| Zeitfeld ändern | Direkte Eingabe als `mm:ss.mmm` oder Verschieben der betreffenden Grenze um einen Feinschritt. |
| „Probe abspielen“ | Spielt die vorläufigen Grenzen einmal ab und pausiert am Ende. |
| „Übernehmen“ | Überträgt den gültigen Entwurf in die aktuelle Zuordnung im Arbeitsspeicher. |
| „Verwerfen“ | Stellt die zuletzt übernommenen Werte des Zeichens wieder her. |
| „Speichern“ / „Speichern unter …“ | Schreibt die gesamte Zuordnung als JSON-Datei. |

Aktuelle Position, Anfang, Ende und berechnete Dauer sind gleichzeitig sichtbar. Die Zeitleiste hebt den Bereich hervor. Während eines noch laufenden Sprungs ist die Übernahme der Position gesperrt. Die Feinschritte sind Zeitangaben. Bei 30 Bildern/s entsprechen 33 ms ungefähr einem Bild. Eine exakte Einzelbildnavigation wird nicht zugesichert.

Ein Entwurf darf vorübergehend nur eine Grenze enthalten. Fehlende, vertauschte oder außerhalb des Videos liegende Grenzen werden am Feld erklärt und sperren Probe und Übernahme. Ein vollständig unmarkiertes Zeichen ist zulässig. Eine Überschneidung mit einem anderen Abschnitt erzeugt einen Hinweis mit dem betroffenen Zeichen. Gemeinsame Übergänge sind erlaubt. Lücken sind zulässig.

**Beispiel für die Erfassung** · Im freien Lauf den Beginn der Schreibung von क suchen, pausieren, fein korrigieren und I drücken. Bis kurz vor die nächste Darstellung gehen und O drücken. In der Probe prüfen, ob der erste Strich, das fertige Zeichen und der gewünschte Ton enthalten sind. Bei Bedarf die Grenzen nachstellen, übernehmen und speichern. Dann das nächste Zeichen auswählen.

### Schutz vor Datenverlust

Ein geänderter Entwurf und eine geänderte Datei sind getrennt erkennbar. Vor Zeichenwechsel, Moduswechsel, Speichern oder Schließen wird ein offener Entwurf mit „Übernehmen“, „Verwerfen“ oder „Abbrechen“ geklärt. Ungültige Entwürfe können nur korrigiert oder verworfen werden. Vor Dateiwechsel und Beenden folgt bei ungespeicherten Dateiänderungen „Speichern“, „Verwerfen“ oder „Abbrechen“. Ein abgebrochener oder fehlgeschlagener Speichervorgang lässt Daten und Fenster offen. Reine Wiedergabe ändert keine Zuordnung.

## 4. Zuordnungsdatei, Version 1

Eine UTF-8-JSON-Datei beschreibt genau ein Video. Das folgende Beispiel ist synthetisch und enthält keine ermittelten Zeiten des Lehrvideos.

```json
{
  "version": 1,
  "video": "varnamala.webm",
  "aksharas": [
    {
      "group": "Vokale",
      "devanagari": "अ",
      "iast": "a",
      "start": 12500,
      "end": 21800
    },
    {
      "group": "Konsonanten",
      "devanagari": "क",
      "iast": "ka"
    }
  ]
}
```

- Alle gezeigten Felder außer dem Zeitpaar sind Pflichtfelder. Die Liste darf leer sein. Textfelder enthalten sichtbaren Text. Devanāgarī-Einträge dürfen mehrere Unicode-Zeichen umfassen und müssen nach NFC-Normalisierung eindeutig sein.
- `start` und `end` fehlen gemeinsam oder sind ganze Millisekunden ab Videobeginn. Es gilt `0 ≤ start < end ≤ Videodauer`. Das Intervall ist halboffen, also `[start, end)`. Zwei Abschnitte dürfen sich eine Grenze teilen.
- `video` bezeichnet einen lokalen Dateipfad. Relative Pfade beziehen sich auf das Verzeichnis der JSON-Datei. Beim Speichern unter einem anderen Namen wird der Pfad für denselben Film neu berechnet. Absolute lokale Pfade sind zulässig. Netzwerkadressen sind ausgeschlossen.
- Unbekannte Versionen, unbekannte Felder und strukturelle Fehler führen zu einer verständlichen Meldung mit Feld und gegebenenfalls Eintragsnummer. Die bisherige Zuordnung bleibt erhalten. Speichern erfolgt atomar und darf die Videodatei nicht überschreiben.
- Bei fehlendem Video kann die zugehörige Datei neu ausgewählt werden. Erst nach Laden und Prüfung der Dauer wird die Zuordnung zur Wiedergabe freigegeben. Bei zu kurzen Ersatzvideos werden betroffene Einträge genannt. Grenzen werden nie automatisch gekürzt. Eine neue Verknüpfung erfordert eine bewusste Bestätigung und markiert die Datei als geändert.

## 5. Wiedergabequalität und Abnahme

Die Schnittstelle von Qt 5 meldet Positionen in Millisekunden. Meldezeitpunkt, sichtbares Bild und hörbarer Ton können voneinander abweichen. Für die Abnahme zählt die sicht- und hörbare Wiedergabe. Die Zeitwerte dienen zusätzlich der Diagnose.

| ID | Abnahmekriterium |
| --- | --- |
| A1 | Video links oben, Bedienbereich links unten und die durchgehende Akṣara-Spalte rechts sind in einem Hauptfenster gleichzeitig nutzbar. Auswahl und Video bleiben beim Verschieben der Trennlinien, Skalieren und Moduswechsel erhalten. |
| A2 | Ein früher, mittlerer und später Abschnitt starten vorwärts und rückwärts zuverlässig. Bei raschem Wechsel A–B–A läuft nur die letzte Anforderung weiter. |
| A3 | Die Probe und der Lernmodus zeigen dieselbe Schreibung einschließlich des ersten Strichs. Das fertige Zeichen bleibt sichtbar. Ein Folgezeichen oder dessen Aussprache kommt bei passend gesetzten Grenzen nicht hinzu. |
| A4 | Pause, Fortsetzen, Neustart, Wiederholung, Abbruch in der Schreibpause und alle angebotenen Geschwindigkeiten funktionieren mit dem Referenzvideo. |
| A5 | Eine neue Liste lässt sich mit und ohne Zeitpaare speichern, erneut öffnen, korrigieren und an einen anderen Ort speichern. Zeichen, Reihenfolge und Millisekunden bleiben erhalten. |
| A6 | Ungültige Eingaben, fehlende Medien, Schreibfehler und abgebrochene Wechsel verlieren keine bestehende Arbeit. |
| A7 | Eine vollständige Lerndatei gilt erst nach Sichtung aller im Video vorkommenden einfachen Akṣaras und Einzelprüfung ihrer Abschnitte als fertig. |

Die [technische Abnahme A1–A6](docs/M06.md) und die [inhaltliche Abnahme A7](docs/M07.md) sind abgeschlossen. Automatische Zeichenerkennung, Videoschnitt, Abspielen ganzer Lautreihen und ToyLisp-Integration bleiben spätere Erweiterungen.
