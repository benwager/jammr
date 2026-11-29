# Contributing

Thanks for taking an interest. **Jammr - Pocket Jam Station** is a small C99 SDL2 instrument — keep changes focused and easy to review.

## Setup

**macOS (Homebrew, preferred):**

```bash
brew install sdl2 sdl2_ttf
make
make run
```

If Homebrew SDL is not found, the Makefile falls back to the optional frameworks in `third_party/`.

**Linux (Debian/Ubuntu):**

```bash
sudo apt-get install build-essential pkg-config libsdl2-dev libsdl2-ttf-dev
make
make run
```

## Before you open a PR

1. `make` — must compile clean with `-Wall -Wextra -Wstrict-prototypes -Wmissing-prototypes`
2. `make verify` (and `make SAN=1 verify` for AddressSanitizer + UBSan) — headless audio + UI self-test must report `ALL PASSED`
3. Keep the diff scoped — one concern per PR when you can
4. Match the existing style: C99, short file-top comments, public APIs in `*.h`, private details in `*_internal.h`

## Where to put code

| Kind of change | Likely home |
|----------------|-------------|
| Cartridge / pattern data | `src/audio_data.c` (core presets — no `VIBE_*` branches in the engine) |
| User cart bank / save | `src/cart_store.c`, `src/cart_store.h` |
| Cart Deck & Studio state | `src/app_cart.c`, `src/app_cart_seq.c`, `src/app_cart_params.c`, `src/app_cart_view.c` |
| Cart Deck & Studio UI | `src/viz_cart.c`, `src/viz_cart_tabs.c`, `src/cart_studio.h` |
| Synth voice | `src/audio_synth.c` |
| Looper audio behaviour | `src/audio_loop.c` |
| Timing / arp / drops | `src/audio_seq.c` |
| Mix / FX bus | `src/audio_mix.c` |
| Pad / performance API | `src/audio_control.c` |
| Backing band / ambient bed | `src/audio_band.c` |
| Bass tone / D-pad bass | `src/audio_bass.c` |
| A/B perform pads, D-pad chords | `src/audio_pads.c` |
| FX pads (horn/laser/siren) | `src/audio_fx_pads.c` |
| Audio types / Engine | `src/audio_engine.h` (not UI headers) |
| Verify assertions | `src/verify_audio.c` |
| Verify screenshots | `src/verify_screenshots.c` |
| Chassis / pads layout | `src/viz_surface.c`, `src/viz.h` |
| Play LCD | `src/viz_display.c` |
| Looper roll UI | `src/viz_loop.c` |
| Settings / clear screens | `src/viz_menu.c` |
| Button mapping | `src/input.c`, `portmaster/jammr.gptk` |
| Live play / holds | `src/app_instrument.c` |
| Mode / menu wiring | `src/app_settings.c` |
| Looper UI actions | `src/app_loop.c` |
| SDL bootstrap only | `src/main.c` |

See [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) for the full map.

## Commit messages

Prefer short imperative subjects:

- `fix: cancel drop when SELECT closes the looper`
- `feat: add Retroid note to PortMaster readme`
- `docs: clarify make verify`

## Handheld builds

```bash
make port    # needs Docker; stages dist/jammr.zip
```

Details: [portmaster/README.md](portmaster/README.md).
