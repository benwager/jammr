# Install

Jammr is built primarily for 640×480 `aarch64` Linux handhelds running [PortMaster](https://portmaster.games/) (**muOS**, **Knulli**, **ROCKNIX**, **ArkOS**), and also builds natively on macOS and Linux desktops.

## Installing on a handheld (PortMaster)

1. Download `jammr.zip` from Releases (or run `make port` to build `dist/jammr.zip` with Docker).
2. Copy `jammr.zip` into PortMaster's `autoinstall` folder on your SD card:
   - **muOS:** `MUOS/PortMaster/autoinstall/jammr.zip` *(make sure to open the **PortMaster** app on the device rather than muOS Archive Manager, which only installs `.muxzip` files)*
   - **Knulli / ROCKNIX / ArkOS:** `roms/ports/PortMaster/autoinstall/jammr.zip`
3. Launch the **PortMaster** app on the handheld. It unpacks Jammr automatically and removes the zip.
4. Launch **Jammr** from your **Ports** menu.

**Troubleshooting & button notes:**
- The **MENU** button uses your device's Guide / Function button by default. If your handheld uses a different button, you can remap it in PortMaster or in `jammr.gptk`.
- If Jammr fails to launch, check `ports/jammr/log.txt` on the SD card for error output.

### Where your files live on the SD card

| File / Folder | SD Card Path |
| --- | --- |
| Saved user cartridges | `ports/jammr/conf/jammr/jammr/carts.dat` |
| Exported `.wav` loops & `.cart` files | `ports/jammr/exports/` |

To load someone else's `.cart` file on your handheld, drop it into `ports/jammr/exports/` and press **R2** on the [Cartridge Deck](Pick-a-beat).

---

## Building on macOS or Linux

**macOS:**
```bash
brew install sdl2 sdl2_ttf
make run
```

**Linux (Debian / Ubuntu):**
```bash
sudo apt-get install build-essential pkg-config libsdl2-dev libsdl2-ttf-dev
make run
```

Press **F11** to toggle fullscreen. All controls can be played with the keyboard or clicked with a mouse. See [Buttons](Buttons) for the full key map.

### Where your files live on desktop

| Platform | Path |
| --- | --- |
| macOS saves | `~/Library/Application Support/jammr/jammr/carts.dat` |
| Linux saves | `~/.local/share/jammr/jammr/carts.dat` |
| Exported `.wav` & `.cart` files | `./exports/` inside the project folder (when launched from the repo) |

---

## Attract screen & Kiosk mode

![Attract screen](images/attract.png)

When Jammr first opens, press any button on the attract screen to start playing. If you're setting up a handheld for an event or demo table, building with `make KIOSK=1` (or `KIOSK=1 ./portmaster/build.sh`) returns to this screen automatically after 60 seconds of inactivity.

Back to [Start here](Start-here)
