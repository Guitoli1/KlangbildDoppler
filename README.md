# Klangbild Doppler

Künstliche Doppelspur (ADT) für Gesang und Gitarre: eine bis drei Kopien mit Versatz, Schwankung und
Verstimmung – von der dezenten Band-Doppelung der 60er bis zum Chor aus einer einzigen Stimme.
Audio Unit für Logic Pro (außerdem VST3 und Standalone), gebaut mit [JUCE](https://juce.com).

![Klangbild Doppler](docs/screenshot.png)

## Bedienung

| Regler | Wirkung |
|---|---|
| **Modus** | *ADT* (Bandlauf, gleichmäßige Schwankung) · *Doppelspur* (menschliches Timing, kleine Tonhöhen- und Pegelunterschiede) · *Gruppe* (mehrere Sänger, größere Streuung) |
| **Kopien** | 1 – 3 |
| **Versatz** | Grundverzögerung 5 – 80 ms |
| **Schwankung** | wie stark Timing (und bei Doppelspur/Gruppe auch Tonhöhe und Pegel) wandern |
| **Verstimmung** | 0 – 25 Cent je Kopie (abwechselnd höher/tiefer) |
| **Breite** | Panorama der Kopien |
| **Ton** | Höhen der Kopien – dumpfer klingt nach Band, weiter hinten |
| **Kopien-Pegel** | −24 … +3 dB |
| **Original** | MITTE oder SEITLICH (Original links, Kopie rechts – wie zwei eingespielte Gitarren) |

Das Fenster zeigt das Stereobild: Original (gold) und Kopien (blau) nach Panorama und Verzögerung,
mit einer Spur ihrer Bewegung.

### Presets
Standard · ADT – Gesang der 60er · Doppelspur – Rhythmusgitarre · Doppelspur – Gesang breit ·
Gruppe – Chor aus einer Stimme · Nur Breite (Haas) · Solo-Gitarre – dick · Leicht – kaum hörbar · Background-Chor

### Messwerte
- Verstimmung 10 / 25 Cent: gemessen 10,0 / 25,0 Cent
- Pegel aller Presets gegenüber trocken: −0,5 … +0,9 dB
- AUS bitgenau, keine Latenz

## Installation in Logic Pro

```bash
curl -fsSL https://raw.githubusercontent.com/Guitoli1/KlangbildInstaller/main/install.sh | bash
```

## Selbst bauen

```bash
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
```
