#!/bin/bash
# PORTMASTER: jammr.zip, Jammr.sh

XDG_DATA_HOME=${XDG_DATA_HOME:-$HOME/.local/share}

if [ -d "/opt/system/Tools/PortMaster/" ]; then
  controlfolder="/opt/system/Tools/PortMaster"
elif [ -d "/opt/tools/PortMaster/" ]; then
  controlfolder="/opt/tools/PortMaster"
elif [ -d "$XDG_DATA_HOME/PortMaster/" ]; then
  controlfolder="$XDG_DATA_HOME/PortMaster"
else
  controlfolder="/roms/ports/PortMaster"
fi

source "$controlfolder/control.txt"
[ -f "${controlfolder}/mod_${CFW_NAME}.txt" ] && source "${controlfolder}/mod_${CFW_NAME}.txt"
get_controls

SCRIPTDIR="$(cd "$(dirname "$0")" && pwd)"
for candidate in "/$directory/ports/jammr" "$SCRIPTDIR/jammr" "/ports/jammr" "/mnt/mmc/ports/jammr" "/mnt/sdcard/ports/jammr"; do
  if [ -x "$candidate/jammr" ] || [ -f "$candidate/jammr" ]; then
    GAMEDIR="$candidate"
    break
  fi
done
GAMEDIR="${GAMEDIR:-/$directory/ports/jammr}"

cd "$GAMEDIR" || exit 1
mkdir -p "$GAMEDIR/conf"
export XDG_DATA_HOME="$GAMEDIR/conf"
> "$GAMEDIR/log.txt" && exec > >(tee "$GAMEDIR/log.txt") 2>&1

$ESUDO chmod +x "$GAMEDIR/jammr"

export LD_LIBRARY_PATH="$GAMEDIR/libs:$LD_LIBRARY_PATH"
export SDL_GAMECONTROLLERCONFIG="$sdl_controllerconfig"

$GPTOKEYB "jammr" -c "./jammr.gptk" &
if command -v pm_platform_helper >/dev/null 2>&1; then
  pm_platform_helper "$GAMEDIR/jammr"
fi
./jammr

if command -v pm_finish >/dev/null 2>&1; then
  pm_finish
else
  $ESUDO kill -9 "$(pidof gptokeyb)" 2>/dev/null
  $ESUDO systemctl restart oga_events &
  printf "\033c" > /dev/tty0
fi
