# Jammr - Pocket Jam Station — PortMaster packaging

Cross-builds an `aarch64` Linux binary and stages a PortMaster-ready folder.

## Build

Needs Docker (Apple Silicon builds ARM64 natively):

```bash
# from repo root (owner build — session stays open until quit)
make port

# or unattended kiosk build (60s idle reset to attract screen):
KIOSK=1 ./portmaster/build.sh
```

This compiles `jammr` for aarch64 Linux inside Debian bullseye (glibc 2.31 keeps compatibility with older handheld firmware), bundles SDL2_ttf and its font libraries into `libs/`, and stages everything in `dist/`. The device's own SDL2 is used for video, audio and input.

User cartridges persist to `ports/jammr/conf/jammr/jammr/carts.dat`, and exported 4-bar `.wav` loops / `.cart` share files live in `ports/jammr/exports/`.

## Install on the SD card

PortMaster must already be installed on the handheld.

### Option 1: PortMaster Auto-Install (recommended)

Copy `dist/jammr.zip` into PortMaster's `autoinstall` folder on your SD card, then open the **PortMaster** app on the handheld (it installs and removes the zip automatically):

- **muOS**: `<SD>/MUOS/PortMaster/autoinstall/jammr.zip` (or `<SD>/ports/autoinstall/jammr.zip`) — *note: open the PortMaster app rather than muOS Archive Manager, which only installs `.muxzip` archives*
- **Knulli / ROCKNIX / ArkOS**: `<SD>/roms/ports/PortMaster/autoinstall/jammr.zip` (or `<SD>/roms/ports/autoinstall/jammr.zip`)

### Option 2: Manual copy

```
dist/Jammr.sh   ->  <SD>/ROMS/Ports/Jammr.sh      (where your other port launchers live)
dist/jammr/     ->  <SD>/ports/jammr/             (muOS; on Knulli/ROCKNIX put it next to Jammr.sh in roms/ports/)
```

`Jammr.sh` searches `/$directory/ports/jammr`, then a `jammr/` folder beside itself, then `/ports`, `/mnt/mmc/ports`, `/mnt/sdcard/ports`. Launch **Jammr** from the Ports menu.

If it doesn't start, check `jammr/log.txt` on the SD card.

## Other handhelds

Any PortMaster `aarch64` device with a full gamepad layout can run the same package. Things to check on first boot:

- **Menu** — mapped to Guide; remap in PortMaster / `jammr.gptk` if your device uses a different button
- **L2 / R2** — used as hold controls (build, filter, tape stop)
- **D-pad diagonals** — eight melody notes; stick-only fallbacks are four-way
- **Display** — UI is logical 640×480; wider panels letterbox

## Controls helper

`jammr.gptk` is for gptokeyb. SELECT is the hotkey; hotkey overrides avoid the default Esc quit chord.
