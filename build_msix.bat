@echo off
setlocal
cd /d "%~dp0"
echo [INFO] The old MSIX/CER build has been retired.
echo [INFO] This compatibility script now builds the direct EXE version.
call build_release.bat %1
exit /b %errorlevel%
