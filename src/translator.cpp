#include "translator.h"
#include <windows.h>
#include <winhttp.h>
#include <wincrypt.h>
#include <filesystem>
#include <string>
#include <vector>
#include <algorithm>
#include <cwctype>
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <new>
#include <system_error>

namespace {
constexpr wchar_t SETTINGS_CLASS[] = L"LinuoTranslatorSettingsWindow";
constexpr int ID_KEY_EDIT = 8101;
constexpr int ID_REGION_EDIT = 8102;
constexpr int ID_SAVE = 8103;
constexpr int ID_CANCEL = 8104;
static HWND g_settingsWindow = nullptr;

struct SettingsState {
    HWND keyEdit = nullptr;
    HWND regionEdit = nullptr;
};

static std::wstring TranslatorConfigPath() {
    std::wstring dir = LocalAppDataPath() + L"\\LinuoClipboard";
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    return dir + L"\\translator.dat";
}

static std::wstring GetControlText(HWND hwnd) {
    const int length = hwnd ? GetWindowTextLengthW(hwnd) : 0;
    std::wstring value(static_cast<size_t>(std::max(0, length)) + 1, L'\0');
    if (length > 0) GetWindowTextW(hwnd, value.data(), length + 1);
    value.resize(static_cast<size_t>(std::max(0, length)));
    return value;
}

static std::wstring Trim(std::wstring value) {
    while (!value.empty() && iswspace(value.front())) value.erase(value.begin());
    while (!value.empty() && iswspace(value.back())) value.pop_back();
    return value;
}

static void AppendUtf8(std::string& out, uint32_t cp) {
    if (cp <= 0x7F) out.push_back(static_cast<char>(cp));
    else if (cp <= 0x7FF) {
        out.push_back(static_cast<char>(0xC0 | (cp >> 6)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else if (cp <= 0xFFFF) {
        out.push_back(static_cast<char>(0xE0 | (cp >> 12)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else if (cp <= 0x10FFFF) {
        out.push_back(static_cast<char>(0xF0 | (cp >> 18)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    }
}

static std::string JsonEscape(const std::wstring& value) {
    const std::string utf8 = WideToUtf8(value);
    std::string out;
    out.reserve(utf8.size() + 16);
    for (unsigned char ch : utf8) {
        switch (ch) {
        case '"': out += "\\\""; break;
        case '\\': out += "\\\\"; break;
        case '\b': out += "\\b"; break;
        case '\f': out += "\\f"; break;
        case '\n': out += "\\n"; break;
        case '\r': out += "\\r"; break;
        case '\t': out += "\\t"; break;
        default:
            if (ch < 0x20) {
                char escaped[7]{};
                std::snprintf(escaped, sizeof(escaped), "\\u%04X", ch);
                out += escaped;
            } else out.push_back(static_cast<char>(ch));
        }
    }
    return out;
}

static bool ParseJsonString(const std::string& json, size_t quotePos,
                            std::wstring& value, size_t* endPos = nullptr) {
    if (quotePos >= json.size() || json[quotePos] != '"') return false;
    std::string utf8;
    for (size_t i = quotePos + 1; i < json.size(); ++i) {
        unsigned char ch = static_cast<unsigned char>(json[i]);
        if (ch == '"') {
            value = Utf8ToWide(utf8);
            if (endPos) *endPos = i + 1;
            return true;
        }
        if (ch != '\\') {
            utf8.push_back(static_cast<char>(ch));
            continue;
        }
        if (++i >= json.size()) return false;
        switch (json[i]) {
        case '"': utf8.push_back('"'); break;
        case '\\': utf8.push_back('\\'); break;
        case '/': utf8.push_back('/'); break;
        case 'b': utf8.push_back('\b'); break;
        case 'f': utf8.push_back('\f'); break;
        case 'n': utf8.push_back('\n'); break;
        case 'r': utf8.push_back('\r'); break;
        case 't': utf8.push_back('\t'); break;
        case 'u': {
            if (i + 4 >= json.size()) return false;
            uint32_t cp = 0;
            for (int k = 1; k <= 4; ++k) {
                const char h = json[i + k];
                cp <<= 4;
                if (h >= '0' && h <= '9') cp |= static_cast<uint32_t>(h - '0');
                else if (h >= 'a' && h <= 'f') cp |= static_cast<uint32_t>(h - 'a' + 10);
                else if (h >= 'A' && h <= 'F') cp |= static_cast<uint32_t>(h - 'A' + 10);
                else return false;
            }
            i += 4;
            if (cp >= 0xD800 && cp <= 0xDBFF && i + 6 < json.size() &&
                json[i + 1] == '\\' && json[i + 2] == 'u') {
                uint32_t low = 0;
                bool valid = true;
                for (int k = 3; k <= 6; ++k) {
                    const char h = json[i + k];
                    low <<= 4;
                    if (h >= '0' && h <= '9') low |= static_cast<uint32_t>(h - '0');
                    else if (h >= 'a' && h <= 'f') low |= static_cast<uint32_t>(h - 'a' + 10);
                    else if (h >= 'A' && h <= 'F') low |= static_cast<uint32_t>(h - 'A' + 10);
                    else { valid = false; break; }
                }
                if (valid && low >= 0xDC00 && low <= 0xDFFF) {
                    cp = 0x10000 + (((cp - 0xD800) << 10) | (low - 0xDC00));
                    i += 6;
                }
            }
            AppendUtf8(utf8, cp);
            break;
        }
        default: return false;
        }
    }
    return false;
}

static bool ExtractJsonString(const std::string& json, const std::string& key,
                              std::wstring& value) {
    const size_t keyPos = json.find("\"" + key + "\"");
    if (keyPos == std::string::npos) return false;
    const size_t colon = json.find(':', keyPos + key.size() + 2);
    if (colon == std::string::npos) return false;
    const size_t quote = json.find('"', colon + 1);
    if (quote == std::string::npos) return false;
    return ParseJsonString(json, quote, value);
}

static bool ReadHttpBody(HINTERNET request, std::string& body) {
    body.clear();
    DWORD available = 0;
    for (;;) {
        if (!WinHttpQueryDataAvailable(request, &available)) return false;
        if (available == 0) break;
        if (body.size() + available > 8 * 1024 * 1024) return false;
        const size_t oldSize = body.size();
        body.resize(oldSize + available);
        DWORD read = 0;
        if (!WinHttpReadData(request, body.data() + oldSize, available, &read)) return false;
        body.resize(oldSize + read);
        if (read == 0) break;
    }
    return true;
}

static bool TranslateOneRequest(const TranslatorConfig& config,
                                const std::wstring& source,
                                const std::wstring& target,
                                std::wstring& translated,
                                std::wstring& error) {
    const std::string payload = "[{\"Text\":\"" + JsonEscape(source) + "\"}]";
    HINTERNET session = WinHttpOpen(L"WINDOWS助手/2.1.5", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                                    WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!session) {
        error = L"无法初始化 Windows 网络组件（WinHTTP）。";
        return false;
    }
    WinHttpSetTimeouts(session, 10000, 10000, 15000, 30000);
    HINTERNET connection = WinHttpConnect(session, L"api.cognitive.microsofttranslator.com",
                                          INTERNET_DEFAULT_HTTPS_PORT, 0);
    if (!connection) {
        error = L"无法连接 Microsoft Translator 服务。";
        WinHttpCloseHandle(session);
        return false;
    }

    std::wstring path = L"/translate?api-version=3.0&to=" + target;
    HINTERNET request = WinHttpOpenRequest(connection, L"POST", path.c_str(), nullptr,
        WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE);
    if (!request) {
        error = L"无法创建 Microsoft Translator 请求。";
        WinHttpCloseHandle(connection);
        WinHttpCloseHandle(session);
        return false;
    }

    auto safeHeaderValue = [](std::wstring value) {
        value.erase(std::remove(value.begin(), value.end(), L'\r'), value.end());
        value.erase(std::remove(value.begin(), value.end(), L'\n'), value.end());
        return value;
    };
    std::wstring headers = L"Ocp-Apim-Subscription-Key: " + safeHeaderValue(config.key) + L"\r\n";
    if (!config.region.empty()) headers += L"Ocp-Apim-Subscription-Region: " + safeHeaderValue(config.region) + L"\r\n";
    headers += L"Content-Type: application/json; charset=UTF-8\r\n";
    bool ok = WinHttpAddRequestHeaders(request, headers.c_str(), static_cast<DWORD>(headers.size()),
                                       WINHTTP_ADDREQ_FLAG_ADD | WINHTTP_ADDREQ_FLAG_REPLACE) != FALSE;
    if (ok) {
        ok = WinHttpSendRequest(request, WINHTTP_NO_ADDITIONAL_HEADERS, 0,
            const_cast<char*>(payload.data()), static_cast<DWORD>(payload.size()),
            static_cast<DWORD>(payload.size()), 0) != FALSE;
    }
    if (ok) ok = WinHttpReceiveResponse(request, nullptr) != FALSE;

    DWORD status = 0;
    DWORD statusSize = sizeof(status);
    if (ok && !WinHttpQueryHeaders(request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
            WINHTTP_HEADER_NAME_BY_INDEX, &status, &statusSize, WINHTTP_NO_HEADER_INDEX)) {
        ok = false;
    }

    std::string response;
    if (ok) ok = ReadHttpBody(request, response);
    if (ok && status >= 200 && status < 300) {
        const size_t translationsPos = response.find("\"translations\"");
        const size_t textPos = translationsPos == std::string::npos
            ? std::string::npos : response.find("\"text\"", translationsPos);
        if (textPos == std::string::npos) {
            error = L"Microsoft Translator 已返回响应，但没有找到译文。";
            ok = false;
        } else {
            const size_t colon = response.find(':', textPos);
            const size_t quote = colon == std::string::npos ? std::string::npos : response.find('"', colon + 1);
            if (quote == std::string::npos || !ParseJsonString(response, quote, translated)) {
                error = L"无法解析 Microsoft Translator 返回的译文。";
                ok = false;
            }
        }
    } else if (ok) {
        std::wstring serverMessage;
        if (ExtractJsonString(response, "message", serverMessage) && !serverMessage.empty()) {
            error = L"Microsoft Translator 请求失败（HTTP " + std::to_wstring(status) + L"）：\r\n" + serverMessage;
        } else {
            error = L"Microsoft Translator 请求失败，HTTP 状态码：" + std::to_wstring(status) + L"。";
        }
        ok = false;
    } else {
        error = L"网络请求失败，Windows 错误码：" + std::to_wstring(GetLastError()) + L"。请检查网络连接和代理设置。";
    }

    WinHttpCloseHandle(request);
    WinHttpCloseHandle(connection);
    WinHttpCloseHandle(session);
    return ok;
}

static LRESULT CALLBACK SettingsWndProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) {
    auto* state = reinterpret_cast<SettingsState*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    switch (message) {
    case WM_NCCREATE: {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(cs->lpCreateParams));
        return TRUE;
    }
    case WM_CREATE: {
        state = reinterpret_cast<SettingsState*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
        HFONT font = static_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT));
        CreateWindowExW(0, L"STATIC", L"Microsoft Translator 订阅密钥", WS_CHILD | WS_VISIBLE,
            18, 18, 380, 22, hwnd, nullptr, GetModuleHandleW(nullptr), nullptr);
        state->keyEdit = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL | ES_PASSWORD,
            18, 43, 390, 28, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(ID_KEY_EDIT)),
            GetModuleHandleW(nullptr), nullptr);
        CreateWindowExW(0, L"STATIC", L"资源区域（单服务 Global 资源可留空；区域/多服务资源必填）",
            WS_CHILD | WS_VISIBLE, 18, 83, 390, 22, hwnd, nullptr, GetModuleHandleW(nullptr), nullptr);
        state->regionEdit = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL,
            18, 108, 390, 28, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(ID_REGION_EDIT)),
            GetModuleHandleW(nullptr), nullptr);
        CreateWindowExW(0, L"STATIC",
            L"密钥使用 Windows DPAPI 加密保存在当前 Windows 用户配置中，不会写入程序或日志。",
            WS_CHILD | WS_VISIBLE, 18, 146, 390, 38, hwnd, nullptr, GetModuleHandleW(nullptr), nullptr);
        HWND save = CreateWindowExW(0, L"BUTTON", L"保存",
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON,
            238, 194, 78, 30, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(ID_SAVE)),
            GetModuleHandleW(nullptr), nullptr);
        HWND cancel = CreateWindowExW(0, L"BUTTON", L"取消",
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
            328, 194, 78, 30, hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(ID_CANCEL)),
            GetModuleHandleW(nullptr), nullptr);
        for (HWND control : { state->keyEdit, state->regionEdit, save, cancel })
            SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
        CreateWindowExW(0, L"STATIC", L"目标语言已默认设置为中文（简体）。",
            WS_CHILD | WS_VISIBLE, 18, 188, 205, 28, hwnd, nullptr, GetModuleHandleW(nullptr), nullptr);
        TranslatorConfig config;
        if (LoadTranslatorConfig(config)) {
            SetWindowTextW(state->keyEdit, config.key.c_str());
            SetWindowTextW(state->regionEdit, config.region.c_str());
        }
        return 0;
    }
    case WM_COMMAND:
        if (LOWORD(wParam) == ID_SAVE) {
            if (!state) return 0;
            TranslatorConfig config;
            config.key = Trim(GetControlText(state->keyEdit));
            config.region = Trim(GetControlText(state->regionEdit));
            std::wstring error;
            if (!SaveTranslatorConfig(config, &error)) {
                MessageBoxW(hwnd, error.c_str(), L"翻译设置", MB_OK | MB_ICONWARNING);
                return 0;
            }
            HWND owner = GetWindow(hwnd, GW_OWNER);
            MessageBoxW(hwnd, L"Microsoft Translator 设置已安全保存。", L"翻译设置", MB_OK | MB_ICONINFORMATION);
            DestroyWindow(hwnd);
            if (owner && IsWindow(owner)) PostMessageW(owner, WM_TRANSLATOR_CONFIG_SAVED, 0, 0);
            return 0;
        }
        if (LOWORD(wParam) == ID_CANCEL) { DestroyWindow(hwnd); return 0; }
        break;
    case WM_CLOSE: DestroyWindow(hwnd); return 0;
    case WM_DESTROY:
        delete state;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
        g_settingsWindow = nullptr;
        return 0;
    }
    return DefWindowProcW(hwnd, message, wParam, lParam);
}
} // namespace

