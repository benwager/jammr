# Install

Jammr is at home on a small Linux handheld. It also runs on a Mac or a Linux computer.

## On a handheld

You need [PortMaster](https://portmaster.games/) on an `aarch64` device. That includes muOS, Knulli, ROCKNIX, and ArkOS.

1. Download `jammr.zip` from Releases.
2. Copy it into PortMaster's `autoinstall` folder on the SD card.
   - **muOS:** `MUOS/PortMaster/autoinstall/jammr.zip`
   - **Knulli, ROCKNIX, ArkOS:** `roms/ports/PortMaster/autoinstall/jammr.zip`
3. Open the **PortMaster** app on the device. It unpacks Jammr and removes the zip.
4. Open **Jammr** from **Ports**.

On muOS, use the PortMaster app. The Archive Manager installs a different kind of zip.

The **Menu** button is Guide on most pads. If it does nothing, remap it in PortMaster.

If Jammr does not start, read `jammr/log.txt` on the SD card.

### Your files on the SD card

| | |
| --- | --- |
| Beats you made | `ports/jammr/conf/jammr/jammr/carts.dat` |
| Wavs and `.cart` files | `ports/jammr/exports/` |

Put a shared `.cart` in `exports`, then press **R2** on the [beat list](Pick-a-beat).

## On a Mac

```bash
brew install sdl2 sdl2_ttf
make run
```

## On Linux

```bash
sudo apt-get install build-essential pkg-config libsdl2-dev libsdl2-ttf-dev
make run
```

**F11** is fullscreen. Click anything drawn on screen. The keyboard map is on [Buttons](Buttons).

### Your files on a computer

Beats save on their own.

| | |
| --- | --- |
| Mac | `~/Library/Application Support/jammr/jammr/carts.dat` |
| Linux | `~/.local/share/jammr/jammr/carts.dat` |
| Exported wavs and `.cart` files | An `exports` folder next to Jammr, when you start it from the project folder |

## If the screen is waiting

![The waiting screen. It says JAMMR, PRESS ANY BUTTON, and names the beat you are about to hear.](images/attract.png)

Press anything. Some builds show this after the handheld has been left alone, and then return to a fresh beat.

Back to [Start here](Start-here).
