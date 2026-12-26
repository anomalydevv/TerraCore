@echo off
setlocal
cd /d "%~dp0" || exit /b 1
if not exist "TerraCore.exe" goto missing
if not exist "assets\forge\foundry.bin" goto missing
if not exist "assets\forge\enamel.png" goto missing
".\TerraCore.exe" %*
exit /b %errorlevel%

:missing
echo TerraCore veya model dosyalari eksik. Oyun acilmadi.
echo Klasor: "%CD%"
pause
exit /b 1
