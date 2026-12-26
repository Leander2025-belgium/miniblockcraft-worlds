#!/usr/bin/env bash
# METROPOLIS: BEYOND LIMITS - first-time setup on macOS (Apple Silicon or Intel).
#
#   ./SETUP-MAC.sh                 everything
#   ./SETUP-MAC.sh --skip-assets   no CC0 downloads
#   ./SETUP-MAC.sh --skip-editor   no Unreal build / editor automation (only checks, tests, assets)
#
# Steps: hardware, Xcode, git + LFS, Python, Unreal Engine detection, GenesisCore tests, static
# Unreal source check, CC0 assets, editor build, editor automation (materials, map, city).
# Every step reports OK / LET OP / FOUT with what to do; the summary at the end lists them all.
# STATUS: tested on Linux against a stub engine (Tools/scripts/test_scripts.sh), not yet on a Mac.
set -uo pipefail
source "$(dirname "$0")/Tools/scripts/common.sh"

SKIP_ASSETS=0; SKIP_EDITOR=0
for a in "$@"; do
	case "$a" in
		--skip-assets) SKIP_ASSETS=1 ;;
		--skip-editor) SKIP_EDITOR=1 ;;
		-h|--help) sed -n '2,12p' "$0"; exit 0 ;;
		*) err "onbekende optie: $a"; exit 2 ;;
	esac
done

require_mac
cd "$PROJECT_DIR" || exit 2
mkdir -p "$PROJECT_DIR/Saved"
say "METROPOLIS setup  ($(uname -sm))"
say ""

# --- 1. hardware
RAM=$(ram_gb); DISK=$(free_disk_gb)
if [[ "$(uname -m)" == "arm64" ]]; then ok "Apple Silicon ($(sysctl -n machdep.cpu.brand_string 2>/dev/null || uname -m)): grafisch profiel 'Apple Silicon' wordt aanbevolen"; record OK "Processor" "arm64";
else ok "Processor: $(uname -m)"; record OK "Processor" "$(uname -m)"; fi
if (( RAM < 16 )); then err "Werkgeheugen ${RAM} GB: de Unreal-editor heeft minstens 16 GB nodig (32 GB aanbevolen)."; record FAIL "Werkgeheugen" "${RAM} GB";
elif (( RAM < 32 )); then warn "Werkgeheugen ${RAM} GB: werkt, maar shaders compileren en World Partition laden gaan traag."; record WARN "Werkgeheugen" "${RAM} GB";
else ok "Werkgeheugen ${RAM} GB"; record OK "Werkgeheugen" "${RAM} GB"; fi
if (( DISK < 100 )); then warn "Vrije schijfruimte ${DISK} GB: reken op 100+ GB (engine-cache, shaders, build)."; record WARN "Schijfruimte" "${DISK} GB vrij";
else ok "Vrije schijfruimte ${DISK} GB"; record OK "Schijfruimte" "${DISK} GB vrij"; fi
if [[ "$(uname -s)" == "Darwin" ]]; then
	GPU=$(system_profiler SPDisplaysDataType 2>/dev/null | awk -F': ' '/Chipset Model/ {print $2; exit}')
	say "        GPU: ${GPU:-onbekend}"
fi

# --- 2. toolchain
if [[ "$(uname -s)" == "Darwin" ]]; then
	if xcode-select -p >/dev/null 2>&1 && xcodebuild -version >/dev/null 2>&1; then
		ok "$(xcodebuild -version | head -1)"; record OK "Xcode" "$(xcodebuild -version | head -1)"
	else
		err "Xcode ontbreekt (of alleen de Command Line Tools staan erop)."
		hint "Installeer Xcode uit de App Store (de versie die bij UE 5.7 hoort), open het één keer, en voer uit: sudo xcode-select -s /Applications/Xcode.app"
		record FAIL "Xcode" "ontbreekt"
	fi
else
	warn "Geen macOS: Xcode-controle overgeslagen (testmodus)."; record SKIP "Xcode" "testmodus"
fi

# --- 3. git + LFS
if command -v git >/dev/null; then ok "$(git --version)"; record OK "git" "";
else err "git ontbreekt."; hint "xcode-select --install  (of: brew install git)"; record FAIL "git" "ontbreekt"; fi
if git lfs version >/dev/null 2>&1; then
	git lfs install --local >/dev/null 2>&1
	if git lfs pull >/dev/null 2>&1; then ok "Git LFS: bestanden opgehaald"; record OK "Git LFS" "";
	else warn "git lfs pull mislukt (geen netwerk of geen LFS-bestanden op de server)."; record WARN "Git LFS" "pull mislukt"; fi
else
	err "Git LFS ontbreekt: Unreal-assets (.uasset/.umap) staan in LFS."
	hint "brew install git-lfs && git lfs install"
	record FAIL "Git LFS" "ontbreekt"
fi

# --- 4. Python
if command -v python3 >/dev/null && python3 -c 'import sys; sys.exit(0 if sys.version_info >= (3, 9) else 1)'; then
	ok "$(python3 --version)"; record OK "Python" "$(python3 --version 2>&1)"
else
	err "Python 3.9 of nieuwer ontbreekt (nodig voor de assetdownloader en de broncodecontrole)."; hint "brew install python"; record FAIL "Python" "ontbreekt"
fi

