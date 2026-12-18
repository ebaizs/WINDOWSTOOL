#pragma once
#include "windows_ocr.h"

// Primary local PP-OCRv6 Tiny engine hosted in a persistent .NET worker process.
WindowsOcrResult RecognizePpOcrPng(const std::vector<BYTE>& pngData);

// PP-OCRv6 is preferred; Windows.Media.Ocr remains the automatic fallback.
WindowsOcrResult RecognizePreferredOcrPng(const std::vector<BYTE>& pngData);
