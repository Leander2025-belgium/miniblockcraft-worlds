#!/usr/bin/env bash
# Shared helpers for SETUP-MAC.sh, BUILD-MAC.sh and START-GAME-MAC.command (sourced, not run).
# Tested on Linux with a stub engine tree (Tools/scripts/test_scripts.sh); not yet run on a Mac.

PROJECT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
UPROJECT="$PROJECT_DIR/Metropolis.uproject"
STEP_RESULTS=()
FAILED_REQUIRED=0

if [[ -t 1 ]]; then C_OK=$'\e[32m'; C_WARN=$'\e[33m'; C_ERR=$'\e[31m'; C_DIM=$'\e[2m'; C_OFF=$'\e[0m'; else C_OK=""; C_WARN=""; C_ERR=""; C_DIM=""; C_OFF=""; fi

say()  { printf '%s\n' "$*"; }
ok()   { printf '%s[OK]%s    %s\n' "$C_OK" "$C_OFF" "$*"; }
warn() { printf '%s[LET OP]%s %s\n' "$C_WARN" "$C_OFF" "$*"; }
err()  { printf '%s[FOUT]%s  %s\n' "$C_ERR" "$C_OFF" "$*" >&2; }
hint() { printf '%s        -> %s%s\n' "$C_DIM" "$*" "$C_OFF"; }

# record <OK|WARN|FAIL|SKIP> <name> [detail]
record() {
	STEP_RESULTS+=("$1|$2|${3:-}")
	[[ "$1" == "FAIL" ]] && FAILED_REQUIRED=1
	return 0
}

print_summary() {
	say ""
	say "==== Samenvatting"
	local r s n d
	for r in ${STEP_RESULTS[@]+"${STEP_RESULTS[@]}"}; do
		IFS='|' read -r s n d <<<"$r"
		printf '  %-5s %-34s %s\n' "$s" "$n" "$d"
	done
}

# Engine version the project is associated with ("5.7").
project_engine_version() {
	python3 -c 'import json,sys; print(json.load(open(sys.argv[1])).get("EngineAssociation",""))' "$UPROJECT" 2>/dev/null ||
		sed -n 's/.*"EngineAssociation"[^"]*"\([^"]*\)".*/\1/p' "$UPROJECT"
}

# Version of an engine tree from Engine/Build/Build.version ("5.7").
engine_version_of() {
	local f="$1/Engine/Build/Build.version"
	[[ -f "$f" ]] || { echo ""; return; }
	python3 -c 'import json,sys; d=json.load(open(sys.argv[1])); print("%d.%d" % (d["MajorVersion"], d["MinorVersion"]))' "$f" 2>/dev/null
}

# version_newer A B: true when A > B ("5.10" > "5.9"). Works with macOS's bash 3.2 and BSD tools.
version_newer() {
	local a1=${1%%.*} a2=${1#*.} b1=${2%%.*} b2=${2#*.}
	[[ -z "$2" ]] && return 0
	(( 10#${a1:-0} > 10#${b1:-0} || (10#${a1:-0} == 10#${b1:-0} && 10#${a2:-0} > 10#${b2:-0}) ))
}

# Prints the engine root. Order: $UE_ROOT, the Epic launcher's install list, the default install folder.
find_unreal_engine() {
	local want candidates=() c dat
	want="$(project_engine_version)"
	if [[ -n "${UE_ROOT:-}" ]]; then candidates+=("$UE_ROOT"); fi
	dat="${GENESIS_LAUNCHER_DAT:-$HOME/Library/Application Support/Epic/UnrealEngineLauncher/LauncherInstalled.dat}"
	if [[ -f "$dat" ]]; then
		while IFS= read -r c; do [[ -n "$c" ]] && candidates+=("$c"); done < <(python3 - "$dat" <<'PY' 2>/dev/null
import json, sys
for e in json.load(open(sys.argv[1])).get("InstallationList", []):
    if str(e.get("AppName", "")).startswith("UE_"):
        print(e.get("InstallLocation", ""))
PY
		)
	fi
	for c in "/Users/Shared/Epic Games"/UE_5.* "${GENESIS_EXTRA_ENGINE_DIRS:-}"; do [[ -d "$c" ]] && candidates+=("$c"); done
	local best="" bestv=""
	for c in ${candidates[@]+"${candidates[@]}"}; do
		[[ -x "$c/Engine/Build/BatchFiles/Mac/Build.sh" || -f "$c/Engine/Build/BatchFiles/Mac/Build.sh" ]] || continue
		local v; v="$(engine_version_of "$c")"
		if [[ "$v" == "$want" ]]; then echo "$c"; return 0; fi
		# Otherwise remember the newest 5.x as a fallback.
		if [[ -z "$best" ]] || version_newer "$v" "$bestv"; then best="$c"; bestv="$v"; fi
	done
	[[ -n "$best" ]] && { echo "$best"; return 0; }
	return 1
}

editor_binary() { echo "$1/Engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor"; }

require_mac() {
	if [[ "$(uname -s)" != "Darwin" && "${GENESIS_ALLOW_NON_MAC:-}" != "1" ]]; then
		err "Dit script is voor macOS. Gebruik op Windows SETUP-WINDOWS.ps1 / BUILD-WINDOWS.ps1 / START-GAME-WINDOWS.bat."
		exit 2
	fi
}

# Rounded to the nearest GB: a "16 GB" machine reports a little less (firmware/GPU reserve).
ram_gb() {
	if [[ "$(uname -s)" == "Darwin" ]]; then echo $(( ($(sysctl -n hw.memsize) + 536870912) / 1073741824 ));
	else awk '/MemTotal/ {printf "%d", $2/1048576 + 0.5}' /proc/meminfo; fi
}

free_disk_gb() { df -Pk "$PROJECT_DIR" | awk 'NR==2 {printf "%d", $4/1048576}'; }
