<div align="center">

# Julve CFW

**Custom Firmware for Flipper Zero based on [Momentum Firmware](https://github.com/Next-Flip/Momentum-Firmware)**

[![Build Status](https://img.shields.io/github/actions/workflow/status/DonJulve/Julve-Firmware/build.yml?branch=dev&label=Build)](https://github.com/DonJulve/Julve-Firmware/actions)
[![Latest Release](https://img.shields.io/github/v/release/DonJulve/Julve-Firmware?label=Release)](https://github.com/DonJulve/Julve-Firmware/releases/latest)
[![License: GPL v3](https://img.shields.io/badge/License-GPLv3-blue.svg)](LICENSE)

**Language:** **English** | [Español](ReadMe.es.md) | [Download](https://github.com/DonJulve/Julve-Firmware/releases/latest)

</div>

---

**Julve CFW** is a custom firmware for **Flipper Zero** built on top of **[Momentum Firmware](https://github.com/Next-Flip/Momentum-Firmware)** (and based on Official Flipper Zero Firmware & Unleashed). It adds console/arcade-oriented features, custom NES-inspired visuals, full independent profiles, and on-device system utilities.

---

### Features & Improvements

#### Custom UI, Animations & Statusbar
- **`Julve` Menu Style (NES Cartridges):** inverted HUD top bar (active mode, clock, battery `%`), NES-styled center cartridge frame with left grip ridges, recessed label, insertion arrow and pin connector, plus side mini-cartridges `<` `>`.
- **`Julve Classic` Menu Style:** classic layout adapted for Julve CFW.
- **`Julve` Battery Icon:** 5-level vertical bar battery meter with percentage and inverted charging indicator.
- **Statusbar Mode Badge:** compact indicator (`A` = Arcade, `G` = Games Only, `K` = Kid Mode).
- **Boot Chime & LED:** short retro chiptune jingle and LED flash on normal boot (automatically respects *Stealth Mode*).
- **Idle Screensaver:** minimalist dark clock with date, battery `%`, and subtle pixel shift (`OFF`, `30s`, `60s`, `2m`, `5m`); wakes immediately on any button press.

#### Full Independent Profiles (`Normal` / `Arcade`)
- **Designed to blend in:** **Arcade Mode** is specifically designed so your Flipper Zero **passes off as a retro mini handheld console** in public or around others — hiding RF/pentesting tools behind a games-only NES cartridge interface while keeping all your regular configurations untouched in your **Normal** profile.
- Switch in 1 click from **Julve CFW Settings -> CFW Profile**.
- Each profile saves and restores its own independent configuration under `/ext/julve_profiles/` (UI settings, menu style, speaker volume, brightness, vibration, LEDs, Desktop settings, keybinds, power settings, RGB backlight, and Mainmenu items).

#### Console / Games Menu Enhancements
- **True `A -> Z` alphabetical order** (`ARRAY_DEF`) with recursive subfolder scanning up to 3 levels deep inside `/ext/apps/Games/`.
- **On-device Games Manager (`Interface -> Mainmenu`):**
  - **Add Game** storing relative paths and preventing duplicates.
  - **Rename Game** (`path|Name` syntax in `games_menu.txt`; leave empty to revert to default).
  - **Toggle Favorite `[*]`** to highlight favorite titles.
  - **Confirmation dialogs (`DialogEx`)** before running **Add All Games (A-Z)** or **Delete All Games**.
  - Automatic recursive `A -> Z` generation if `games_menu.txt` does not exist.
- **Quick D-Pad Shortcuts:** opens on the first game by default (without auto-loading the last game):
  - **Up Arrow:** selects a random game without launching it.
  - **Down Arrow:** jumps to the last played game (`.last_game.txt`) without launching it.
- **Arcade Play Timer:** configurable play-time limit (`OFF`, `5m`, `10m`, `15m`, `30m`, `60m`) for external apps/games; alerts with vibration/LED, closes the app cleanly, and displays `Play Time Over!`.

#### Security, Telemetry & Backup
- **Kid / Guest Mode with mandatory PIN:** forces the games-only menu, locks Archive, Settings, and non-game apps outside `/ext/apps/Games/`, and protects `Julve CFW Settings` with the device PIN. If no PIN is set yet when enabling Kid Mode, it prompts you to create a 4-10 D-Pad PIN on the spot.
- **System Pulse (`Misc -> System Pulse`):** live telemetry refreshed every second (battery `%`, voltage, current `mA`, temperature `°C`, free/total RAM heap, free SD MB, uptime, and active mode).
- **CFW Backup / Restore (`Misc -> CFW Backup / Restore`):** full backup and restore to `/ext/julve_backup/`, covering active configuration files, `games_menu.txt`, `favorites.txt`, Sub-GHz user files, and both `normal` and `arcade` profile snapshots.

---

### Installation

1. **With qFlipper (recommended):**
   - Download the latest `.tgz` package (`flipper-z-f7-update-*.tgz`) from [Releases](https://github.com/DonJulve/Julve-Firmware/releases/latest) (or GitHub Actions artifacts).
   - Open **qFlipper** and connect your Flipper Zero over USB.
   - Click **Install from file**, select the `.tgz` file, and wait for the update to complete.

2. **From SD Card (`.zip`):**
   - Extract `flipper-z-f7-update-*.zip` into `SD/update/`.
   - On Flipper, open the file browser (`Down`), navigate to `update/<folder>`, and run **`Update`**.

---

### Build from Source

Requirements: `git`, `python3`, and standard build dependencies (`fbt` automatically downloads its own toolchain).

```bash
# 1. Clone the repository INCLUDING submodules
git clone --recursive --jobs 8 https://github.com/DonJulve/Julve-Firmware.git
cd Julve-Firmware

# 2. Build the update package (.tgz in dist/)
./fbt updater_package

# Or flash directly via USB (with qFlipper closed)
./fbt flash_usb_full

# Or build and launch a single app (e.g. Julve CFW Settings)
./fbt launch APPSRC=julve_app
```

*(If you cloned without `--recursive`, run `git submodule update --init --recursive` first).*

---

### Credits & License

- Built on **[Momentum Firmware](https://github.com/Next-Flip/Momentum-Firmware)** by Next-Flip.
- Based on **[Flipper Zero Official Firmware](https://github.com/flipperdevices/flipperzero-firmware)** and **[Unleashed Firmware](https://github.com/DarkFlippers/unleashed-firmware)**.
- Licensed under **GNU General Public License v3.0 (GPLv3)** — see [LICENSE](LICENSE).
