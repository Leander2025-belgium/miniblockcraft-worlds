# Called by START-GAME-WINDOWS.bat. Uses the packaged build from BUILD-WINDOWS.ps1 when present,
# otherwise the editor in game mode. STATUS: tested with PowerShell 7 on Linux (stub engine), not on Windows.
[CmdletBinding()]
param([switch]$Editor, [ValidateSet('', 'Laag', 'Gemiddeld', 'Hoog', 'Ultra', 'Filmisch')][string]$GraphicsProfile = '', [string[]]$Extra = @())

. (Join-Path $PSScriptRoot 'Common.ps1')
Assert-Windows
Set-Location $ProjectDir
$args2 = @($Extra)
if ($GraphicsProfile) { $args2 += "-GenesisProfile=$GraphicsProfile" }

$exe = @('Build\Windows\Metropolis.exe', 'Build\WindowsNoEditor\Metropolis.exe') | ForEach-Object { Join-Path $ProjectDir $_ } | Where-Object { Test-Path $_ } | Select-Object -First 1
if ($exe -and -not $Editor) {
    Ok "Start pakket: $exe"
    & $exe @args2
    exit $LASTEXITCODE
}

$UE = Find-UnrealEngine
if (-not $UE) { Err 'Geen gebouwd spel en geen Unreal Engine gevonden.'; Hint 'Draai eerst SETUP-WINDOWS.ps1 (en voor een los spel BUILD-WINDOWS.ps1).'; exit 1 }
if (-not (Test-Path (Join-Path $ProjectDir 'Binaries\Win64'))) { Err 'De C++-modules zijn nog niet gebouwd.'; Hint 'Draai SETUP-WINDOWS.ps1 of BUILD-WINDOWS.ps1 -EditorOnly'; exit 1 }
Ok "Start via de editor in spelmodus ($($UE.Root))"
& (Get-EditorBinary $UE.Root) $UProject -game -windowed -ResX=1920 -ResY=1080 @args2
exit $LASTEXITCODE
