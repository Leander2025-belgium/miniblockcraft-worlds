<#
.SYNOPSIS
  METROPOLIS: BEYOND LIMITS - first-time setup on Windows.
.DESCRIPTION
  Steps: hardware, Visual Studio 2022 (C++ game workload), git + LFS, Python, Unreal Engine detection,
  GenesisCore tests, static Unreal source check, CC0 assets, editor build, editor automation
  (materials, map, procedural city). Every step reports OK / LET OP / FOUT with what to do.
  Run from PowerShell:   powershell -ExecutionPolicy Bypass -File .\SETUP-WINDOWS.ps1
  STATUS: tested with PowerShell 7 on Linux against a stub engine, not yet on Windows.
.PARAMETER SkipAssets
  Do not download CC0 assets.
.PARAMETER SkipEditor
  Do not build the editor or run the editor automation.
#>
[CmdletBinding()]
param([switch]$SkipAssets, [switch]$SkipEditor)

. (Join-Path $PSScriptRoot 'Tools\scripts\Common.ps1')
Assert-Windows
Set-Location $ProjectDir
New-Item -ItemType Directory -Force -Path (Join-Path $ProjectDir 'Saved') | Out-Null
$Saved = Join-Path $ProjectDir 'Saved'
Say "METROPOLIS setup  ($([Environment]::OSVersion.VersionString))"
Say ''

# --- 1. hardware
if (-not [Environment]::Is64BitOperatingSystem) { Err 'Unreal Engine 5 vereist 64-bit Windows.'; Add-Result FAIL 'Besturingssysteem' '32-bit' }
else { Ok '64-bit Windows'; Add-Result OK 'Besturingssysteem' '64-bit' }
$ramGb = 0
# Rounded to the nearest GB: a "16 GB" machine reports about 15.9 GB (firmware/GPU reserve).
try { $ramGb = [math]::Round((Get-CimInstance Win32_ComputerSystem -ErrorAction Stop).TotalPhysicalMemory / 1GB) } catch {
    try { $ramGb = [math]::Round(((Get-Content /proc/meminfo -ErrorAction Stop | Select-String 'MemTotal') -replace '\D', '') / 1MB) } catch { }
}
if ($ramGb -eq 0) { Warn 'Werkgeheugen kon niet bepaald worden.'; Add-Result WARN 'Werkgeheugen' 'onbekend' }
elseif ($ramGb -lt 16) { Err "Werkgeheugen $ramGb GB: de editor heeft minstens 16 GB nodig (32 GB aanbevolen)."; Add-Result FAIL 'Werkgeheugen' "$ramGb GB" }
elseif ($ramGb -lt 32) { Warn "Werkgeheugen $ramGb GB: werkt, maar shaders compileren gaat traag."; Add-Result WARN 'Werkgeheugen' "$ramGb GB" }
else { Ok "Werkgeheugen $ramGb GB"; Add-Result OK 'Werkgeheugen' "$ramGb GB" }
$drive = [IO.DriveInfo]::new([IO.Path]::GetPathRoot($ProjectDir))
$freeGb = [math]::Floor($drive.AvailableFreeSpace / 1GB)
if ($freeGb -lt 100) { Warn "Vrije schijfruimte $freeGb GB: reken op 100+ GB."; Add-Result WARN 'Schijfruimte' "$freeGb GB vrij" }
else { Ok "Vrije schijfruimte $freeGb GB"; Add-Result OK 'Schijfruimte' "$freeGb GB vrij" }
try {
    $gpus = Get-CimInstance Win32_VideoController -ErrorAction Stop | ForEach-Object { $_.Name }
    Say "         GPU: $($gpus -join ', ')"
    if (-not ($gpus -match 'NVIDIA|AMD|Radeon|Arc')) { Warn 'Geen losse GPU herkend: Lumen/Nanite vragen een DX12-kaart (SM6).'; Add-Result WARN 'GPU' ($gpus -join ', ') }
    else { Add-Result OK 'GPU' ($gpus -join ', ') }
} catch { Add-Result SKIP 'GPU' 'niet uitleesbaar' }

