# Klangbild Anschlag

Transient-Designer: macht den Anschlag knackiger oder weicher und den Ausklang länger oder kürzer –
pegelunabhängig, ohne Schwelle. Für Drums, Akustikgitarre, Bass und alles mit Attacke.
Audio Unit für Logic Pro (außerdem VST3 und Standalone), gebaut mit [JUCE](https://juce.com).

![Klangbild Anschlag](docs/screenshot.png)

## Bedienung

| Regler | Wirkung |
|---|---|
| **Anschlag** | ±100 % – betont oder entschärft die ersten Millisekunden jedes Tons/Schlags (bis etwa ±10 dB) |
| **Ausklang** | ±100 % – verlängert (mehr Raum, mehr Sustain) oder kürzt (trockener) das Nachklingen |
| **Zeit** | kurz ↔ lang: verschiebt alle Hüllkurven gemeinsam (0,5× … 2×) |
| **Mix** | trocken ↔ bearbeitet (Parallel-Betrieb) |
| **Ausgang** | ±12 dB |
| **Begrenzer** | weicher Begrenzer ab −1 dBFS, fängt zusätzliche Spitzen ab |

Die Anzeige zeigt die letzten Sekunden: grau den Eingangspegel, bernstein „lauter“, blau „leiser“.

### Presets
Standard · Snare – knackiger · Kick – mehr Punch · Drums – trockener · Drums – mehr Raum ·
Overheads – Becken entschärfen · Akustikgitarre – Anschlag vorn · Bass – weicher, runder · Parallel – Punch dazu

Eigene Einstellungen über die Leiste **Meine Presets** oben im Fenster.

### Messwerte (48 kHz, Drum-Loop)
- Anschlag ±100 %: etwa ±10 dB in den ersten 15 ms
- Ausklang ±100 %: etwa ±10 dB im Nachklang
- Neutralstellung: bitgenau unverändert
- Keine Latenz

## Installation in Logic Pro

Am einfachsten über den [Klangbild-Installer](https://github.com/Guitoli1/KlangbildInstaller):

```bash
curl -fsSL https://raw.githubusercontent.com/Guitoli1/KlangbildInstaller/main/install.sh | bash
```

## Selbst bauen

```bash
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
```
