@echo off
setlocal
cd /d "%~dp0web"
if not exist dist\index.html (
  echo Build the controller first with npm run build in web.
  pause
  exit /b 1
)
echo Open http://localhost:5188/ in Chrome. Press Ctrl+C to stop.
call node_modules\.bin\vite.cmd preview --host localhost --port 5188 --strictPort
pause
