#!/usr/bin/env bash
# METROPOLIS: BEYOND LIMITS - package a playable build for macOS.
#
#   ./BUILD-MAC.sh                     Shipping build into Build/Mac
#   ./BUILD-MAC.sh --config Development
#   ./BUILD-MAC.sh --editor-only       only (re)build the editor modules after a C++ change
#
# Runs the GenesisCore tests and the static Unreal source check first, so a broken change stops here
# instead of halfway a 30-minute cook. STATUS: tested on Linux against a stub engine, not yet on a Mac.
set -uo pipefail
source "$(dirname "$0")/Tools/scripts/common.sh"

CONFIG=Shipping; EDITOR_ONLY=0
while (( $# )); do
	case "$1" in
		--config) CONFIG="${2:-}"; shift ;;
		--editor-only) EDITOR_ONLY=1 ;;
		-h|--help) sed -n '2,9p' "$0"; exit 0 ;;
		*) err "onbekende optie: $1"; exit 2 ;;
	esac
	shift
done
case "$CONFIG" in Shipping|Development|DebugGame) ;; *) err "--config moet Shipping, Development of DebugGame zijn (niet '$CONFIG')."; exit 2 ;; esac

require_mac
cd "$PROJECT_DIR" || exit 2
mkdir -p Saved

if ! UE=$(find_unreal_engine); then
	err "Unreal Engine $(project_engine_version) niet gevonden."; hint "Draai eerst ./SETUP-MAC.sh, of zet UE_ROOT."; exit 1
fi
ok "Unreal Engine $(engine_version_of "$UE"): $UE"

if command -v cmake >/dev/null; then
	if BUILD_DIR="$PROJECT_DIR/Saved/CoreTests" Tools/run-core-tests.sh > Saved/core-tests.log 2>&1; then ok "GenesisCore-tests: $(tail -1 Saved/core-tests.log)";
	else err "GenesisCore-tests mislukt: zie Saved/core-tests.log"; exit 1; fi
else
	warn "cmake ontbreekt: kerntests overgeslagen."
fi
if ! python3 Tools/validate_unreal_source.py > Saved/validate.log 2>&1; then err "Broncodecontrole vond problemen:"; cat Saved/validate.log; exit 1; fi
ok "Broncodecontrole: $(tail -1 Saved/validate.log)"

if (( EDITOR_ONLY )); then
	"$UE/Engine/Build/BatchFiles/Mac/Build.sh" MetropolisEditor Mac Development -Project="$UPROJECT" -WaitMutex 2>&1 | tee Saved/build-editor.log
	rc=${PIPESTATUS[0]}
	(( rc == 0 )) && ok "MetropolisEditor gebouwd" || err "Build mislukt (code $rc): zie Saved/build-editor.log"
	exit "$rc"
fi

OUT="$PROJECT_DIR/Build"
say "Pakket bouwen ($CONFIG, Mac) naar $OUT/Mac ..."
"$UE/Engine/Build/BatchFiles/RunUAT.sh" BuildCookRun -project="$UPROJECT" -noP4 -platform=Mac -clientconfig="$CONFIG" \
	-build -cook -stage -pak -iostore -compressed -prereqs -archive -archivedirectory="$OUT" -unattended -utf8output 2>&1 | tee Saved/package.log
rc=${PIPESTATUS[0]}
if (( rc != 0 )); then
	err "Pakket bouwen mislukt (code $rc). De eerste foutregels:"; grep -E "Error|error:" Saved/package.log | head -15
	hint "Volledige uitvoer: Saved/package.log"; exit "$rc"
fi
ok "Klaar: $OUT/Mac. Start met ./START-GAME-MAC.command"
