#!/usr/bin/env bash
# METROPOLIS: BEYOND LIMITS - start the game on macOS (double-click in Finder, or run in Terminal).
# Uses the packaged build from BUILD-MAC.sh when it exists, otherwise the editor in game mode.
#   ./START-GAME-MAC.command [--editor] [--profile Laag|Gemiddeld|Hoog|Ultra|Filmisch] [extra Unreal arguments]
# STATUS: tested on Linux against a stub engine, not yet on a Mac.
set -uo pipefail
source "$(dirname "$0")/Tools/scripts/common.sh"
require_mac
cd "$PROJECT_DIR" || exit 2

FORCE_EDITOR=0; EXTRA=()
while (( $# )); do
	case "$1" in
		--editor) FORCE_EDITOR=1 ;;
		--profile) EXTRA+=("-GenesisProfile=${2:-}"); shift ;;
		*) EXTRA+=("$1") ;;
	esac
	shift
done

APP=""
for c in Build/Mac/Metropolis.app Build/Mac/Metropolis-Mac-Shipping.app Build/MacNoEditor/Metropolis.app; do
	[[ -d "$c" ]] && { APP="$c"; break; }
done
if [[ -n "$APP" && $FORCE_EDITOR -eq 0 ]]; then
	ok "Start pakket: $APP"
	exec open -a "$PROJECT_DIR/$APP" --args ${EXTRA[@]+"${EXTRA[@]}"}
fi

if ! UE=$(find_unreal_engine); then
	err "Geen gebouwd spel en geen Unreal Engine gevonden."; hint "Draai eerst ./SETUP-MAC.sh (en voor een los spel ./BUILD-MAC.sh)."
	[[ -t 0 ]] || read -r -p "Druk op Enter om te sluiten." _
	exit 1
fi
if [[ ! -d "$PROJECT_DIR/Binaries/Mac" ]]; then
	err "De C++-modules zijn nog niet gebouwd."; hint "Draai ./SETUP-MAC.sh of ./BUILD-MAC.sh --editor-only"; exit 1
fi
ok "Start via de editor in spelmodus ($UE)"
exec "$(editor_binary "$UE")" "$UPROJECT" -game -windowed -ResX=1920 -ResY=1080 ${EXTRA[@]+"${EXTRA[@]}"}
