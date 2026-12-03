@echo off
rem Startet die RaceWheel-Desktop-App. Beim ersten Mal werden Electron und Co. installiert.
cd /d "%~dp0"
where npm >nul 2>nul
if errorlevel 1 (
  echo Node.js fehlt. Bitte von https://nodejs.org installieren und danach nochmal starten.
  start https://nodejs.org
  pause
  exit /b 1
)
if not exist node_modules\@electron\get (
  echo Installiere Abhaengigkeiten, das dauert ein paar Minuten ...
  call npm install
  if errorlevel 1 ( pause & exit /b 1 )
)
rem npm start richtet Electron bei Bedarf selbst ein (tools\ensure-electron.mjs)
call npm run demo
if errorlevel 1 pause
