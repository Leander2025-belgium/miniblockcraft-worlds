#!/usr/bin/env bash
# Runs the six setup/build/start scripts against a stub Unreal Engine (shell scripts that log their
# arguments) on a copy of the project, and checks what they did. Needs bash, python3 and, for the
# Windows scripts, PowerShell 7 (pwsh; set PWSH=/path/to/pwsh). This proves the scripts' own logic
# (detection, argument passing, error handling, summaries) - not Unreal Engine, Xcode or Visual Studio.
#   Tools/scripts/test_scripts.sh [--with-core-tests]
set -uo pipefail
SRC="$(cd "$(dirname "$0")/../.." && pwd)"
WORK="$(mktemp -d "${TMPDIR:-/tmp}/genesis-scripts.XXXXXX")"
[[ -n "${KEEP:-}" ]] || trap 'rm -rf "$WORK"' EXIT; echo "werkmap: $WORK"
PWSH="${PWSH:-$(command -v pwsh || true)}"
PASS=0; FAIL=0
check() { if eval "$2"; then PASS=$((PASS + 1)); echo "  ok    $1"; else FAIL=$((FAIL + 1)); echo "  FOUT  $1"; echo "        ($2)"; fi; }

# --- project copy (no build output); without --with-core-tests cmake is hidden so the run is fast
make_project() {
	rm -rf "$WORK/proj"; mkdir -p "$WORK/proj"
	tar -C "$SRC" --exclude='./Saved' --exclude='./Build' --exclude='./Binaries' --exclude='./Intermediate' --exclude='./Tests/Core/build*' --exclude='./AssetSource' -cf - . | tar -C "$WORK/proj" -xf -
}

# --- stub engine
make_engine() { # <dir> <minor>
	local E="$1"
	mkdir -p "$E/Engine/Build/BatchFiles/Mac" "$E/Engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS" "$E/Engine/Binaries/Win64"
	printf '{"MajorVersion":5,"MinorVersion":%s,"PatchVersion":0}\n' "$2" > "$E/Engine/Build/Build.version"
	local stub='#!/usr/bin/env bash
echo "$(basename "$0") $*" >> "$STUB_LOG"
for a in "$@"; do case "$a" in -Project=*) P="${a#-Project=}";; -project=*) P="${a#-project=}";; -archivedirectory=*) OUT="${a#-archivedirectory=}";; *.uproject) P="$a";; -ExecutePythonScript=*) PY=1;; esac; done
D="$(dirname "${P:-.}")"
case "$(basename "$0")" in
  Build.sh|Build.bat) [ "${STUB_BUILD_RC:-0}" = 0 ] && mkdir -p "$D/Binaries/Mac" "$D/Binaries/Win64"; [ "${STUB_BUILD_RC:-0}" = 0 ] || echo "Metropolis.cpp(12): error C2065: undeclared identifier"; exit "${STUB_BUILD_RC:-0}";;
  RunUAT.sh|RunUAT.bat) mkdir -p "$OUT/Mac/Metropolis.app" "$OUT/Windows"; touch "$OUT/Windows/Metropolis.exe"; exit "${STUB_UAT_RC:-0}";;
  UnrealEditor|UnrealEditor.exe)
    echo "QUIT=${GENESIS_QUIT:-}" >> "$STUB_LOG"
    if [ -n "${PY:-}" ]; then mkdir -p "$D/Saved"; printf "OK\tMaterial Parameter Collection\t12 scalars\n%s\tLevel Munkbay_Centraal\tstub\n" "${STUB_EDITOR_STATUS:-OK}" > "$D/Saved/genesis_setup_report.txt"; fi
    exit 0;;
esac'
	for f in Build/BatchFiles/Mac/Build.sh Build/BatchFiles/RunUAT.sh Build/BatchFiles/Build.bat Build/BatchFiles/RunUAT.bat \
		Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor Binaries/Win64/UnrealEditor.exe; do
		printf '%s\n' "$stub" > "$E/Engine/$f"; chmod +x "$E/Engine/$f"
	done
}

make_engine "$WORK/UE_5.7" 7
make_engine "$WORK/UE_5.6" 6
make_engine "$WORK/Epic Games/UE_5.7" 7
mkdir -p "$WORK/bin"
[[ -n "$PWSH" ]] && ln -sf "$PWSH" "$WORK/bin/pwsh"
printf '#!/usr/bin/env bash\necho "open $*" >> "$STUB_LOG"\n' > "$WORK/bin/open"; chmod +x "$WORK/bin/open"
# PATH without cmake (fast) unless asked for the real core tests
if [[ "${1:-}" != "--with-core-tests" ]]; then
	for t in bash python3 git git-lfs sed awk df tar grep tee tail head sort mkdir rm cat dirname basename uname env sysctl mktemp touch printf ls cut chmod tr wc cp mv date readlink stat; do
		p="$(type -P "$t" 2>/dev/null)" && ln -sf "$p" "$WORK/bin/$t"
	done
	# BASH_FOR_TESTS=/bin/bash on macOS tests against the system bash 3.2.
	ln -sf "${BASH_FOR_TESTS:-$(type -P bash)}" "$WORK/bin/bash"
	TESTPATH="$WORK/bin"
