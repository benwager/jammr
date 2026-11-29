APP      := jammr
BUILD    := build
SRC_DIR  := src
SRCS     := $(wildcard $(SRC_DIR)/*.c)
OBJS     := $(patsubst $(SRC_DIR)/%.c,$(BUILD)/%.o,$(SRCS))

CFLAGS   := -std=c99 -O2 -Wall -Wextra -Wstrict-prototypes -Wmissing-prototypes -I$(SRC_DIR)
LIBS     := -lm

# Owner build is the default: the session stays until you quit.
# Kiosk build (idle return to the attract screen): make KIOSK=1
KIOSK    ?= 0
CFLAGS   += -DJAMMR_KIOSK=$(KIOSK)

# Optional AddressSanitizer + UndefinedBehaviorSanitizer: make SAN=1 verify
SAN ?= 0
ifeq ($(SAN),1)
  CFLAGS  += -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer
  LIBS    += -fsanitize=address,undefined
endif

UNAME_S  := $(shell uname -s)

# Prefer pkg-config (Homebrew, apt, etc.). Fall back to vendored macOS frameworks.
PKG_CFLAGS := $(shell pkg-config --cflags sdl2 SDL2_ttf 2>/dev/null)
PKG_LIBS   := $(shell pkg-config --libs sdl2 SDL2_ttf 2>/dev/null)

ifeq ($(strip $(PKG_CFLAGS)),)
  ifeq ($(UNAME_S),Darwin)
    CFLAGS  += -F third_party \
               -Ithird_party/SDL2.framework/Headers \
               -Ithird_party/SDL2_ttf.framework/Headers
    LDFLAGS := -F third_party -framework SDL2 -framework SDL2_ttf -framework Cocoa \
               -rpath @executable_path/../third_party
  else
    $(error SDL2 not found. Install libsdl2-dev libsdl2-ttf-dev, or set PKG_CONFIG_PATH)
  endif
else
  CFLAGS  += $(PKG_CFLAGS)
  LDFLAGS := $(PKG_LIBS)
endif

.PHONY: all clean run verify port help

all: $(BUILD)/$(APP)

help:
	@echo "Targets:"
	@echo "  make / make all   Build ./build/jammr"
	@echo "  make run          Build and launch (owner build)"
	@echo "  make KIOSK=1      Kiosk build: idle session reset"
	@echo "  make verify       Headless audio + UI self-test"
	@echo "  make SAN=1 verify Run self-test under ASan + UBSan"
	@echo "  make port         Cross-build PortMaster package (Docker)"
	@echo "  make clean        Remove build/"

$(BUILD)/$(APP): $(OBJS) | $(BUILD)
	$(CC) $(OBJS) -o $@ $(LDFLAGS) $(LIBS)

$(BUILD)/%.o: $(SRC_DIR)/%.c $(wildcard $(SRC_DIR)/*.h) | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(BUILD):
	mkdir -p $(BUILD)

run: all
	cd "$(CURDIR)" && ./$(BUILD)/$(APP)

verify: all
	mkdir -p $(BUILD)/verify
	./$(BUILD)/$(APP) --verify $(BUILD)/verify

port:
	./portmaster/build.sh

clean:
	rm -rf $(BUILD)
