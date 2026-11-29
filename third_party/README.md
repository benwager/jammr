# Optional macOS SDL frameworks

These `.framework` bundles are a **convenience fallback** for local macOS builds when Homebrew / pkg-config SDL2 is not installed.

Preferred setup for contributors and CI:

```bash
# macOS
brew install sdl2 sdl2_ttf

# Debian/Ubuntu
sudo apt-get install libsdl2-dev libsdl2-ttf-dev
```

The root `Makefile` uses `pkg-config` first and only links against `third_party/` if pkg-config cannot find SDL2 + SDL2_ttf.

Handheld PortMaster builds do not use this folder; they compile against Linux SDL in Docker (`make port`).
