@echo off
rem METROPOLIS: BEYOND LIMITS - start the game on Windows (double-click).
rem Uses the packaged build from BUILD-WINDOWS.ps1 when present, otherwise the editor in game mode.
rem   START-GAME-WINDOWS.bat [-Editor] [-GraphicsProfile Laag^|Gemiddeld^|Hoog^|Ultra^|Filmisch]
rem STATUS: the PowerShell part is tested on Linux with a stub engine; this .bat is not yet run on Windows.
setlocal
cd /d "%~dp0"
set "PS=powershell.exe"
where pwsh.exe >nul 2>nul && set "PS=pwsh.exe"
%PS% -NoProfile -ExecutionPolicy Bypass -File "%~dp0Tools\scripts\Start-Game.ps1" %*
set "RC=%ERRORLEVEL%"
if not "%RC%"=="0" (
  echo.
  echo Het spel kon niet starten ^(code %RC%^). Zie de meldingen hierboven.
  pause
)
endlocal & exit /b %RC%
