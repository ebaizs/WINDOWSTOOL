#pragma once
#include "common.h"

constexpr UINT WM_TRANSLATOR_CONFIG_SAVED = WM_APP + 0x350;

struct TranslatorConfig {
    std::wstring key;
    std::wstring region;
};

bool LoadTranslatorConfig(TranslatorConfig& config);
bool SaveTranslatorConfig(const TranslatorConfig& config, std::wstring* error = nullptr);
void OpenTranslatorSettings(HWND owner);
bool TranslateMicrosoftText(const TranslatorConfig& config,
                            const std::wstring& sourceText,
                            const std::wstring& targetLanguage,
                            std::wstring& translatedText,
                            std::wstring& errorText);
