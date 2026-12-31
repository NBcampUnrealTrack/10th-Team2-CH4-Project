@echo off
set "BALANCE_SCRIPT=%~dp0files\BalanceEditor.ps1"
powershell -NoProfile -Command "Start-Process powershell -WindowStyle Hidden -ArgumentList ('-NoProfile -ExecutionPolicy Bypass -File \"{0}\"' -f $env:BALANCE_SCRIPT)"