bool LoadTranslatorConfig(TranslatorConfig& config) {
    config = {};
    const std::wstring path = TranslatorConfigPath();
    HANDLE file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                              FILE_ATTRIBUTE_HIDDEN, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    const DWORD fileSize = GetFileSize(file, nullptr);
    if (fileSize == INVALID_FILE_SIZE || fileSize == 0 || fileSize > 65536) {
        CloseHandle(file);
        return false;
    }
    std::vector<BYTE> encrypted(fileSize);
    DWORD read = 0;
    const bool readOk = ReadFile(file, encrypted.data(), fileSize, &read, nullptr) && read == fileSize;
    CloseHandle(file);
    if (!readOk) return false;

    DATA_BLOB input{ static_cast<DWORD>(encrypted.size()), encrypted.data() };
    DATA_BLOB output{};
    if (!CryptUnprotectData(&input, nullptr, nullptr, nullptr, nullptr,
                            CRYPTPROTECT_UI_FORBIDDEN, &output)) return false;
    std::wstring value;
    if (output.cbData >= sizeof(wchar_t) && output.cbData % sizeof(wchar_t) == 0)
        value.assign(reinterpret_cast<const wchar_t*>(output.pbData), output.cbData / sizeof(wchar_t));
    if (output.pbData) {
        SecureZeroMemory(output.pbData, output.cbData);
        LocalFree(output.pbData);
    }
    const size_t separator = value.find(L'\n');
    if (separator == std::wstring::npos) return false;
    config.key = value.substr(0, separator);
    config.region = value.substr(separator + 1);
    return !config.key.empty();
}

