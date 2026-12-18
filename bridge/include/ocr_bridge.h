#pragma once
#include <windows.h>

#ifdef __cplusplus
extern "C" {
#endif

// Return contract:
//   > 0 : number of UTF-16 characters copied to output (excluding NUL)
//     0 : no text recognized
//   < 0 : HRESULT (for example, HRESULT_FROM_WIN32(ERROR_NOT_FOUND)
//         when no supported OCR language component is installed).
__declspec(dllexport) int __stdcall LinuoWindowsOcrRecognizePng(
    const unsigned char* pngData,
    unsigned int pngSize,
    wchar_t* output,
    unsigned int outputChars);

#ifdef __cplusplus
}
#endif
