# 2on1 Installer

![2on1 UI](docs/cover.png)

Homebrew app (NRO) that builds the basic version of [2on1 UI](https://github.com/natsumecy/2on1-ui)
on the console, from the console's own system files, and installs it. It can also restore or delete
backups and remove 2on1 UI. The interface follows the successor's System Settings style and the
console's light or dark theme.

> **Not related to NXThemes Installer.** 2on1 UI is an independent project. It has nothing to do
> with NXThemes Installer or any other theme tool, and it is not built on them. Because both write
> the same system files, **do not mix them**: remove other themes before installing 2on1 UI, and
> remove 2on1 UI before applying a theme with another tool.
>
> 本项目与 NXThemes Installer 及其他主题工具无关，也不基于它们制作。两者会改写同一批系统文件，
> **请勿混用**：安装 2on1 UI 前先移除其他主题；要用其他工具装主题，请先移除 2on1 UI。

Both system themes, light and dark, are fully supported.

## How it works

1. Derives this console's keys in memory (no `prod.keys` needed; a Lockpick_RCM `prod.keys` in
   `sdmc:/switch/` is the fallback), reads the system titles' NCAs and decrypts their RomFS.
2. Applies the bundled data pack (`romfs/basic.pack`: layout deltas and texture recipes, built by
   `tools/mkpack.py` from a PC build) to the stock files, checking every input and output SHA-1.
3. Backs up the files at the 2on1 paths, then installs the new ones into `atmosphere/contents`.

Everything it keeps on the SD card is in one folder, `sdmc:/2on1/` (backups and an install marker).
Deleting the last backup after removing 2on1 UI removes that folder too.

## Full version (planned)

The full version also needs four files from **your own** successor console's system titles. They
are Nintendo's files: this app and this repository never include them. Put them, unchanged (still
`.zs` compressed, about 2.3 MB), flat in `sdmc:/2on1/ns2/`:

| Title | Program | File (in its RomFS) | Used for |
| --- | --- | --- | --- |
| `0400000000001000` | System (HOME) | `Font2/Font.Nin_Ounce_NVN2.bfarc.zs` | clock / battery digits |
| `0400000000001000` | System (HOME) | `UI/Layout2Archive/Boot.SystemApplet.500.Nin_Ounce_NVN2.blarc.zs` | navigation and game card icons |
| `0400000000001000` | System (HOME) | `Sound/Resource/Static.SystemApplet.500.bars.zs` | HOME / My Page sounds |
| `040000000000100C` | Overlay | `Sound/Resource/Static.OverlayApplet.500.bars.zs` | notification / quick settings sounds |

The app checks what it needs inside them (not only their hashes, so other successor versions can
work) and says which file is missing.

## Build

- `DEVKITPRO=/opt/devkitpro make` (needs `switch-dev`).
- The data pack is not in this repository (it is derived from console files); build it with
  `python3 tools/mkpack.py <2on1-ui> <stock romfs> <basic build> romfs/basic.pack`.
- Host tests: `make -C tests` targets (`host_pipeline`, `host_pack`, `host_tex`, `host_install`),
  `tests/test_install.sh`; UI previews: `build-host/host_ui <font.ttf> <out dir>`.

This repository contains no Nintendo content: code, file paths and SHA-1 hashes only. Text is drawn
with [stb_truetype](https://github.com/nothings/stb) (public domain) from the console's own font.
MIT licence. Author: natsumecy. Cover / icon: `tools/make_cover.py` (Archivo, SIL OFL).