else
	TESTPATH="$WORK/bin:$PATH"
fi
export STUB_LOG="$WORK/stub.log" POWERSHELL_TELEMETRY_OPTOUT=1

run() { # run <outfile> <cmd...>  (env: extra vars set by caller)
	local out="$1"; shift
	: > "$STUB_LOG"
	(cd "$WORK/proj" && env PATH="$TESTPATH" HOME="$WORK/home" "$@") > "$out" 2>&1
	echo $? > "$out.rc"
}
rc() { cat "$1.rc"; }

echo "== macOS-scripts (bash)"
make_project
if [[ "$(uname -s)" != "Darwin" ]]; then
	run "$WORK/m0" ./SETUP-MAC.sh --skip-assets
	check "SETUP-MAC weigert buiten macOS met uitleg" '[[ $(rc $WORK/m0) == 2 ]] && grep -q "Dit script is voor macOS" $WORK/m0'
fi
run "$WORK/m1" env GENESIS_ALLOW_NON_MAC=1 ./SETUP-MAC.sh --skip-assets
check "zonder engine: FOUT Unreal Engine + installatiehint" 'grep -q "FAIL  Unreal Engine" $WORK/m1 && grep -q "Epic Games Launcher" $WORK/m1'
check "zonder engine: editorstappen overgeslagen, exitcode 1" 'grep -q "SKIP  Editor bouwen" $WORK/m1 && [[ $(rc $WORK/m1) == 1 ]]'
check "broncodecontrole draait in setup" 'grep -q "OK    Broncodecontrole" $WORK/m1'
run "$WORK/m2" env GENESIS_ALLOW_NON_MAC=1 UE_ROOT="$WORK/UE_5.7" ./SETUP-MAC.sh --skip-assets
check "met UE_ROOT: engine 5.7 herkend" 'grep -q "OK    Unreal Engine *5.7" $WORK/m2'
check "Build.sh krijgt MetropolisEditor Mac Development -Project=" 'grep -q "^Build.sh MetropolisEditor Mac Development -Project=.*Metropolis.uproject -WaitMutex" $STUB_LOG'
check "editor draait genesis_setup.py met GENESIS_QUIT=1" 'grep -q "^UnrealEditor .*Metropolis.uproject -ExecutePythonScript=.*Tools/Editor/genesis_setup.py" $STUB_LOG && grep -q "QUIT=1" $STUB_LOG'
check "rapport van de editor in de samenvatting" 'grep -q "OK    Editorautomatisering" $WORK/m2 && grep -q "Material Parameter Collection" $WORK/m2'
run "$WORK/m3" env GENESIS_ALLOW_NON_MAC=1 UE_ROOT="$WORK/UE_5.7" STUB_BUILD_RC=6 ./SETUP-MAC.sh --skip-assets
check "mislukte build: foutregel getoond, FAIL, exitcode 1" 'grep -q "error C2065" $WORK/m3 && grep -q "FAIL  Editor bouwen" $WORK/m3 && [[ $(rc $WORK/m3) == 1 ]]'
run "$WORK/m3b" env GENESIS_ALLOW_NON_MAC=1 UE_ROOT="$WORK/UE_5.7" STUB_EDITOR_STATUS=FAILED ./SETUP-MAC.sh --skip-assets
check "mislukte editorstap wordt FAIL" 'grep -q "FAIL  Editorautomatisering" $WORK/m3b'
mkdir -p "$WORK/home"
printf '{"InstallationList":[{"AppName":"UE_5.6","InstallLocation":"%s"},{"AppName":"UE_5.7","InstallLocation":"%s"}]}' "$WORK/UE_5.6" "$WORK/UE_5.7" > "$WORK/launcher.dat"
run "$WORK/m4" env GENESIS_ALLOW_NON_MAC=1 GENESIS_LAUNCHER_DAT="$WORK/launcher.dat" ./SETUP-MAC.sh --skip-assets --skip-editor
check "launcherlijst: kiest 5.7 boven 5.6" 'grep -q "Unreal Engine 5.7: $WORK/UE_5.7" $WORK/m4'
printf '{"InstallationList":[{"AppName":"UE_5.6","InstallLocation":"%s"}]}' "$WORK/UE_5.6" > "$WORK/launcher56.dat"
run "$WORK/m5" env GENESIS_ALLOW_NON_MAC=1 GENESIS_LAUNCHER_DAT="$WORK/launcher56.dat" ./SETUP-MAC.sh --skip-assets --skip-editor
check "alleen 5.6: waarschuwing over de versie" 'grep -q "WARN  Unreal Engine *5.6 (verwacht 5.7)" $WORK/m5'
printf '{"InstallationList":[{"AppName":"UE_5.7","InstallLocation":"%s"}]}' "$WORK/Epic Games/UE_5.7" > "$WORK/launcher-space.dat"
run "$WORK/m6" env GENESIS_ALLOW_NON_MAC=1 GENESIS_LAUNCHER_DAT="$WORK/launcher-space.dat" ./SETUP-MAC.sh --skip-assets
check "enginepad met spatie werkt (Epic Games/UE_5.7)" 'grep -q "Unreal Engine 5.7: $WORK/Epic Games/UE_5.7" $WORK/m6 && grep -q "^Build.sh MetropolisEditor" $STUB_LOG'
run "$WORK/b1" env GENESIS_ALLOW_NON_MAC=1 UE_ROOT="$WORK/UE_5.7" ./BUILD-MAC.sh --config Bogus
check "BUILD-MAC weigert een onbekende config" '[[ $(rc $WORK/b1) == 2 ]] && grep -q "Shipping, Development of DebugGame" $WORK/b1'
run "$WORK/b2" env GENESIS_ALLOW_NON_MAC=1 UE_ROOT="$WORK/UE_5.7" ./BUILD-MAC.sh --config Development
check "BUILD-MAC: BuildCookRun Mac Development naar Build/" 'grep -q "^RunUAT.sh BuildCookRun -project=.*Metropolis.uproject.*-platform=Mac -clientconfig=Development .*-archivedirectory=.*/Build" $STUB_LOG && [[ $(rc $WORK/b2) == 0 ]]'
run "$WORK/s1" env GENESIS_ALLOW_NON_MAC=1 UE_ROOT="$WORK/UE_5.7" ./START-GAME-MAC.command --profile Hoog
check "START-MAC: start het pakket met -GenesisProfile" 'grep -q "^open -a .*Build/Mac/Metropolis.app --args -GenesisProfile=Hoog" $STUB_LOG'
run "$WORK/s2" env GENESIS_ALLOW_NON_MAC=1 UE_ROOT="$WORK/UE_5.7" ./START-GAME-MAC.command --editor
check "START-MAC --editor: editor in spelmodus" 'grep -q "^UnrealEditor .*Metropolis.uproject -game" $STUB_LOG'
rm -rf "$WORK/proj/Binaries" "$WORK/proj/Build"
run "$WORK/s3" env GENESIS_ALLOW_NON_MAC=1 UE_ROOT="$WORK/UE_5.7" ./START-GAME-MAC.command
check "START-MAC zonder build: duidelijke fout" '[[ $(rc $WORK/s3) == 1 ]] && grep -q "nog niet gebouwd" $WORK/s3'

