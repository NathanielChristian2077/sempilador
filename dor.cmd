@echo off
setlocal DisableDelayedExpansion
python.exe "%~dp0dor" %*
exit /b %errorlevel%
