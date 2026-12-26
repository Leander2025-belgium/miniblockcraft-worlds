# Shared helpers for SETUP-WINDOWS.ps1, BUILD-WINDOWS.ps1 and START-GAME-WINDOWS.bat (dot-sourced).
# Tested with PowerShell 7 on Linux (detection logic, parsing); not yet run on Windows.
Set-StrictMode -Version 3.0

$script:ProjectDir = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
$script:UProject = Join-Path $script:ProjectDir 'Metropolis.uproject'
$script:StepResults = New-Object System.Collections.Generic.List[object]
$script:FailedRequired = $false
# Windows PowerShell 5.1 has no $IsWindows (and StrictMode turns an unknown variable into an error).
$script:OnWindows = ($env:OS -eq 'Windows_NT') -or [bool](Get-Variable -Name IsWindows -ValueOnly -ErrorAction SilentlyContinue)

function Say([string]$Text) { Write-Host $Text }
function Ok([string]$Text) { Write-Host '[OK]     ' -ForegroundColor Green -NoNewline; Write-Host $Text }
function Warn([string]$Text) { Write-Host '[LET OP] ' -ForegroundColor Yellow -NoNewline; Write-Host $Text }
function Err([string]$Text) { Write-Host '[FOUT]   ' -ForegroundColor Red -NoNewline; Write-Host $Text }
function Hint([string]$Text) { Write-Host "         -> $Text" -ForegroundColor DarkGray }

function Add-Result([ValidateSet('OK', 'WARN', 'FAIL', 'SKIP')][string]$Status, [string]$Name, [string]$Detail = '') {
    $script:StepResults.Add([pscustomobject]@{ Status = $Status; Name = $Name; Detail = $Detail })
    if ($Status -eq 'FAIL') { $script:FailedRequired = $true }
}

function Show-Summary {
    Say ''
    Say '==== Samenvatting'
    foreach ($r in $script:StepResults) { Say ('  {0,-5} {1,-34} {2}' -f $r.Status, $r.Name, $r.Detail) }
}

function Get-ProjectEngineVersion {
    (Get-Content -Raw $script:UProject | ConvertFrom-Json).EngineAssociation
}

function Get-EngineVersionOf([string]$Root) {
    $f = Join-Path $Root 'Engine/Build/Build.version'
    if (-not (Test-Path $f)) { return '' }
    $d = Get-Content -Raw $f | ConvertFrom-Json
    return '{0}.{1}' -f $d.MajorVersion, $d.MinorVersion
}

# Returns the engine root: $env:UE_ROOT, the Epic launcher's install list, the registry, default folders.
function Find-UnrealEngine {
    $want = Get-ProjectEngineVersion
    $candidates = New-Object System.Collections.Generic.List[string]
    if ($env:UE_ROOT) { $candidates.Add($env:UE_ROOT) }
    $programData = if ($env:ProgramData) { $env:ProgramData } else { 'C:\ProgramData' }
    $dat = if ($env:GENESIS_LAUNCHER_DAT) { $env:GENESIS_LAUNCHER_DAT } else { Join-Path $programData 'Epic\UnrealEngineLauncher\LauncherInstalled.dat' }
    if (Test-Path $dat) {
        try {
            foreach ($e in (Get-Content -Raw $dat | ConvertFrom-Json).InstallationList) {
                if ("$($e.AppName)" -like 'UE_*' -and $e.InstallLocation) { $candidates.Add($e.InstallLocation) }
            }
        } catch { Warn "LauncherInstalled.dat kon niet gelezen worden: $_" }
    }
    if ($OnWindows) {
        foreach ($key in Get-ChildItem 'HKLM:\SOFTWARE\EpicGames\Unreal Engine' -ErrorAction SilentlyContinue) {
            $dir = (Get-ItemProperty $key.PSPath -ErrorAction SilentlyContinue).InstalledDirectory
            if ($dir) { $candidates.Add($dir) }
        }
        foreach ($base in @($env:ProgramFiles, 'D:\Program Files', 'D:\Epic Games', 'C:\Epic Games')) {
            if ($base) { Get-ChildItem (Join-Path $base 'Epic Games') -Directory -Filter 'UE_5.*' -ErrorAction SilentlyContinue | ForEach-Object { $candidates.Add($_.FullName) } }
        }
    }
    if ($env:GENESIS_EXTRA_ENGINE_DIRS) { $env:GENESIS_EXTRA_ENGINE_DIRS -split [IO.Path]::PathSeparator | ForEach-Object { $candidates.Add($_) } }

    $best = $null; $bestV = [version]'0.0'
    foreach ($c in $candidates) {
        if (-not (Test-Path (Join-Path $c 'Engine/Build/BatchFiles/Build.bat'))) { continue }
        $v = Get-EngineVersionOf $c
        if ($v -eq $want) { return [pscustomobject]@{ Root = $c; Version = $v } }
        if ($v -and [version]$v -gt $bestV) { $best = $c; $bestV = [version]$v }
    }
    if ($best) { return [pscustomobject]@{ Root = $best; Version = $bestV.ToString() } }
    return $null
}

function Get-EditorBinary([string]$EngineRoot) { Join-Path $EngineRoot 'Engine/Binaries/Win64/UnrealEditor.exe' }

function Assert-Windows {
    if (-not $OnWindows -and $env:GENESIS_ALLOW_NON_WINDOWS -ne '1') {
        Err 'Dit script is voor Windows. Gebruik op een Mac SETUP-MAC.sh / BUILD-MAC.sh / START-GAME-MAC.command.'
        exit 2
    }
}

function Find-VisualStudio {
    $vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
    if (-not ${env:ProgramFiles(x86)} -or -not (Test-Path $vswhere)) { return $null }
    $path = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Workload.NativeGame Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if (-not $path) { return $null }
    $ver = & $vswhere -latest -products * -property catalog_productDisplayVersion
    return [pscustomobject]@{ Path = $path; Version = $ver }
}

# Python 3.9+ as python, python3 or the py launcher. The Microsoft Store alias "python" exists as a command but
# does not run Python, so each candidate is actually started. No double quotes in the argument: Windows
# PowerShell 5.1 strips them when calling native programs.
function Find-Python {
    foreach ($cand in @('python', 'python3', 'py')) {
        if (-not (Get-Command $cand -ErrorAction SilentlyContinue)) { continue }
        $v = & $cand -c 'import sys; print(sys.version_info[0] * 100 + sys.version_info[1])' 2>$null
        if ($LASTEXITCODE -eq 0 -and "$v" -match '^\d+$' -and [int]"$v" -ge 309) { return $cand }
    }
    return $null
}
