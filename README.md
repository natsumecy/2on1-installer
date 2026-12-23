# 2on1 Installer OpenPak

**Inoffizieller Fork** von [natsumecy/2on1-installer](https://github.com/natsumecy/2on1-installer):
2on1 UI mit den Icons von **OpenPak eShop** und **OpenPak Community** im HOME-Menü.
Kostenlos, MIT-Lizenz. Nicht verbunden mit natsumecy, OpenPak oder Nintendo. Nutzung auf eigene Gefahr.

> **Status: experimentell.** Die Icon-Umwandlung ist nur am PC mit Testdateien geprüft,
> noch nicht auf einer Konsole.

## Warum dieser Fork?

OpenPak tauscht die beiden Icons im Arbeitsspeicher aus, lässt aber Dateien in Ruhe, die auf der
SD-Karte ersetzt sind. 2on1 ersetzt das HOME-Menü, deshalb fehlten die Icons. Dieser Installer
zeichnet sie beim Installieren direkt in das neue HOME-Menü ein.

Er liest dafür `atmosphere/config/openpak/qlaunch_brand.bin` aus **deiner** OpenPak-Installation.
Im Repo liegen weder Code noch Grafiken von OpenPak.

## Voraussetzungen

- Switch mit Atmosphère, Firmware 22.5.0, 23.0.1, 23.5.0 oder 23.6.0
- [OpenPak](https://github.com/openpak/switch-patcher), auf **OpenPak** umgeschaltet

## Installation

1. Im OpenPak Switch Patcher **OpenPak** auswählen.
2. `2on1-installer.nro` nach `sdmc:/switch/2on1/` kopieren (siehe „Bauen“).
3. Im Homebrew-Menü starten, **2on1 UI installieren** wählen, **HOME-Menü** angehakt lassen.
4. Neu starten.

Schaltest du zurück auf Nintendo, installiere 2on1 erneut, sonst bleiben die OpenPak-Icons.

## Einschränkungen

- Die beiden Buttons nutzen die OpenPak-Farben (Türkis, Weiß, Dunkelblau) statt der 2on1-Farben.
- Die Shop-Animation wackelt wie gewohnt, füllt das Icon aber nicht aus.
- Die OpenPak-Benachrichtigung (Overlay) ist nicht angepasst.
- Fehlt die OpenPak-Datei oder passt das Format nicht, bleibt das normale 2on1-HOME-Menü.

## Wenn die Konsole nicht startet

SD-Karte am PC öffnen und den Ordner `atmosphere/contents/0100000000001000` löschen.
Vorher ein NAND-Backup machen und am besten nur im emuMMC testen.

## Bauen

GitHub Actions baut die NRO: Tab **Actions** → **NRO bauen** → Lauf öffnen → Artefakt
`2on1-installer-openpak` herunterladen. Bei Forks muss Actions dort einmal aktiviert werden.
Die Datenpakete holt der Build aus dem offiziellen Release v0.3.3.

## Original

Funktionsweise und alles Weitere: [README des Originals](https://github.com/natsumecy/2on1-installer#readme).
Autor von 2on1: natsumecy (siehe `LICENSE`). Enthaltene Bibliotheken: FreeType (FreeType License,
`source/third_party/freetype/FTL.TXT`; Portions of this software are copyright © 2026 The FreeType
Project), texture2ddecoder (MIT), stb_truetype (public domain), Pillow-Resampling (HPND).
