@echo off
setlocal
set "RELAY_VALLEY=1"
call "%~dp0run.bat" %*
exit /b %errorlevel%
