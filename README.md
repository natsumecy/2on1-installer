<p align="center">
  <img src="docs/cover-openpak.png" alt="2on1 UI mit OpenPak">
</p>

<p align="center">
  <img src="icon.jpg" width="72" alt="2on1">
  &nbsp;&nbsp;<b>+</b>&nbsp;&nbsp;
  <img src="https://raw.githubusercontent.com/openpak/.github/main/profile/brand/openpak-icon-512.png" width="72" alt="OpenPak">
</p>

<p align="center">
  <a href="https://github.com/tiderunner/2on1-installer-OpenPak/releases"><b>Download</b></a> ·
  <a href="RELEASE_NOTES.md">Release Notes</a> ·
  <a href="https://github.com/tiderunner/2on1-installer-OpenPak/issues">Fehler melden</a>
</p>

# 2on1 Installer OpenPak

Homebrew-App, die [2on1 UI](https://github.com/natsumecy/2on1-ui) direkt auf der Switch baut und
installiert, mit **OpenPak eShop** und **OpenPak Community** im HOME-Menü.

> **Inoffizieller Fork** von [natsumecy/2on1-installer](https://github.com/natsumecy/2on1-installer).
> Kostenlos und quelloffen. Nicht verbunden mit natsumecy, OpenPak oder Nintendo. Nutzung auf eigene Gefahr.

## Vorher / Nachher

**Vorher:** OpenPak-Symbole in den 2on1-Farben (Foto)

<img src="docs/vorher.png" width="600" alt="Vorher: roter Community-Button und rötlicher eShop">

**Nachher:** OpenPak-Farben (am PC berechnete Vorschau, kein Foto)

<img src="docs/nachher-vorschau.png" width="320" alt="Nachher: eShop in Türkis, Community auf dunkelblauem Kreis">

## Voraussetzungen

- Switch mit Atmosphère, Firmware **22.5.0, 23.0.1, 23.5.0 oder 23.6.0**
- [OpenPak Switch Patcher](https://github.com/openpak/switch-patcher), auf **OpenPak** umgeschaltet

## Installation

1. Im OpenPak Switch Patcher **OpenPak** auswählen.
2. `2on1-installer.nro` aus den [Releases](https://github.com/tiderunner/2on1-installer-OpenPak/releases)
   nach `sdmc:/switch/2on1/` kopieren.
3. Im Homebrew-Menü starten, **2on1 UI installieren** wählen und **HOME-Menü** angehakt lassen.
4. Neu starten.

Zum Entfernen in der App **2on1 entfernen** wählen und neu starten.

## So funktioniert es

- Die App baut 2on1 UI aus den Systemdateien deiner Konsole. Die Systemdateien selbst bleiben
  unverändert, alles landet auf der SD-Karte in `atmosphere/contents`.
- Vor jeder Installation legt sie ein Backup der ersetzten Dateien in `sdmc:/switch/2on1/` an.
- Die OpenPak-Symbole liest sie aus `atmosphere/config/openpak/qlaunch_brand.bin`, also aus deiner
  eigenen OpenPak-Installation. Im Repo liegen weder Code noch Grafikdateien von OpenPak.

## Gut zu wissen

- **Experimentell.** Vorher ein NAND-Backup machen, am besten im emuMMC testen.
- Nicht mit NXThemes Installer oder anderen Themes mischen.
- Die OpenPak-Benachrichtigung (Overlay) ist nicht angepasst.
- Zurück auf Nintendo? 2on1 neu installieren, sonst bleiben die OpenPak-Symbole.
- **Konsole startet nicht?** Auf der SD-Karte den Ordner `atmosphere/contents/0100000000001000` löschen.

## Bauen

GitHub Actions baut die NRO bei jedem Push: [Actions](https://github.com/tiderunner/2on1-installer-OpenPak/actions)
→ letzten Lauf öffnen → Artefakt `2on1-installer-openpak`. Die Datenpakete holt der Build aus dem
offiziellen Release v0.3.3 des Originals.

## Credits und Lizenz

- **2on1 UI und Installer:** [natsumecy](https://github.com/natsumecy), MIT-Lizenz (siehe [LICENSE](LICENSE))
- **OpenPak:** [OpenPak-Projekt](https://github.com/openpak). Name und Logo gehören dem Projekt.
- Dank des Originals an 761699368 (tekqart) und haydn213 fürs Testen.
- Bibliotheken: FreeType (Portions of this software are copyright © 2026 The FreeType Project,
  [Lizenz](source/third_party/freetype/FTL.TXT)), texture2ddecoder (MIT),
  stb_truetype (public domain), Pillow-Resampling (HPND)
