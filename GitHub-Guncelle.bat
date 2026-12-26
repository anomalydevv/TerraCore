@echo off
setlocal
cd /d "%~dp0" || exit /b 1
python -X utf8 tools\publish.py %*
set "result=%errorlevel%"
if not "%result%"=="0" echo Islem tamamlanamadi. Yukaridaki hatayi kontrol edin.
if "%~1"=="" pause
exit /b %result%