bool SaveTranslatorConfig(const TranslatorConfig& config, std::wstring* error) {
    const std::wstring key = Trim(config.key);
    const std::wstring region = Trim(config.region);
    if (key.empty()) {
        if (error) *error = L"请输入 Microsoft Translator 订阅密钥。";
        return false;
    }
    const std::wstring value = key + L"\n" + region;
    DATA_BLOB input{ static_cast<DWORD>(value.size() * sizeof(wchar_t)),
                     reinterpret_cast<BYTE*>(const_cast<wchar_t*>(value.data())) };
    DATA_BLOB output{};
    if (!CryptProtectData(&input, L"WINDOWS助手 Microsoft Translator 设置", nullptr, nullptr, nullptr,
                          CRYPTPROTECT_UI_FORBIDDEN, &output)) {
        if (error) *error = L"Windows DPAPI 加密失败，错误码：" + std::to_wstring(GetLastError());
        return false;
    }
    const std::wstring path = TranslatorConfigPath();
    const std::wstring tempPath = path + L".tmp";
    HANDLE file = CreateFileW(tempPath.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                              FILE_ATTRIBUTE_HIDDEN, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        if (output.pbData) LocalFree(output.pbData);
        if (error) *error = L"无法写入翻译设置文件，错误码：" + std::to_wstring(GetLastError());
        return false;
    }
    DWORD written = 0;
    const bool writeOk = WriteFile(file, output.pbData, output.cbData, &written, nullptr) && written == output.cbData;
    FlushFileBuffers(file);
    CloseHandle(file);
    if (output.pbData) LocalFree(output.pbData);
    if (!writeOk || !MoveFileExW(tempPath.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        DeleteFileW(tempPath.c_str());
        if (error) *error = L"保存翻译设置失败，错误码：" + std::to_wstring(GetLastError());
        return false;
    }
    return true;
}

void OpenTranslatorSettings(HWND owner) {
    if (g_settingsWindow && IsWindow(g_settingsWindow)) {
        ShowWindow(g_settingsWindow, SW_SHOW);
        SetForegroundWindow(g_settingsWindow);
        return;
    }
    WNDCLASSEXW wc{ sizeof(wc) };
    wc.lpfnWndProc = SettingsWndProc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = GetSysColorBrush(COLOR_BTNFACE);
    wc.lpszClassName = SETTINGS_CLASS;
    RegisterClassExW(&wc);
    auto* state = new (std::nothrow) SettingsState();
    if (!state) return;
    RECT ownerRect{};
    if (owner && IsWindow(owner)) GetWindowRect(owner, &ownerRect);
    else SystemParametersInfoW(SPI_GETWORKAREA, 0, &ownerRect, 0);
    RECT work{}; SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
    constexpr int width = 444, height = 286;
    int x = ownerRect.left + (ownerRect.right - ownerRect.left - width) / 2;
    int y = ownerRect.top + (ownerRect.bottom - ownerRect.top - height) / 2;
    x = std::clamp(x, static_cast<int>(work.left), static_cast<int>(work.right) - width);
    y = std::clamp(y, static_cast<int>(work.top), static_cast<int>(work.bottom) - height);
    g_settingsWindow = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_DLGMODALFRAME,
        SETTINGS_CLASS, L"Microsoft Translator 翻译设置",
        WS_POPUP | WS_CAPTION | WS_SYSMENU, x, y, width, height,
        owner, nullptr, GetModuleHandleW(nullptr), state);
    if (!g_settingsWindow) { delete state; return; }
    ShowWindow(g_settingsWindow, SW_SHOW);
    UpdateWindow(g_settingsWindow);
    SetForegroundWindow(g_settingsWindow);
    SetFocus(GetDlgItem(g_settingsWindow, ID_KEY_EDIT));
}

