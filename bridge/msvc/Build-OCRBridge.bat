@echo off
setlocal
cd /d "%~dp0\..\.."

rem Locate Visual Studio Installer's vswhere.exe.
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" set "VSWHERE=%ProgramFiles%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" for %%I in (vswhere.exe) do set "VSWHERE=%%~$PATH:I"

if not defined VSWHERE (
    echo [ERROR] vswhere.exe was not found.
    echo Install Visual Studio 2022 Build Tools with:
    echo   Desktop development with C++
    echo   MSVC v143 x64/x86 build tools
    echo   Windows 10 or Windows 11 SDK
    echo Download: https://visualstudio.microsoft.com/visual-cpp-build-tools/
    exit /b 1
)
if not exist "%VSWHERE%" (
    echo [ERROR] vswhere.exe was not found at the detected location.
    echo Install Visual Studio 2022 Build Tools and the Windows SDK.
    exit /b 1
)

set "VSROOT="
for /f "usebackq tokens=*" %%I in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSROOT=%%I"
if not defined VSROOT (
    echo [ERROR] Visual Studio C++ x64 build tools were not detected.
    echo In Visual Studio Installer, modify the installation and select:
    echo   Desktop development with C++
    echo   MSVC v143 x64/x86 build tools
    echo   Windows 10 or Windows 11 SDK
    exit /b 1
)

if not exist "%VSROOT%\VC\Auxiliary\Build\vcvars64.bat" (
    echo [ERROR] vcvars64.bat was not found in the Visual Studio installation.
    exit /b 1
)
call "%VSROOT%\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 exit /b 1

if not exist "build\ocr" mkdir "build\ocr"
cl.exe /nologo /std:c++20 /EHsc /O2 /W3 /utf-8 /DUNICODE /D_UNICODE /DWIN32_LEAN_AND_MEAN /DNOMINMAX /DWINVER=0x0A00 /D_WIN32_WINNT=0x0A00 /MT /LD /I "bridge\include" "bridge\msvc\OcrBridge.cpp" /link /NOLOGO windowsapp.lib /OUT:"build\ocr\LinuoOcrBridge.dll" /IMPLIB:"build\ocr\LinuoOcrBridge.lib"
if errorlevel 1 (
    echo [ERROR] Failed to compile LinuoOcrBridge.dll.
    exit /b 1
)

echo [OK] Windows.Media.Ocr bridge built: build\ocr\LinuoOcrBridge.dll
exit /b 0