# --- 5. Unreal Engine
WANT=$(project_engine_version)
if UE=$(find_unreal_engine); then
	V=$(engine_version_of "$UE")
	if [[ "$V" == "$WANT" ]]; then ok "Unreal Engine $V: $UE"; record OK "Unreal Engine" "$V";
	else warn "Unreal Engine $V gevonden in $UE, het project verwacht $WANT."; hint "Installeer UE $WANT via de Epic Games Launcher, of kies 'Switch Unreal Engine version' op Metropolis.uproject."; record WARN "Unreal Engine" "$V (verwacht $WANT)"; fi
else
	UE=""
	err "Unreal Engine $WANT niet gevonden."
	hint "Installeer UE $WANT via de Epic Games Launcher (Unreal Engine > Library > +)."
	hint "Staat de engine elders? Zet dan UE_ROOT, bv.: UE_ROOT=\"/Users/Shared/Epic Games/UE_$WANT\" ./SETUP-MAC.sh"
	record FAIL "Unreal Engine" "niet gevonden"
fi

# --- 6. GenesisCore tests (engine-independent C++)
if command -v cmake >/dev/null; then
	if BUILD_DIR="$PROJECT_DIR/Saved/CoreTests" Tools/run-core-tests.sh > "$PROJECT_DIR/Saved/core-tests.log" 2>&1; then
		ok "GenesisCore-tests: $(tail -1 "$PROJECT_DIR/Saved/core-tests.log")"; record OK "GenesisCore-tests" "$(tail -1 "$PROJECT_DIR/Saved/core-tests.log")"
	else
		err "GenesisCore-tests mislukt: zie Saved/core-tests.log"; record FAIL "GenesisCore-tests" "zie Saved/core-tests.log"
	fi
else
	warn "cmake ontbreekt: kerntests overgeslagen."; hint "brew install cmake"; record SKIP "GenesisCore-tests" "geen cmake"
fi

# --- 7. static Unreal source check
if python3 Tools/validate_unreal_source.py > "$PROJECT_DIR/Saved/validate.log" 2>&1; then
	ok "Broncodecontrole: $(tail -1 "$PROJECT_DIR/Saved/validate.log")"; record OK "Broncodecontrole" "$(tail -1 "$PROJECT_DIR/Saved/validate.log")"
else
	err "Broncodecontrole vond problemen:"; cat "$PROJECT_DIR/Saved/validate.log"; record FAIL "Broncodecontrole" "zie Saved/validate.log"
fi

# --- 8. CC0 assets
if (( SKIP_ASSETS )); then record SKIP "CC0-assets" "--skip-assets";
elif python3 Tools/assets/fetch_assets.py; then ok "CC0-assets gedownload en geregistreerd (Docs/02b-gedownloade-assets.md)"; record OK "CC0-assets" "";
else warn "Niet alle CC0-assets konden worden gedownload (zie hierboven). De rest van de setup gaat door."; record WARN "CC0-assets" "deels mislukt"; fi

# --- 9 + 10. editor build and automation
if (( SKIP_EDITOR )); then
	record SKIP "Editor bouwen" "--skip-editor"; record SKIP "Editorautomatisering" "--skip-editor"
elif [[ -z "$UE" ]]; then
	record SKIP "Editor bouwen" "geen engine"; record SKIP "Editorautomatisering" "geen engine"
else
	say ""; say "Editor bouwen (eerste keer: 10-40 minuten)..."
	if "$UE/Engine/Build/BatchFiles/Mac/Build.sh" MetropolisEditor Mac Development -Project="$UPROJECT" -WaitMutex 2>&1 | tee "$PROJECT_DIR/Saved/build-editor.log"; then
		ok "MetropolisEditor gebouwd"; record OK "Editor bouwen" ""
		say "Editorautomatisering (materialen, kaart, procedurele stad)..."
		rm -f "$PROJECT_DIR/Saved/genesis_setup_report.txt"
		GENESIS_QUIT=1 "$(editor_binary "$UE")" "$UPROJECT" -ExecutePythonScript="$PROJECT_DIR/Tools/Editor/genesis_setup.py" -unattended -nosplash -nop4 > "$PROJECT_DIR/Saved/editor-automation.log" 2>&1
		if [[ -f "$PROJECT_DIR/Saved/genesis_setup_report.txt" ]]; then
			say "$(sed 's/^/        /' "$PROJECT_DIR/Saved/genesis_setup_report.txt")"
			if grep -q '^FAILED' "$PROJECT_DIR/Saved/genesis_setup_report.txt"; then record FAIL "Editorautomatisering" "zie Saved/editor-automation.log";
			else record OK "Editorautomatisering" ""; fi
		else
			err "De editor schreef geen rapport: zie Saved/editor-automation.log"; record FAIL "Editorautomatisering" "geen rapport"
		fi
	else
		err "De build van MetropolisEditor is mislukt. De eerste foutregels:"
		grep -E "error|Error" "$PROJECT_DIR/Saved/build-editor.log" | head -15
		hint "Stuur Saved/build-editor.log mee bij een vraag; de Unreal-laag is nog nooit gecompileerd (zie Docs/03-handmatige-stappen.md)."
		record FAIL "Editor bouwen" "zie Saved/build-editor.log"; record SKIP "Editorautomatisering" "build mislukt"
	fi
fi

print_summary
if (( FAILED_REQUIRED )); then say ""; err "Setup niet volledig: los de FOUT-regels op en draai het script opnieuw."; exit 1; fi
say ""; ok "Setup klaar. Start met ./START-GAME-MAC.command of open Metropolis.uproject."
