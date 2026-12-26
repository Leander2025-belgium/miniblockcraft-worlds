<#
.SYNOPSIS
  METROPOLIS: BEYOND LIMITS - package a playable Windows build (or rebuild the editor modules).
.DESCRIPTION
  Runs the GenesisCore tests and the static Unreal source check first, then BuildCookRun into Build\Windows.
  powershell -ExecutionPolicy Bypass -File .\BUILD-WINDOWS.ps1 [-Config Shipping|Development|DebugGame] [-EditorOnly]
  STATUS: tested with PowerShell 7 on Linux against a stub engine, not yet on Windows.
#>
[CmdletBinding()]
param([ValidateSet('Shipping', 'Development', 'DebugGame')][string]$Config = 'Shipping', [switch]$EditorOnly)

. (Join-Path $PSScriptRoot 'Tools\scripts\Common.ps1')
Assert-Windows
Set-Location $ProjectDir
$Saved = Join-Path $ProjectDir 'Saved'
New-Item -ItemType Directory -Force -Path $Saved | Out-Null

$UE = Find-UnrealEngine
if (-not $UE) { Err "Unreal Engine $(Get-ProjectEngineVersion) niet gevonden."; Hint 'Draai eerst SETUP-WINDOWS.ps1, of zet $env:UE_ROOT.'; exit 1 }
Ok "Unreal Engine $($UE.Version): $($UE.Root)"

if (Get-Command cmake -ErrorAction SilentlyContinue) {
    $b = Join-Path $Saved 'CoreTests'; $log = Join-Path $Saved 'core-tests.log'
    & cmake -S (Join-Path $ProjectDir 'Tests/Core') -B $b *> $log
    if ($LASTEXITCODE -eq 0) { & cmake --build $b --config Release --parallel *>> $log }
    if ($LASTEXITCODE -eq 0) { & ctest --test-dir $b -C Release --output-on-failure *>> $log }
    if ($LASTEXITCODE -ne 0) { Err "GenesisCore-tests mislukt: zie $log"; exit 1 }
    Ok 'GenesisCore-tests geslaagd'
} else { Warn 'cmake ontbreekt: kerntests overgeslagen.' }

$Python = @('python', 'python3', 'py') | Where-Object { Get-Command $_ -ErrorAction SilentlyContinue } | Select-Object -First 1
if ($Python) {
    $out = & $Python (Join-Path $ProjectDir 'Tools/validate_unreal_source.py') 2>&1
    if ($LASTEXITCODE -ne 0) { Err 'Broncodecontrole vond problemen:'; $out | ForEach-Object { Say "  $_" }; exit 1 }
    Ok "Broncodecontrole: $($out | Select-Object -Last 1)"
} else { Warn 'Python ontbreekt: broncodecontrole overgeslagen.' }

if ($EditorOnly) {
    & (Join-Path $UE.Root 'Engine/Build/BatchFiles/Build.bat') MetropolisEditor Win64 Development "-Project=$UProject" -WaitMutex 2>&1 | Tee-Object -FilePath (Join-Path $Saved 'build-editor.log')
    if ($LASTEXITCODE -ne 0) { Err "Build mislukt (code $LASTEXITCODE): zie Saved\build-editor.log"; exit $LASTEXITCODE }
    Ok 'MetropolisEditor gebouwd'; exit 0
}

$Out = Join-Path $ProjectDir 'Build'
Say "Pakket bouwen ($Config, Win64) naar $Out\Windows ..."
$log = Join-Path $Saved 'package.log'
& (Join-Path $UE.Root 'Engine/Build/BatchFiles/RunUAT.bat') BuildCookRun "-project=$UProject" -noP4 -platform=Win64 "-clientconfig=$Config" `
    -build -cook -stage -pak -iostore -compressed -prereqs -archive "-archivedirectory=$Out" -unattended -utf8output 2>&1 | Tee-Object -FilePath $log
if ($LASTEXITCODE -ne 0) {
    Err "Pakket bouwen mislukt (code $LASTEXITCODE). De eerste foutregels:"
    Select-String -Path $log -Pattern 'Error|error ' | Select-Object -First 15 | ForEach-Object { Say "  $($_.Line)" }
    Hint 'Volledige uitvoer: Saved\package.log'
    exit $LASTEXITCODE
}
Ok "Klaar: $Out\Windows. Start met START-GAME-WINDOWS.bat"
exit 0