bool TranslateMicrosoftText(const TranslatorConfig& config,
                            const std::wstring& sourceText,
                            const std::wstring& targetLanguage,
                            std::wstring& translatedText,
                            std::wstring& errorText) {
    translatedText.clear();
    errorText.clear();
    if (Trim(config.key).empty()) {
        errorText = L"尚未设置 Microsoft Translator 订阅密钥，请先打开“翻译设置”。";
        return false;
    }
    if (Trim(sourceText).empty()) {
        errorText = L"没有可翻译的文字。";
        return false;
    }
    const std::wstring target = targetLanguage.empty() ? L"zh-Hans" : targetLanguage;
    constexpr size_t maxChunk = 45000;
    size_t offset = 0;
    while (offset < sourceText.size()) {
        size_t count = std::min(maxChunk, sourceText.size() - offset);
        if (offset + count < sourceText.size()) {
            const size_t newline = sourceText.rfind(L'\n', offset + count);
            if (newline != std::wstring::npos && newline > offset + count / 2)
                count = newline + 1 - offset;
        }
        if (count > 0 && offset + count < sourceText.size() &&
            sourceText[offset + count - 1] >= 0xD800 && sourceText[offset + count - 1] <= 0xDBFF) --count;
        if (count == 0) count = std::min(maxChunk, sourceText.size() - offset);
        const std::wstring chunk = sourceText.substr(offset, count);
        std::wstring translatedChunk;
        if (!TranslateOneRequest(config, chunk, target, translatedChunk, errorText)) return false;
        translatedText += translatedChunk;
        offset += count;
    }
    return true;
}
