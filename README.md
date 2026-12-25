# 2on1 Installer

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/cover-dark.png">
  <img alt="2on1 UI" src="docs/cover-light.png">
</picture>

> **Free and open source.** 2on1 UI and 2on1 Installer are free, and the only official source is
> GitHub ([2on1-ui](https://github.com/natsumecy/2on1-ui), [2on1-installer](https://github.com/natsumecy/2on1-installer/releases)).
> If you paid for them, or got them in a paid pack or subscription, you were scammed.
>
> 本项目完全免费、开源，唯一官方渠道是 GitHub。如果你是花钱买到的（包括付费整合包、付费订阅），说明你被骗了。

> Unofficial fan project, not affiliated with Nintendo. Use at your own risk.
> **Supports firmware 22.5.0, 23.0.1, 23.5.0 and 23.6.0**: the app checks every system file before it builds anything
> and shows "(untested)" next to other versions.

Homebrew app (NRO) that builds [2on1 UI](https://github.com/natsumecy/2on1-ui) on the console, from
the console's own system files, and installs it. It can also restore or delete backups and remove
2on1 UI. The interface follows the successor's System Settings style and the
console's light or dark theme.

**No system file is changed.** Everything 2on1 UI installs lives on the SD card (in
`atmosphere/contents`), and Atmosphère loads it at boot. Remove 2on1 UI and the console is stock
again.

> **Not related to NXThemes Installer.** 2on1 UI is an independent project. It has nothing to do
> with NXThemes Installer or any other theme tool, and it is not built on them. Because both replace
> the same files on the SD card, **do not mix them**: remove other themes before installing 2on1 UI, and
> remove 2on1 UI before applying a theme with another tool.
>
> 本项目与 NXThemes Installer 及其他主题工具无关，也不基于它们制作。两者会改写同一批系统文件，
> **请勿混用**：安装 2on1 UI 前先移除其他主题；要用其他工具装主题，请先移除 2on1 UI。

> **Scope: the interface only.** 2on1 UI changes how the system screens look, and nothing else. It
> does not touch online services, accounts, network settings or the eShop, and it will not add
> support for, integrate with or ship branding of any third-party online service or replacement
> network. Pull requests that do so will be closed; forks are welcome to do it under their own name.
>
> 2on1 UI 只改系统界面的外观，不涉及联网服务、账号、网络设置或 eShop，也不会支持、集成任何第三方联网服务或替代网络，
> 或加入它们的标志。此类 PR 会被关闭；如有需要，请以 fork 的名义自行发布。

Both system themes, light and dark, are fully supported.

## How it works

1. Derives this console's keys in memory (no `prod.keys` needed; a Lockpick_RCM `prod.keys` in
   `sdmc:/switch/` is the fallback), reads the system titles' NCAs and decrypts their RomFS.
2. Applies the bundled data pack (layout deltas and texture recipes, built by
   `tools/mkpack.py` from a PC build) to the stock files, checking every input and output SHA-1.
3. Backs up the files at the 2on1 paths, then installs the new ones into `atmosphere/contents`.
   A chosen screen other than HOME and the quick settings gets its other system files as well,
   copied unchanged (about 41 MB in all): Atmosphère can stop the console when a system screen that
   it only partly replaces closes and opens again within a second (e.g. motion games, or the user
   select screen when an account must be verified again). Backups leave the unchanged copies out.

You choose which screens to install (HOME Menu, lock screen, System Settings, user page, quick
settings, notifications, power menu, controllers, Album, keyboard, user select, other system
screens). Each screen's files carry all of 2on1's style changes for that screen, so styles are not
chosen one by one. Screens not chosen stay (or go back to) stock.

Everything it keeps on the SD card is in one folder, `sdmc:/switch/2on1/` (backups, settings and an
install marker). Versions up to 0.2.1 used `sdmc:/2on1/`; newer versions move it there on start-up.
Deleting the last backup after removing 2on1 UI removes that folder too.

## Install

1. A Switch running Atmosphère (firmware 22.5.0, 23.0.1, 23.5.0 or 23.6.0).
2. Copy `2on1-installer.nro` from the [latest release](https://github.com/natsumecy/2on1-installer/releases)
   to `sdmc:/switch/` (or `sdmc:/switch/2on1/`) and open it from the Homebrew Menu.
3. Choose **Install 2on1 UI**, pick the screens, install, and restart when asked.

To go back, use **Remove 2on1** (or restore a backup) and restart. The app speaks English, 简体中文,
日本語, Deutsch and Français (the console's language, or press − to choose).

## Build

- `DEVKITPRO=/opt/devkitpro make` (needs `switch-dev`).
- The app embeds one data pack per supported system version, compressed: `romfs/basic-<version>.pack.z`
  (e.g. `basic-22.5.0.pack.z`, `basic-23.0.1.pack.z`) is used on that version, `romfs/basic.pack.z` (23.5.0; 23.6.0 has the same system files) otherwise.
- The data packs are not in this repository (they are derived from console files); build one with
  `python3 tools/mkpack.py <2on1-ui> <stock romfs> <basic build> packs/basic.pack --full <full build>`,
  then `python3 tools/zpack.py packs/basic.pack romfs/basic.pack.z`. A pack's deltas carry only
  bytes not found in the stock files, and textures derived from stock ones are recipes run on the
  console, so the packs (and the NRO that embeds them) hold no Nintendo content.
- The version is `APP_VERSION` in the Makefile (hbmenu and the app); run `make clean` after
  changing it.
- Host tests: `make -C tests` targets (`host_pipeline`, `host_pack`, `host_tex`, `host_install`),
  `tests/test_install.sh`, `tests/test_whole.sh`, `tests/pilimg_check.py` and `tests/ns2art_check.py` (C against Pillow /
  2on1-ui); UI previews: `build-host/host_ui <font.ttf> <out dir>`.

Pillow's resampling (`source/core/pilimg.c`) is re-implemented from Pillow 13's libImaging (HPND
licence); the ASTC decoder in `source/third_party/astc` is from texture2ddecoder (MIT). Portions of
this software are copyright © 2026 The FreeType Project (www.freetype.org), all rights reserved:
FreeType 2.14.3 under the FreeType License (`source/third_party/freetype/FTL.TXT`), the same
version Pillow uses, so the output matches a PC build.

Thanks to 761699368 (moderator, tekqart forum) and haydn213 for their help with testing.
The German and French translations were inspired by [tiderunner](https://github.com/tiderunner).

This repository contains no Nintendo content: code, file paths and SHA-1 hashes only. Text is drawn
with [stb_truetype](https://github.com/nothings/stb) (public domain) from the console's own font.
MIT licence. Author: natsumecy. Cover: `tools/make_cover.py` (Archivo, SIL OFL); icon: `tools/icon.py`.
