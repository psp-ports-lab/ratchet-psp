@echo off
chcp 65001 >nul
title Ratchet ^& Clank for PSP
powershell -NoProfile -ExecutionPolicy Bypass -STA -File "%~dp0psp\windows\setup.ps1" %*
echo.
pause
