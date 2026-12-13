@echo off
setlocal
cd /d "%~dp0"
powershell.exe -NoProfile -Command "$ErrorActionPreference='Stop'; $idf=Get-Content -Raw (Join-Path $HOME '.espressif/esp_idf.json') | ConvertFrom-Json; $python=$idf.idfInstalled.($idf.idfSelectedId).python; if (!(Test-Path -LiteralPath $python)) {throw 'Use the ESP-IDF environment described in live/README.md'}; & $python .\live\console.py; exit $LASTEXITCODE"
pause
