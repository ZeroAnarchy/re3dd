@echo off
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0tools\Update-3DD.ps1" %*
exit /b %errorlevel%
