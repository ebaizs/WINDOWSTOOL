#pragma once
#include "common.h"

// OCR line geometry is mapped back to the source image's pixel coordinates.
struct WindowsOcrLine {
    std::wstring text;
    float x = 0.0f;
    float y = 0.0f;
    float width = 0.0f;
    float height = 0.0f;
};

struct WindowsOcrResult {
    std::wstring text;
    std::wstring error;
    std::vector<WindowsOcrLine> lines;
    uint32_t imageWidth = 0;
    uint32_t imageHeight = 0;
};

// Windows.Media.Ocr is called in-process; no external OCR DLL or model is needed.
WindowsOcrResult RecognizeWindowsOcrPng(const std::vector<BYTE>& pngData);
