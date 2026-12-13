@echo off
setlocal
cd /d "%~dp0firmware"
powershell.exe -NoProfile -Command "$ErrorActionPreference='Stop'; $idf=Get-Content -Raw (Join-Path $HOME '.espressif/esp_idf.json') | ConvertFrom-Json; $python=$idf.idfInstalled.($idf.idfSelectedId).python; & $python .\flash_production.py; exit $LASTEXITCODE"
pause