# --- 2. Visual Studio
if ($OnWindows) {
    $vs = Find-VisualStudio
    if ($vs) { Ok "Visual Studio $($vs.Version) met C++ game-workload"; Add-Result OK 'Visual Studio' $vs.Version }
    else {
        Err 'Visual Studio 2022 met "Game development with C++" ontbreekt.'
        Hint 'Visual Studio Installer > Modify > vink "Game development with C++" en een Windows 10/11 SDK aan.'
        Add-Result FAIL 'Visual Studio' 'ontbreekt'
    }
} else { Warn 'Geen Windows: Visual Studio-controle overgeslagen (testmodus).'; Add-Result SKIP 'Visual Studio' 'testmodus' }

# --- 3. git + LFS
if (Get-Command git -ErrorAction SilentlyContinue) { Ok (git --version); Add-Result OK 'git' }
else { Err 'git ontbreekt.'; Hint 'winget install Git.Git'; Add-Result FAIL 'git' 'ontbreekt' }
if ((Get-Command git -ErrorAction SilentlyContinue) -and (git lfs version 2>$null)) {
    git lfs install --local *> $null
    git lfs pull *> $null
    if ($LASTEXITCODE -eq 0) { Ok 'Git LFS: bestanden opgehaald'; Add-Result OK 'Git LFS' }
    else { Warn 'git lfs pull mislukt (geen netwerk of geen LFS-bestanden op de server).'; Add-Result WARN 'Git LFS' 'pull mislukt' }
} else { Err 'Git LFS ontbreekt: Unreal-assets (.uasset/.umap) staan in LFS.'; Hint 'winget install GitHub.GitLFS ; git lfs install'; Add-Result FAIL 'Git LFS' 'ontbreekt' }

# --- 4. Python (python.exe or the py launcher)
$Python = $null
foreach ($cand in @('python', 'python3', 'py')) {
    if (Get-Command $cand -ErrorAction SilentlyContinue) {
        $v = & $cand -c 'import sys; print("%d.%d" % sys.version_info[:2])' 2>$null
        if ($LASTEXITCODE -eq 0 -and $v -and [version]$v -ge [version]'3.9') { $Python = $cand; break }
    }
}
if ($Python) { Ok "Python $(& $Python --version 2>&1)"; Add-Result OK 'Python' }
else { Err 'Python 3.9 of nieuwer ontbreekt.'; Hint 'winget install Python.Python.3.12  (Store-alias "python" werkt niet)'; Add-Result FAIL 'Python' 'ontbreekt' }

# --- 5. Unreal Engine
$want = Get-ProjectEngineVersion
$UE = Find-UnrealEngine
if ($UE -and $UE.Version -eq $want) { Ok "Unreal Engine $($UE.Version): $($UE.Root)"; Add-Result OK 'Unreal Engine' $UE.Version }
elseif ($UE) {
    Warn "Unreal Engine $($UE.Version) gevonden in $($UE.Root), het project verwacht $want."
    Hint "Installeer UE $want via de Epic Games Launcher, of rechtsklik Metropolis.uproject > Switch Unreal Engine version."
    Add-Result WARN 'Unreal Engine' "$($UE.Version) (verwacht $want)"
} else {
    Err "Unreal Engine $want niet gevonden."
    Hint "Installeer UE $want via de Epic Games Launcher (Unreal Engine > Library > +)."
    Hint "Staat de engine elders? `$env:UE_ROOT='D:\Epic Games\UE_$want'; .\SETUP-WINDOWS.ps1"
    Add-Result FAIL 'Unreal Engine' 'niet gevonden'
}

# --- 6. GenesisCore tests
if (Get-Command cmake -ErrorAction SilentlyContinue) {
    $b = Join-Path $Saved 'CoreTests'
    $log = Join-Path $Saved 'core-tests.log'
    & cmake -S (Join-Path $ProjectDir 'Tests/Core') -B $b *> $log
    if ($LASTEXITCODE -eq 0) { & cmake --build $b --config Release --parallel *>> $log }
    if ($LASTEXITCODE -eq 0) { & ctest --test-dir $b -C Release --output-on-failure *>> $log }
    if ($LASTEXITCODE -eq 0) { Ok 'GenesisCore-tests geslaagd'; Add-Result OK 'GenesisCore-tests' }
    else { Err "GenesisCore-tests mislukt: zie $log"; Add-Result FAIL 'GenesisCore-tests' 'zie Saved\core-tests.log' }
} else { Warn 'cmake ontbreekt: kerntests overgeslagen (Visual Studio levert cmake mee in de Developer PowerShell).'; Add-Result SKIP 'GenesisCore-tests' 'geen cmake' }

