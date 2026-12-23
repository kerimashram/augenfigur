# Augen-Figur – Weihnachtsgeschenk für Erik

3D-gedruckte Figur mit lebendigem Gesicht: **ESP32-C3 Super Mini** + **rundes 0,71″-TFT
(GC9D01, 160×160)**. Die Augen blinzeln, schauen umher und wechseln auf Tastendruck die Stimmung.

## Stand

| Teil | Status |
|---|---|
| Firmware `firmware/augenfigur/` | kompiliert mit arduino-cli + esp32-Core 4.0.0; alle drei Display-Profile; Renderer am Host getestet (~0,3 ms/Frame auf dem Mac) |
| Augen-Vorschau `preview/` | 7 Stimmungen + Blinzel-Sequenz als PNG, für 160×160, 240×240 und 40×160 angesehen |
| Anleitung `web/index.html` | fertig, im Browser geprüft (Handy-taugliche Einzeldatei, 37 kB) |
| QR-Karte `web/karte.html` | fertig (A5, für die Geschenkbox) |
| Browser-Flashen `web/flash.html` | fertig (esp-web-tools 10.5.2 + `firmware/augenfigur_071.bin`, 4 MB merged) |
| Gehäuse `figur/` | `bezel.scad` mit den gemessenen Maßen (Ø 21,1 / 27,2 hoch / Bild Ø 20); STL gezeichnet und als manifold geprüft |
| Veröffentlichen | live: https://kerimashram.github.io/augenfigur/ (Repo kerimashram/augenfigur, Pages main/docs; QR dekodiert zur URL, Handy-Ansicht geprüft) |
| **Hardware-Test** | **offen** – Display/ESP32 lagen nicht vor, nichts geflasht |

## Welches Display? (drei Profile im Sketch)

Oben in `augenfigur.ino` eine Zeile einkommentieren:

| Schalter | Modul | Auflösung |
|---|---|---|
| `DISPLAY_GC9D01_071` (Standard) | 0,71″ rund, GC9D01 | 160×160, zwei Augen |
| `DISPLAY_GC9A01_240` | 1,28″ rund, GC9A01 | 240×240, zwei Augen |
| `DISPLAY_GC9D01_STRIP` | 0,99″ Streifen, GC9D01 | 40×160, ein Auge |

Zur Einordnung: „GC9001“ ist bei Wisevision/YingRuiDa das 0,99″-Streifenmodul; das runde
0,71″-Modul heißt GC9D01 (160×160), das runde 1,28″-Modul GC9A01 (240×240).
Die Augengröße rechnet sich aus der Auflösung (bei 160×160: Augen 42×58 px, Pupille 21 px).

## Struktur

```
firmware/augenfigur/   augenfigur.ino  Hauptprogramm (SPI, Display, Tasten, Serial)
                       augen.h         Augenlogik: Stimmungen, Blinzeln, Blick (keine Arduino-Abhängigkeit)
                       displays.h      Init-Folgen GC9D01 160x160 / GC9A01 240x240 / GC9D01 40x160
preview/               preview.cpp     Host-Test: rendert alle Stimmungen als PNG
                       augen_160.png   Vorschau 7 Stimmungen (0,71"-Display)
web/                   index.html      Anleitung (QR-Ziel)
                       karte.html      QR-Karte für die Geschenkbox (A5)
                       flash.html      Programm im Browser aufspielen (Chrome/Edge)
                       manifest.json   + firmware/augenfigur_071.bin (merged, Offset 0)
                       *.template.html Vorlagen mit {{QR_IMG}} / {{PAGE_URL}}
tools/build-page.py    baut index.html + karte.html, erzeugt QR (segno)
tools/deploy-github.sh baut + pusht nach GitHub Pages (braucht `gh auth login`)
figur/bezel.scad       Gehäuse (OpenSCAD), Maße: Ø 21,1 / 27,2 / Bild Ø 20; modT = 3,0 (nachmessen)
figur/bezel_body.stl   fertig gerechnet (Kopf)
figur/bezel_lid.stl    fertig gerechnet (Deckel)
```

## Verdrahtung

| Display (0,71″) | ESP32-C3 Super Mini |
|---|---|
| VCC | 3V3 |
| GND | GND |
| CLK (SCL) | GPIO6 |
| DIN (SDA) | GPIO7 |
| DC | GPIO4 |
| CS | GPIO10 |
| RST (RES) | GPIO3 |
| BL | GPIO5 |

BOOT-Taste (GPIO9): kurz = nächste Stimmung, lang = Zufalls-Stimmungen.
Nicht auf `-1` verlassen: die SPI-Pins sind alle vier explizit gesetzt, weil die
ESP32-C3-Standardpins (MISO 5, SS 7) sonst mit BL bzw. DIN kollidieren.

## Firmware bauen

```
cd firmware/augenfigur
arduino-cli compile --fqbn esp32:esp32:esp32c3 --board-options CDCOnBoot=cdc \
  --output-dir /tmp/build071 .
# -> 315.635 Bytes Flash (24 %), 15.564 Bytes RAM
# merged-Bin für Browser-Flashen: /tmp/build071/augenfigur.ino.merged.bin
cp /tmp/build071/augenfigur.ino.merged.bin ../../web/firmware/augenfigur_071.bin
```

## Augen am Mac ansehen (ohne Hardware)

```
cd preview && clang++ -O2 -std=c++17 -o /tmp/preview preview.cpp && /tmp/preview
```

## Seite + QR neu bauen

```
python3 tools/build-page.py https://<deine-url>/augenfigur/
```

## Veröffentlichen (GitHub Pages)

```
gh auth login          # einmalig: GitHub.com -> HTTPS -> Browser -> Code bestätigen
tools/deploy-github.sh augenfigur
```

Das Skript baut die Seite mit der richtigen URL, füllt `docs/`, legt das Repo an,
pusht und schaltet Pages auf `main / docs`. Ergebnis:
`https://<user>.github.io/augenfigur/` und `.../flash.html`.
SSH-Schlüssel für `kerimashram` funktioniert bereits – es fehlt nur der gh-Login
(der Token in `~/.hermes/.env` ist ungültig: 401).
