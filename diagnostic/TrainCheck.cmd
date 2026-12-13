@echo off
setlocal
cd /d "%~dp0"
powershell.exe -NoProfile -Command "$ErrorActionPreference='Stop'; $idf=Get-Content -Raw (Join-Path $HOME '.espressif/esp_idf.json') | ConvertFrom-Json; $python=$idf.idfInstalled.($idf.idfSelectedId).python; if (!(Test-Path -LiteralPath $python)) {throw 'Use the ESP-IDF terminal instructions in diagnostic/README.md'}; & $python .\train_check.py; exit $LASTEXITCODE"
pause
