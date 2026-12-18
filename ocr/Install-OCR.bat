@echo off
setlocal
cd /d "%~dp0\.."
echo.
echo WINDOWS助手 uses the Windows built-in Windows.Media.Ocr API.
echo No Tesseract, external OCR DLL, or model download is required.
echo.
echo If OCR reports that no language is available, install the Windows OCR
echo optional feature for Chinese (Simplified), Chinese (Traditional), or English.
echo See Windows Settings - Time and language - Language and region - Language options.
echo.
pause
