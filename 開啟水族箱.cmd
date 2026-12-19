@echo off
setlocal
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0SmartAquariumIDE\launcher\start-aquarium.ps1"
if errorlevel 1 pause