# --- 7. static Unreal source check
if ($Python) {
    $out = & $Python (Join-Path $ProjectDir 'Tools/validate_unreal_source.py') 2>&1
    $out | Set-Content (Join-Path $Saved 'validate.log')
    if ($LASTEXITCODE -eq 0) { Ok "Broncodecontrole: $($out | Select-Object -Last 1)"; Add-Result OK 'Broncodecontrole' ($out | Select-Object -Last 1) }
    else { Err 'Broncodecontrole vond problemen:'; $out | ForEach-Object { Say "         $_" }; Add-Result FAIL 'Broncodecontrole' 'zie Saved\validate.log' }
} else { Add-Result SKIP 'Broncodecontrole' 'geen Python' }

# --- 8. CC0 assets
if ($SkipAssets) { Add-Result SKIP 'CC0-assets' '-SkipAssets' }
elseif (-not $Python) { Add-Result SKIP 'CC0-assets' 'geen Python' }
else {
    & $Python (Join-Path $ProjectDir 'Tools/assets/fetch_assets.py')
    if ($LASTEXITCODE -eq 0) { Ok 'CC0-assets gedownload en geregistreerd (Docs\02b-gedownloade-assets.md)'; Add-Result OK 'CC0-assets' }
    else { Warn 'Niet alle CC0-assets konden worden gedownload. De setup gaat door.'; Add-Result WARN 'CC0-assets' 'deels mislukt' }
}

# --- 9 + 10. editor build and automation
if ($SkipEditor) { Add-Result SKIP 'Editor bouwen' '-SkipEditor'; Add-Result SKIP 'Editorautomatisering' '-SkipEditor' }
elseif (-not $UE) { Add-Result SKIP 'Editor bouwen' 'geen engine'; Add-Result SKIP 'Editorautomatisering' 'geen engine' }
else {
    Say ''; Say 'Editor bouwen (eerste keer: 10-40 minuten)...'
    $buildLog = Join-Path $Saved 'build-editor.log'
    & (Join-Path $UE.Root 'Engine/Build/BatchFiles/Build.bat') MetropolisEditor Win64 Development "-Project=$UProject" -WaitMutex 2>&1 | Tee-Object -FilePath $buildLog
    if ($LASTEXITCODE -eq 0) {
        Ok 'MetropolisEditor gebouwd'; Add-Result OK 'Editor bouwen'
        Say 'Editorautomatisering (materialen, kaart, procedurele stad)...'
        $report = Join-Path $Saved 'genesis_setup_report.txt'
        Remove-Item $report -ErrorAction SilentlyContinue
        $env:GENESIS_QUIT = '1'
        & (Get-EditorBinary $UE.Root) $UProject "-ExecutePythonScript=$(Join-Path $ProjectDir 'Tools/Editor/genesis_setup.py')" -unattended -nosplash -nop4 *> (Join-Path $Saved 'editor-automation.log')
        Remove-Item Env:GENESIS_QUIT
        if (Test-Path $report) {
            Get-Content $report | ForEach-Object { Say "         $_" }
            if (Select-String -Path $report -Pattern '^FAILED' -Quiet) { Add-Result FAIL 'Editorautomatisering' 'zie Saved\editor-automation.log' }
            else { Add-Result OK 'Editorautomatisering' }
        } else { Err 'De editor schreef geen rapport: zie Saved\editor-automation.log'; Add-Result FAIL 'Editorautomatisering' 'geen rapport' }
    } else {
        Err 'De build van MetropolisEditor is mislukt. De eerste foutregels:'
        Select-String -Path $buildLog -Pattern 'error' | Select-Object -First 15 | ForEach-Object { Say "         $($_.Line)" }
        Hint 'De Unreal-laag is nog nooit gecompileerd (zie Docs\03-handmatige-stappen.md); stuur Saved\build-editor.log mee bij een vraag.'
        Add-Result FAIL 'Editor bouwen' 'zie Saved\build-editor.log'; Add-Result SKIP 'Editorautomatisering' 'build mislukt'
    }
}

Show-Summary
if ($FailedRequired) { Say ''; Err 'Setup niet volledig: los de FOUT-regels op en draai het script opnieuw.'; exit 1 }
Say ''; Ok 'Setup klaar. Start met START-GAME-WINDOWS.bat of open Metropolis.uproject.'
exit 0