if [[ -z "$PWSH" ]]; then
	echo "== Windows-scripts overgeslagen: geen pwsh (zet PWSH=...)"
else
	echo "== Windows-scripts (PowerShell $("$PWSH" -NoProfile -Command '$PSVersionTable.PSVersion.ToString()'))"
	make_project
	PS=(pwsh -NoProfile -File)
	run "$WORK/w0" "${PS[@]}" ./SETUP-WINDOWS.ps1 -SkipAssets
	check "SETUP-WINDOWS weigert buiten Windows met uitleg" '[[ $(rc $WORK/w0) == 2 ]] && grep -q "Dit script is voor Windows" $WORK/w0'
	run "$WORK/w1" env GENESIS_ALLOW_NON_WINDOWS=1 "${PS[@]}" ./SETUP-WINDOWS.ps1 -SkipAssets
	check "zonder engine: FAIL Unreal Engine, exitcode 1" 'grep -q "FAIL  Unreal Engine" $WORK/w1 && [[ $(rc $WORK/w1) == 1 ]]'
	check "broncodecontrole draait in setup" 'grep -q "OK    Broncodecontrole" $WORK/w1'
	run "$WORK/w2" env GENESIS_ALLOW_NON_WINDOWS=1 UE_ROOT="$WORK/UE_5.7" "${PS[@]}" ./SETUP-WINDOWS.ps1 -SkipAssets
	check "met UE_ROOT: Build.bat MetropolisEditor Win64 Development" 'grep -q "^Build.bat MetropolisEditor Win64 Development -Project=.*Metropolis.uproject -WaitMutex" $STUB_LOG'
	check "editor draait genesis_setup.py met GENESIS_QUIT=1" 'grep -q "^UnrealEditor.exe .*-ExecutePythonScript=.*genesis_setup.py" $STUB_LOG && grep -q "QUIT=1" $STUB_LOG'
	check "OK Editorautomatisering" 'grep -q "OK    Editorautomatisering" $WORK/w2'
	run "$WORK/w3" env GENESIS_ALLOW_NON_WINDOWS=1 UE_ROOT="$WORK/UE_5.7" STUB_BUILD_RC=6 "${PS[@]}" ./SETUP-WINDOWS.ps1 -SkipAssets
	check "mislukte build: foutregel, FAIL, exitcode 1" 'grep -q "error C2065" $WORK/w3 && grep -q "FAIL  Editor bouwen" $WORK/w3 && [[ $(rc $WORK/w3) == 1 ]]'
	run "$WORK/w4" env GENESIS_ALLOW_NON_WINDOWS=1 GENESIS_LAUNCHER_DAT="$WORK/launcher.dat" "${PS[@]}" ./SETUP-WINDOWS.ps1 -SkipAssets -SkipEditor
	check "launcherlijst: kiest 5.7 boven 5.6" 'grep -q "Unreal Engine 5.7: $WORK/UE_5.7" $WORK/w4'
	run "$WORK/w5" env GENESIS_ALLOW_NON_WINDOWS=1 GENESIS_LAUNCHER_DAT="$WORK/launcher56.dat" "${PS[@]}" ./SETUP-WINDOWS.ps1 -SkipAssets -SkipEditor
	check "alleen 5.6: waarschuwing over de versie" 'grep -q "WARN  Unreal Engine *5.6 (verwacht 5.7)" $WORK/w5'
	run "$WORK/w6" env GENESIS_ALLOW_NON_WINDOWS=1 GENESIS_LAUNCHER_DAT="$WORK/launcher-space.dat" "${PS[@]}" ./SETUP-WINDOWS.ps1 -SkipAssets
	check "enginepad met spatie werkt (Epic Games/UE_5.7)" 'grep -q "Unreal Engine 5.7: $WORK/Epic Games/UE_5.7" $WORK/w6 && grep -q "^Build.bat MetropolisEditor" $STUB_LOG'
	run "$WORK/wb1" env GENESIS_ALLOW_NON_WINDOWS=1 UE_ROOT="$WORK/UE_5.7" "${PS[@]}" ./BUILD-WINDOWS.ps1 -Config Bogus
	check "BUILD-WINDOWS weigert een onbekende config" '[[ $(rc $WORK/wb1) != 0 ]] && grep -qi "Bogus" $WORK/wb1'
	run "$WORK/wb2" env GENESIS_ALLOW_NON_WINDOWS=1 UE_ROOT="$WORK/UE_5.7" "${PS[@]}" ./BUILD-WINDOWS.ps1
	check "BUILD-WINDOWS: BuildCookRun Win64 Shipping naar Build/" 'grep -q "^RunUAT.bat BuildCookRun -project=.*-platform=Win64 -clientconfig=Shipping .*-archivedirectory=.*/Build" $STUB_LOG && [[ $(rc $WORK/wb2) == 0 ]]'
	# The packaged exe of the stub is an empty file; replace it by a logging stub so the start can be observed.
	printf '#!/usr/bin/env bash\necho "Metropolis.exe $*" >> "$STUB_LOG"\n' > "$WORK/proj/Build/Windows/Metropolis.exe"; chmod +x "$WORK/proj/Build/Windows/Metropolis.exe"
	sed -i "s#'Build\\\\Windows\\\\Metropolis.exe'#'Build/Windows/Metropolis.exe'#" "$WORK/proj/Tools/scripts/Start-Game.ps1"
	run "$WORK/ws1" env GENESIS_ALLOW_NON_WINDOWS=1 UE_ROOT="$WORK/UE_5.7" "${PS[@]}" ./Tools/scripts/Start-Game.ps1 -GraphicsProfile Ultra
	check "START-WINDOWS: start het pakket met -GenesisProfile" 'grep -q "^Metropolis.exe -GenesisProfile=Ultra" $STUB_LOG'
	run "$WORK/ws2" env GENESIS_ALLOW_NON_WINDOWS=1 UE_ROOT="$WORK/UE_5.7" "${PS[@]}" ./Tools/scripts/Start-Game.ps1 -GraphicsProfile Bogus
	check "START-WINDOWS weigert een onbekend profiel" '[[ $(rc $WORK/ws2) != 0 ]]'
fi

echo ""
echo "$PASS geslaagd, $FAIL mislukt"
exit $(( FAIL > 0 ))
