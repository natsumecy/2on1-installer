# 2on1 Installer

Homebrew app (NRO) that installs the basic build of 2on1 UI on the console, from the console's own system files.

Status: step 1, a read-only probe. It reads the system romfs and checks each file the basic build patches against its known stock SHA-1. The report goes to `sdmc:/2on1-probe.txt`.

Build: `DEVKITPRO=/opt/devkitpro make` (needs `switch-dev`).
Regenerate the target list: `python3 tools/gen_targets.py ../2on1-ui/twoonone/targets.json source/targets.h`.

This repository contains no Nintendo content; it only carries file paths and SHA-1 hashes.
