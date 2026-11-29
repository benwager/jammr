# Architecture

**Jammr - Pocket Jam Station** is a single-process C99 app: one SDL window, one audio callback path, and a frame loop that pushes controller state into the synth and draws a fixed **640×480** UI.

```
┌─────────────────┐   Performance / pads    ┌──────────────────┐
│  main.c         │ ───────────────────────► │ audio_mix.c      │
│  app_frame_…    │ ◄─────────────────────── │ audio_control.c  │
│  (app_*.c)      │      VizSnapshot         │ (+ audio_*.c)    │
└────────┬────────┘                          └──────────────────┘
         │ draw
         ▼
┌──────────────────┐
│ viz (chassis +   │
│ LCD + hit tests) │
└──────────────────┘
```

## Source map

| Area | Files | Role |
|------|--------|------|
| Bootstrap | `main.c`, `app_bootstrap.h` | SDL window, event loop, calls `app_frame_update` |
| App logic | `app.c`, `app_*.c`, `app_internal.h` | Modes, menus, looper UI, live play, assets |
| Shared types | `common.h` | Screen size, `clampf`, enums (`LoopTrackId`, `MenuItem`, `MusicKey`), `AppState`, `Performance` |
| Input | `input.c`, `input.h` | Keyboard, mouse/wheel, GameController, stick/trigger helpers |
| Audio API | `audio.h` | Only surface the UI should call |
| Audio guts | `audio_*.c`, layered `audio_*.h` | Device, mix, control, band, drums, synths, seq, loop |
| UI | `viz.h`, `viz*.c`, `viz_internal.h` | Fonts, chassis, LCD, mouse hit-testing |
| QA | `verify*.c`, `verify.h` | `--verify <dir>` headless audio + BMP screenshots |

Each `.c` file starts with a one-line purpose comment. Prefer extending those modules over growing `main.c` further.

## AppState / Engine / VizSnapshot (sync contract)

Three structures describe the same session from different angles. Getting this wrong is the most common contributor bug.

| Structure | Owner | Purpose |
|-----------|--------|---------|
| **`AppState`** | App / UI (`common.h`) | What the player sees and menus edit: cartridge, key, modes, looper UI flags, toasts, coach |
| **`Engine` (`g`)** | Audio (`audio_engine.h`) | Real-time voice graph, clock, loop buffers, FX. Touched only under `lock_audio` / from the mix callback |
| **`VizSnapshot`** | Filled by `audio_sample_viz` each frame | Read-only view for drawing (scope, loop grid, LEDs, drop countdown) |

**Rules**

1. UI never writes `Engine` fields directly. Call `audio_set_*`, `audio_pad`, `send_performance`, `set_cartridge`.
2. Prefer helpers that update **both** sides when a field lives in `AppState` and drives audio:
   - Production: `set_cartridge`, `send_performance`, `app_change_*`
   - Tests: `verify_set_backing`, `verify_set_key`, `verify_set_pad_mode`, `verify_set_dpad_mode`, `verify_set_loop_rec`
3. Drawing code reads `app->viz` (a `VizSnapshot`), not `Engine`.
4. `--verify` is a second client of app + audio. It does **not** run `app_frame_update`; it must keep AppState and Engine aligned itself (use the `verify_set_*` helpers).

```
  menu / pads / D-pad
         │
         ▼
    AppState  ──audio_set_* / send_performance──►  Engine g
         ▲                                            │
         │         audio_sample_viz                   │
         └──────────── VizSnapshot ◄──────────────────┘
                           │
                        viz_draw
```

## App modules

| File | Responsibility |
|------|----------------|
| `app.c` | `show_toast`, `set_cart`, `set_cartridge`, `send_performance` |
| `app_assets.c` | Locate `assets/` next to the binary or cwd |
| `app_settings.c` | Mode cycles, session tempo/volume/looper options, scrollable settings menu, quit |
| `app_loop.c` | Arm/lock/clear/undo looper UI helpers (including independent `ARP` lane) |
| `app_instrument.c` | Holds/taps, shoulders, pads, `KIOSK` sleep/wake, coach, `app_frame_update` |
| `app_cart.c` | Cartridge Deck browser, Studio undo/shortcuts, 4×10 rename modal, session lifecycle |
| `app_cart_view.c` | Read-only Studio view-model queries and parameter formatters |
| `app_cart_seq.c` | Studio Beat 6×16 multi-bar sequencer, pattern tools, and Harmony tab |
| `app_cart_params.c` | Studio Synth, Drums, and Stem Mix controllers |

`app_internal.h` is private to the app modules (`app_cart_internal.h` is private to `app_cart*.c`, and `cart_studio.h` holds layout constants and read-only view queries shared with `viz_cart*.c`). `main.c` only includes `app_bootstrap.h`.

## Audio modules

