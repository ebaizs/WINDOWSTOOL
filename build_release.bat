@echo off
setlocal EnableExtensions
cd /d "%~dp0"

echo [1/3] Building WINDOWS助手 with Windows native OCR linked into the main EXE...
call build_manual.bat /nopause
if errorlevel 1 goto failed

if not exist dist mkdir dist
if exist "dist\WINDOWS助手.exe" del /q "dist\WINDOWS助手.exe"
if exist "dist\WINDOWS助手_Setup.exe" del /q "dist\WINDOWS助手_Setup.exe"
copy /y app.exe "dist\WINDOWS助手.exe" >nul
if errorlevel 1 goto failed
if not exist "dist\WINDOWS助手.exe" goto failed

echo [2/3] Checking NSIS...
where makensis.exe >nul 2>nul
if errorlevel 1 (
  echo [ERROR] NSIS 3.x not found. Install NSIS and add makensis.exe to PATH.
  goto failed
)

echo [3/3] Building a single-file NSIS installer...
pushd packaging\nsis
makensis.exe /V3 /INPUTCHARSET UTF8 "WINDOWS助手_Setup.nsi"
if errorlevel 1 (popd & goto failed)
popd

if not exist "dist\WINDOWS助手_Setup.exe" goto failed
echo.
echo [OK] Portable app : dist\WINDOWS助手.exe
echo [OK] Installer    : dist\WINDOWS助手_Setup.exe
echo No MSIX, CER certificate, or separate OCR DLL is generated.
echo Windows.Media.Ocr is compiled directly into the main executable.
if /I not "%~1"=="/nopause" pause
exit /b 0

:failed
echo.
echo [ERROR] Build failed. Copy the complete error output.
if /I not "%~1"=="/nopause" pause
exit /b 1
