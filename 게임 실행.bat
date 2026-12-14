@echo off
rem SEVEN SHADOWS launcher - double-click to start the game in your browser.
cd /d "%~dp0"
where npm >nul 2>nul
if errorlevel 1 (
  echo [ERROR] Node.js is not installed. Install it from https://nodejs.org and try again.
  pause
  exit /b 1
)
if not exist "node_modules\vite" (
  echo Installing dependencies - first run only...
  call npm install --no-audit --no-fund
  if errorlevel 1 (
    echo [ERROR] npm install failed.
    pause
    exit /b 1
  )
)
echo Starting SEVEN SHADOWS... the browser will open automatically.
echo Close this window to stop the game server.
call npx vite --open
pause