| File | Responsibility |
|------|----------------|
| `audio.c` | `Engine g`, device open/close, `audio_sample_viz`, offline render |
| `audio_mix.c` | Master stereo mix, stem solo/levels, post-fader stem meters, SDL audio callback |
| `audio_control.c` | Public setters, performance routing, Studio preview voices, pad-mode dispatch |
| `audio_band.c` | Automated backing: chord/strum/chop voices, bass triggers, ambient bed |
| `audio_bass.c` | Shared bass tone (with per-step wobble overrides) + player D-pad bass |
| `audio_pads.c` | Perform A/B pads (stab, 808) and D-pad chords |
| `audio_fx_pads.c` | FX pad note-on + horn / laser / siren voices |
| `audio_data.c` | Core cartridge tables (patterns + behaviour knobs), scales, UI names |
| `cart_store.c` | User cart bank, audio-safe `UserViewBufs` snapshots, atomic `carts.dat` v6 load/save, `.cart` & `.wav` I/O |
| `audio_drums.c` | Drum voices + drum-kit pad hits |
| `audio_loop.c` | 2 / 4 / 8-bar overdub (`LEAD`, `ARP`, `BASS`, `CHORDS` + drums/pads), bar-synced count-in, undo, clear-by-part |
| `audio_seq.c` | Swung clock, song form, configurable/random turnarounds, bar-locked arp + polyphonic looper playback, drops |
| `audio_synth.c` | The thirteen lead synth engines |

**Cartridge as source of truth.** Track flavour (kit character, turnaround fill mode/interval, stem mix gains, chord strum feel, per-step bass wobble & chord articulations, soft drop, vinyl macro, etc.) belongs on `Cartridge` (`CARTS[]` in `audio_data.c` and `UserCart` in `cart_store.h`). The mix/seq/drums/band code reads those fields via `cart_active()` — it never switches on `Vibe` / `VIBE_*` for sound design. `pulse_beats > 0` enables the breathing ambient pad bed while drum synthesis remains independently controlled by the cartridge's kit fields.

**Core vs user carts & thread safety.** The 16 ROM presets in `CARTS[]` are immutable. `cart_store.c` holds up to 24 user slots persisted to `carts.dat` (`v6`, with automatic migration from `v2`–`v5`) under `SDL_GetPrefPath` (fallback `userdata/carts.dat`). To prevent UI string edits from racing `pat_at()` on the real-time audio thread, `rebuild_user_view()` copies pattern and name strings into dedicated `UserViewBufs` under `lock_audio()`. Settings → **CART EDIT** swaps the entire 640×480 UI into the **Cart Deck** and 5-tab **Cart Studio** (`1 BEAT`, `2 HARMONY`, `3 SYNTH`, `4 DRUMS`, `5 MIX`).

### Layered audio headers

| Header | Contents |
|--------|----------|
| `audio_dsp.h` | Inline DSP helpers (`wrap1`, `midi_to_hz`, `fast_tanh`, PolyBLEP oscillators, SVF) |
| `audio_engine.h` | Cartridge X-macros, voices (`lead`, `seq`, `seq_arp`, `chords`, `stab`, `bass`), `Engine`, table externs |
| `audio_modules.h` | Cross-file function prototypes inside the audio folder |
| `audio_internal.h` | Umbrella that includes the above (what most `audio_*.c` use) |
| `cart_store.h` | `UserCart` layout and internal catalog/store declarations |

Prefer the narrow header when a new file only needs DSP or types. Keep new shared audio types in `audio_engine.h` unless the UI needs them — then promote carefully into `common.h` / `audio.h`.

## Viz modules

| File | Responsibility |
|------|----------------|
| `viz.c` | Fonts, text (`text`, `text_vcenter`), frame orchestration, hit-test helpers |
| `viz_surface.c` | Symmetrical Play Mode chassis, 8-way D-pad ring, shoulders bay, diamond face pads |
| `viz_lcd.c` | Shared LCD bezel chrome |
| `viz_display.c` | Play-mode LCD (scope, phrase/turnaround bar ticks, meters, overlays) |
| `viz_loop.c` | Compact 5-lane loop strip + expanded 10-lane multi-track roll |
| `viz_menu.c` | Settings / clear-loop screens + hit tests |
| `viz_cart.c` | Full-screen Cartridge Deck, 4×10 rename modal, and Studio frame shell |
| `viz_cart_tabs.c` | Studio workspace renderers (`Beat`, `Harmony`, `Synth`, `Drums`, `Mix`) |
| `viz_attract.c` | Attract / idle LCD |

## Verify modules

| File | Responsibility |
|------|----------------|
| `verify.c` | Entry: runs audio checks then screenshot gallery |
| `verify_harness.c` | Offline render helpers + `verify_set_*` sync |
| `verify_audio.c` | Silent assertions (rms, flags, looper behaviour) |
| `verify_screenshots.c` | BMP gallery for visual regression |

## Frame flow

1. Poll SDL events → `input_update`
2. `app_frame_update` — holds/taps, modes, menus, performance, coach, viz sample
3. `viz_update` → `viz_draw` → present
4. In `KIOSK=1` builds only, a 60-second idle timeout returns to the attract screen and resets session state (default owner builds stay in session until quit)

## Portability notes

- Logical resolution is always 640×480 (`SDL_RenderSetLogicalSize`). Other handheld aspect ratios letterbox.
- Handheld input expects a full GameController layout (ABXY, 8-way D-pad, L1/R1, L2/R2 triggers, Select/Start/Guide-as-Menu).
- PortMaster wraps the Linux `aarch64` binary with `gptokeyb` (`portmaster/jammr.gptk`). Prefer GameController paths when a pad is open so keyboard mirrors cannot stick shoulders.

## Verification

```bash
make verify
make SAN=1 verify
```

Runs `./build/jammr --verify build/verify` with `SDL_VIDEODRIVER=dummy` and isolated in-memory persistence, running offline audio renders, assertions, and UI screenshots under `build/verify/`.
