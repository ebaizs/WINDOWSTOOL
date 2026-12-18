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
constexpr int ID_APPID_EDIT = 8101;
constexpr int ID_KEY_EDIT = 8102;
constexpr int ID_SAVE = 8103;
constexpr int ID_CANCEL = 8104;
constexpr wchar_t CONFIG_VERSION[] = L"BAIDU_TRANSLATOR_V1\n";
static HWND g_settingsWindow = nullptr;

struct SettingsState {
    HWND appIdEdit = nullptr;
    HWND keyEdit = nullptr;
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
    if (cp <= 0x7F) {
        out.push_back(static_cast<char>(cp));
    } else if (cp <= 0x7FF) {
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

static bool ParseJsonString(const std::string& json, size_t quotePos,
                            std::wstring& value, size_t* endPos = nullptr) {
    if (quotePos >= json.size() || json[quotePos] != '"') return false;

    std::string utf8;
    for (size_t i = quotePos + 1; i < json.size(); ++i) {
        const unsigned char ch = static_cast<unsigned char>(json[i]);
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

            // 将 JSON 中的 UTF-16 代理对合并为一个 Unicode 码点。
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
        default:
            return false;
        }
    }
    return false;
}

static bool ExtractJsonValueText(const std::string& json,
                                 const std::string& key,
                                 std::wstring& value) {
    const size_t keyPos = json.find("\"" + key + "\"");
    if (keyPos == std::string::npos) return false;

    const size_t colon = json.find(':', keyPos + key.size() + 2);
    if (colon == std::string::npos) return false;

    size_t start = colon + 1;
    while (start < json.size() &&
           (json[start] == ' ' || json[start] == '\r' ||
            json[start] == '\n' || json[start] == '\t')) {
        ++start;
    }
    if (start >= json.size()) return false;

    if (json[start] == '"') {
        return ParseJsonString(json, start, value);
    }

    size_t end = json.find_first_of(",}", start);
    if (end == std::string::npos) end = json.size();
    while (end > start &&
           (json[end - 1] == ' ' || json[end - 1] == '\r' ||
            json[end - 1] == '\n' || json[end - 1] == '\t')) {
        --end;
    }
    value = Utf8ToWide(json.substr(start, end - start));
    return !value.empty();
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

static std::string UrlEncodeUtf8(const std::string& value) {
    static constexpr char HEX[] = "0123456789ABCDEF";
    std::string encoded;
    encoded.reserve(value.size() * 3);

    for (const unsigned char ch : value) {
        const bool unreserved =
            (ch >= 'A' && ch <= 'Z') ||
            (ch >= 'a' && ch <= 'z') ||
            (ch >= '0' && ch <= '9') ||
            ch == '-' || ch == '_' || ch == '.' || ch == '~';
        if (unreserved) {
            encoded.push_back(static_cast<char>(ch));
        } else {
            encoded.push_back('%');
            encoded.push_back(HEX[(ch >> 4) & 0x0F]);
            encoded.push_back(HEX[ch & 0x0F]);
        }
    }
    return encoded;
}

static bool MakeSalt(std::string& salt) {
    BYTE randomBytes[16]{};
    HCRYPTPROV provider = 0;
    if (!CryptAcquireContextW(&provider, nullptr, nullptr,
                              PROV_RSA_FULL, CRYPT_VERIFYCONTEXT)) {
        return false;
    }

    const BOOL randomOk = CryptGenRandom(
        provider,
        static_cast<DWORD>(sizeof(randomBytes)),
        randomBytes);
    CryptReleaseContext(provider, 0);
    if (!randomOk) return false;

    static constexpr char HEX[] = "0123456789abcdef";
    salt.clear();
    salt.reserve(sizeof(randomBytes) * 2);
    for (const BYTE byte : randomBytes) {
        salt.push_back(HEX[(byte >> 4) & 0x0F]);
        salt.push_back(HEX[byte & 0x0F]);
    }
    SecureZeroMemory(randomBytes, sizeof(randomBytes));
    return true;
}

static std::string Md5Hex(const std::string& data) {
    HCRYPTPROV provider = 0;
    HCRYPTHASH hash = 0;
    if (!CryptAcquireContextW(&provider, nullptr, nullptr,
                              PROV_RSA_FULL, CRYPT_VERIFYCONTEXT)) {
        return {};
    }

    bool ok = CryptCreateHash(provider, CALG_MD5, 0, 0, &hash) != FALSE;
    if (ok) {
        ok = CryptHashData(
            hash,
            reinterpret_cast<const BYTE*>(data.data()),
            static_cast<DWORD>(data.size()),
            0) != FALSE;
    }

    BYTE digest[16]{};
    DWORD digestSize = static_cast<DWORD>(sizeof(digest));
    if (ok) {
        ok = CryptGetHashParam(hash, HP_HASHVAL, digest, &digestSize, 0) != FALSE;
    }

    if (hash) CryptDestroyHash(hash);
    CryptReleaseContext(provider, 0);
    if (!ok || digestSize != sizeof(digest)) return {};

    static constexpr char HEX[] = "0123456789abcdef";
    std::string result;
    result.reserve(32);
    for (const BYTE byte : digest) {
        result.push_back(HEX[(byte >> 4) & 0x0F]);
        result.push_back(HEX[byte & 0x0F]);
    }
    SecureZeroMemory(digest, sizeof(digest));
    return result;
}

static std::wstring BaiduTargetLanguage(const std::wstring& target) {
    if (target.empty() || target == L"zh-Hans" || target == L"zh-CN" || target == L"zh")
        return L"zh";       // 百度简体中文
    if (target == L"zh-Hant" || target == L"zh-TW")
        return L"cht";      // 百度繁体中文
    return target;
}

static bool ExtractBaiduTranslation(const std::string& response,
                                    std::wstring& translated) {
    translated.clear();
    const size_t resultPos = response.find("\"trans_result\"");
    if (resultPos == std::string::npos) return false;

    const size_t arrayStart = response.find('[', resultPos);
    if (arrayStart == std::string::npos) return false;

    size_t pos = arrayStart + 1;
    bool found = false;
    while ((pos = response.find("\"dst\"", pos)) != std::string::npos) {
        const size_t colon = response.find(':', pos + 5);
        if (colon == std::string::npos) break;
        size_t quote = colon + 1;
        while (quote < response.size() &&
               (response[quote] == ' ' || response[quote] == '\r' ||
                response[quote] == '\n' || response[quote] == '\t')) {
            ++quote;
        }
        if (quote >= response.size() || response[quote] != '"') break;

        std::wstring part;
        size_t endPos = 0;
        if (!ParseJsonString(response, quote, part, &endPos)) return false;
        translated += part;
        found = true;
        pos = endPos;
    }
    return found;
}

static bool TranslateOneRequest(const TranslatorConfig& config,
                                const std::wstring& source,
                                const std::wstring& target,
                                std::wstring& translated,
                                std::wstring& error) {
    translated.clear();

    const std::string appIdUtf8 = WideToUtf8(config.appId);
    const std::string keyUtf8 = WideToUtf8(config.key);
    const std::string queryUtf8 = WideToUtf8(source);
    const std::string targetUtf8 = WideToUtf8(BaiduTargetLanguage(target));
    if (appIdUtf8.empty() || keyUtf8.empty() || queryUtf8.empty() || targetUtf8.empty()) {
        error = L"百度翻译参数为空或无法转换为 UTF-8。";
        return false;
    }

    std::string salt;
    if (!MakeSalt(salt)) {
        error = L"无法生成百度翻译请求随机数，Windows 加密服务初始化失败。";
        return false;
    }

    // 百度签名必须使用未进行 URL 编码的 UTF-8 原文：appid + q + salt + key。
    const std::string signSource = appIdUtf8 + queryUtf8 + salt + keyUtf8;
    const std::string sign = Md5Hex(signSource);
    if (sign.empty()) {
        error = L"百度翻译 MD5 签名生成失败。";
        return false;
    }

    // 签名生成后再对 POST 表单字段进行 URL 编码。
    const std::string payload =
        "q=" + UrlEncodeUtf8(queryUtf8) +
        "&from=auto" +
        "&to=" + UrlEncodeUtf8(targetUtf8) +
        "&appid=" + UrlEncodeUtf8(appIdUtf8) +
        "&salt=" + UrlEncodeUtf8(salt) +
        "&sign=" + UrlEncodeUtf8(sign);

    HINTERNET session = WinHttpOpen(
        L"WINDOWS助手/BaiduTranslator",
        WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
        WINHTTP_NO_PROXY_NAME,
        WINHTTP_NO_PROXY_BYPASS,
        0);
    if (!session) {
        error = L"无法初始化 Windows 网络组件（WinHTTP）。";
        return false;
    }
    WinHttpSetTimeouts(session, 10000, 10000, 15000, 30000);

    HINTERNET connection = WinHttpConnect(
        session,
        L"fanyi-api.baidu.com",
        INTERNET_DEFAULT_HTTPS_PORT,
        0);
    if (!connection) {
        error = L"无法连接百度翻译服务器。";
        WinHttpCloseHandle(session);
        return false;
    }

    HINTERNET request = WinHttpOpenRequest(
        connection,
        L"POST",
        L"/api/trans/vip/translate",
        nullptr,
        WINHTTP_NO_REFERER,
        WINHTTP_DEFAULT_ACCEPT_TYPES,
        WINHTTP_FLAG_SECURE);
    if (!request) {
        error = L"无法创建百度翻译请求。";
        WinHttpCloseHandle(connection);
        WinHttpCloseHandle(session);
        return false;
    }

    const wchar_t* headers = L"Content-Type: application/x-www-form-urlencoded; charset=UTF-8\r\n";
    bool requestOk = WinHttpAddRequestHeaders(
        request,
        headers,
        static_cast<DWORD>(-1L),
        WINHTTP_ADDREQ_FLAG_ADD | WINHTTP_ADDREQ_FLAG_REPLACE) != FALSE;

    if (requestOk) {
        requestOk = WinHttpSendRequest(
            request,
            WINHTTP_NO_ADDITIONAL_HEADERS,
            0,
            const_cast<char*>(payload.data()),
            static_cast<DWORD>(payload.size()),
            static_cast<DWORD>(payload.size()),
            0) != FALSE;
    }
    if (requestOk) requestOk = WinHttpReceiveResponse(request, nullptr) != FALSE;

    DWORD status = 0;
    DWORD statusSize = sizeof(status);
    if (requestOk) {
        requestOk = WinHttpQueryHeaders(
            request,
            WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
            WINHTTP_HEADER_NAME_BY_INDEX,
            &status,
            &statusSize,
            WINHTTP_NO_HEADER_INDEX) != FALSE;
    }

    std::string response;
    if (requestOk) requestOk = ReadHttpBody(request, response);

    if (!requestOk) {
        error = L"百度翻译网络请求失败，Windows 错误码：" +
                std::to_wstring(GetLastError()) +
                L"。请检查网络连接和代理设置。";
    } else if (status < 200 || status >= 300) {
        std::wstring errorCode;
        std::wstring errorMessage;
        ExtractJsonValueText(response, "error_code", errorCode);
        ExtractJsonValueText(response, "error_msg", errorMessage);
        error = L"百度翻译请求失败，HTTP 状态码：" + std::to_wstring(status);
        if (!errorCode.empty()) error += L"，百度错误代码：" + errorCode;
        if (!errorMessage.empty()) error += L"，原因：" + errorMessage;
    } else if (!ExtractBaiduTranslation(response, translated)) {
        std::wstring errorCode;
        std::wstring errorMessage;
        ExtractJsonValueText(response, "error_code", errorCode);
        ExtractJsonValueText(response, "error_msg", errorMessage);
        if (!errorCode.empty() || !errorMessage.empty()) {
            error = L"百度翻译返回错误";
            if (!errorCode.empty()) error += L"（错误代码：" + errorCode + L"）";
            if (!errorMessage.empty()) error += L"：" + errorMessage;
        } else {
            error = L"百度翻译已返回响应，但没有找到有效译文。";
        }
    }

    WinHttpCloseHandle(request);
    WinHttpCloseHandle(connection);
    WinHttpCloseHandle(session);
    return error.empty() && !translated.empty();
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

        CreateWindowExW(0, L"STATIC", L"百度翻译 APP ID",
            WS_CHILD | WS_VISIBLE, 18, 18, 390, 22,
            hwnd, nullptr, GetModuleHandleW(nullptr), nullptr);
        state->appIdEdit = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL,
            18, 43, 390, 28, hwnd,
            reinterpret_cast<HMENU>(static_cast<INT_PTR>(ID_APPID_EDIT)),
            GetModuleHandleW(nullptr), nullptr);

        CreateWindowExW(0, L"STATIC", L"百度翻译密钥",
            WS_CHILD | WS_VISIBLE, 18, 83, 390, 22,
            hwnd, nullptr, GetModuleHandleW(nullptr), nullptr);
        state->keyEdit = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL | ES_PASSWORD,
            18, 108, 390, 28, hwnd,
            reinterpret_cast<HMENU>(static_cast<INT_PTR>(ID_KEY_EDIT)),
            GetModuleHandleW(nullptr), nullptr);

        CreateWindowExW(0, L"STATIC",
            L"目标语言默认设置为中文（简体）。APP ID 和密钥使用 Windows DPAPI 加密保存在本机。",
            WS_CHILD | WS_VISIBLE, 18, 150, 390, 42,
            hwnd, nullptr, GetModuleHandleW(nullptr), nullptr);

        HWND save = CreateWindowExW(0, L"BUTTON", L"保存",
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON,
            238, 218, 78, 30, hwnd,
            reinterpret_cast<HMENU>(static_cast<INT_PTR>(ID_SAVE)),
            GetModuleHandleW(nullptr), nullptr);
        HWND cancel = CreateWindowExW(0, L"BUTTON", L"取消",
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
            328, 218, 78, 30, hwnd,
            reinterpret_cast<HMENU>(static_cast<INT_PTR>(ID_CANCEL)),
            GetModuleHandleW(nullptr), nullptr);

        for (HWND control : { state->appIdEdit, state->keyEdit, save, cancel }) {
            if (control) SendMessageW(control, WM_SETFONT,
                reinterpret_cast<WPARAM>(font), TRUE);
        }

        TranslatorConfig config;
        if (LoadTranslatorConfig(config)) {
            SetWindowTextW(state->appIdEdit, config.appId.c_str());
            SetWindowTextW(state->keyEdit, config.key.c_str());
            if (!config.appId.empty())
                SecureZeroMemory(config.appId.data(), config.appId.size() * sizeof(wchar_t));
            if (!config.key.empty())
                SecureZeroMemory(config.key.data(), config.key.size() * sizeof(wchar_t));
        }
        return 0;
    }
    case WM_COMMAND:
        if (LOWORD(wParam) == ID_SAVE) {
            if (!state) return 0;
            TranslatorConfig config;
            config.appId = Trim(GetControlText(state->appIdEdit));
            config.key = Trim(GetControlText(state->keyEdit));
            std::wstring error;
            if (!SaveTranslatorConfig(config, &error)) {
                MessageBoxW(hwnd, error.c_str(), L"百度翻译设置", MB_OK | MB_ICONWARNING);
                if (!config.appId.empty()) SecureZeroMemory(config.appId.data(), config.appId.size() * sizeof(wchar_t));
                if (!config.key.empty()) SecureZeroMemory(config.key.data(), config.key.size() * sizeof(wchar_t));
                return 0;
            }
            if (!config.appId.empty()) SecureZeroMemory(config.appId.data(), config.appId.size() * sizeof(wchar_t));
            if (!config.key.empty()) SecureZeroMemory(config.key.data(), config.key.size() * sizeof(wchar_t));

            HWND owner = GetWindow(hwnd, GW_OWNER);
            MessageBoxW(hwnd, L"百度翻译设置已安全保存。", L"百度翻译", MB_OK | MB_ICONINFORMATION);
            DestroyWindow(hwnd);
            if (owner && IsWindow(owner))
                PostMessageW(owner, WM_TRANSLATOR_CONFIG_SAVED, 0, 0);
            return 0;
        }
        if (LOWORD(wParam) == ID_CANCEL) {
            DestroyWindow(hwnd);
            return 0;
        }
        break;
    case WM_CLOSE:
        DestroyWindow(hwnd);
        return 0;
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
    HANDLE file = CreateFileW(
        path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
        OPEN_EXISTING, FILE_ATTRIBUTE_HIDDEN, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;

    const DWORD fileSize = GetFileSize(file, nullptr);
    if (fileSize == INVALID_FILE_SIZE || fileSize == 0 || fileSize > 65536) {
        CloseHandle(file);
        return false;
    }

    std::vector<BYTE> encrypted(fileSize);
    DWORD read = 0;
    const bool readOk = ReadFile(file, encrypted.data(), fileSize, &read, nullptr) &&
                        read == fileSize;
    CloseHandle(file);
    if (!readOk) return false;

    DATA_BLOB input{ static_cast<DWORD>(encrypted.size()), encrypted.data() };
    DATA_BLOB output{};
    if (!CryptUnprotectData(&input, nullptr, nullptr, nullptr, nullptr,
                            CRYPTPROTECT_UI_FORBIDDEN, &output)) {
        return false;
    }

    std::wstring value;
    if (output.cbData >= sizeof(wchar_t) && output.cbData % sizeof(wchar_t) == 0) {
        value.assign(
            reinterpret_cast<const wchar_t*>(output.pbData),
            output.cbData / sizeof(wchar_t));
    }
    if (output.pbData) {
        SecureZeroMemory(output.pbData, output.cbData);
        LocalFree(output.pbData);
    }

    // 配置格式带版本标记。旧版 Microsoft Translator 配置不会被误当成百度凭证。
    if (value.compare(0, std::wstring(CONFIG_VERSION).size(), CONFIG_VERSION) != 0) {
        if (!value.empty()) SecureZeroMemory(value.data(), value.size() * sizeof(wchar_t));
        return false;
    }

    const size_t appIdStart = std::wstring(CONFIG_VERSION).size();
    const size_t separator = value.find(L'\n', appIdStart);
    if (separator == std::wstring::npos) {
        if (!value.empty()) SecureZeroMemory(value.data(), value.size() * sizeof(wchar_t));
        return false;
    }

    config.appId = value.substr(appIdStart, separator - appIdStart);
    config.key = value.substr(separator + 1);
    if (!value.empty()) SecureZeroMemory(value.data(), value.size() * sizeof(wchar_t));
    return !config.appId.empty() && !config.key.empty();
}

bool SaveTranslatorConfig(const TranslatorConfig& config, std::wstring* error) {
    const std::wstring appId = Trim(config.appId);
    const std::wstring key = Trim(config.key);
    if (appId.empty() || key.empty()) {
        if (error) *error = L"请输入百度翻译 APP ID 和密钥。";
        return false;
    }
    if (appId.find_first_of(L"\r\n") != std::wstring::npos ||
        key.find_first_of(L"\r\n") != std::wstring::npos) {
        if (error) *error = L"APP ID 或密钥格式不正确。";
        return false;
    }

    std::wstring plainText = std::wstring(CONFIG_VERSION) + appId + L"\n" + key;
    DATA_BLOB input{
        static_cast<DWORD>(plainText.size() * sizeof(wchar_t)),
        reinterpret_cast<BYTE*>(plainText.data())
    };
    DATA_BLOB output{};
    const BOOL protectOk = CryptProtectData(
        &input,
        L"WINDOWS助手 百度翻译设置",
        nullptr,
        nullptr,
        nullptr,
        CRYPTPROTECT_UI_FORBIDDEN,
        &output);
    if (!plainText.empty()) SecureZeroMemory(plainText.data(), plainText.size() * sizeof(wchar_t));

    if (!protectOk) {
        if (error) *error = L"Windows DPAPI 加密失败，错误码：" +
                            std::to_wstring(GetLastError());
        return false;
    }

    const std::wstring path = TranslatorConfigPath();
    const std::wstring tempPath = path + L".tmp";
    HANDLE file = CreateFileW(
        tempPath.c_str(), GENERIC_WRITE, 0, nullptr,
        CREATE_ALWAYS, FILE_ATTRIBUTE_HIDDEN, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        if (output.pbData) {
            SecureZeroMemory(output.pbData, output.cbData);
            LocalFree(output.pbData);
        }
        if (error) *error = L"无法写入百度翻译设置文件，错误码：" +
                            std::to_wstring(GetLastError());
        return false;
    }

    DWORD written = 0;
    const bool writeOk = WriteFile(
        file, output.pbData, output.cbData, &written, nullptr) &&
        written == output.cbData;
    FlushFileBuffers(file);
    CloseHandle(file);
    if (output.pbData) {
        SecureZeroMemory(output.pbData, output.cbData);
        LocalFree(output.pbData);
    }

    if (!writeOk || !MoveFileExW(
            tempPath.c_str(), path.c_str(),
            MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        const DWORD code = GetLastError();
        DeleteFileW(tempPath.c_str());
        if (error) *error = L"保存百度翻译设置失败，错误码：" + std::to_wstring(code);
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
    RECT work{};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);

    constexpr int width = 444;
    constexpr int height = 300;
    int x = ownerRect.left + (ownerRect.right - ownerRect.left - width) / 2;
    int y = ownerRect.top + (ownerRect.bottom - ownerRect.top - height) / 2;
    x = std::clamp(x, static_cast<int>(work.left),
                   std::max(static_cast<int>(work.left), static_cast<int>(work.right) - width));
    y = std::clamp(y, static_cast<int>(work.top),
                   std::max(static_cast<int>(work.top), static_cast<int>(work.bottom) - height));

    g_settingsWindow = CreateWindowExW(
        WS_EX_TOOLWINDOW | WS_EX_DLGMODALFRAME,
        SETTINGS_CLASS,
        L"百度翻译设置",
        WS_POPUP | WS_CAPTION | WS_SYSMENU,
        x, y, width, height,
        owner, nullptr, GetModuleHandleW(nullptr), state);
    if (!g_settingsWindow) {
        delete state;
        return;
    }

    ShowWindow(g_settingsWindow, SW_SHOW);
    UpdateWindow(g_settingsWindow);
    SetForegroundWindow(g_settingsWindow);
    SetFocus(GetDlgItem(g_settingsWindow, ID_APPID_EDIT));
}

bool TranslateBaiduText(const TranslatorConfig& config,
                        const std::wstring& sourceText,
                        const std::wstring& targetLanguage,
                        std::wstring& translatedText,
                        std::wstring& errorText) {
    translatedText.clear();
    errorText.clear();

    if (Trim(config.appId).empty() || Trim(config.key).empty()) {
        errorText = L"尚未设置百度翻译 APP ID 和密钥，请先打开“翻译设置”。";
        return false;
    }
    if (Trim(sourceText).empty()) {
        errorText = L"没有可翻译的文字。";
        return false;
    }

    const std::wstring target = BaiduTargetLanguage(
        targetLanguage.empty() ? L"zh-Hans" : targetLanguage);

    // 百度单次请求按 UTF-8 字节控制在 5000 字节以内，并且不拆分 UTF-16 代理对。
    constexpr size_t maxChunkUtf8Bytes = 5000;
    size_t offset = 0;

    while (offset < sourceText.size()) {
        size_t end = offset;
        size_t byteCount = 0;
        while (end < sourceText.size()) {
            size_t units = 1;
            const wchar_t current = sourceText[end];
            if (current >= 0xD800 && current <= 0xDBFF &&
                end + 1 < sourceText.size() &&
                sourceText[end + 1] >= 0xDC00 && sourceText[end + 1] <= 0xDFFF) {
                units = 2;
            }

            const std::string codePointUtf8 = WideToUtf8(sourceText.substr(end, units));
            if (byteCount + codePointUtf8.size() > maxChunkUtf8Bytes) break;
            byteCount += codePointUtf8.size();
            end += units;
        }

        if (end == offset) {
            errorText = L"待翻译文本中存在无法编码的字符。";
            translatedText.clear();
            return false;
        }

        // 尽可能在换行处切分，减少跨段后排版变化。
        if (end < sourceText.size()) {
            const size_t newline = sourceText.rfind(L'\n', end - 1);
            if (newline != std::wstring::npos && newline > offset + (end - offset) / 2) {
                end = newline + 1;
            }
        }

        const std::wstring chunk = sourceText.substr(offset, end - offset);
        std::wstring translatedChunk;
        if (!TranslateOneRequest(config, chunk, target, translatedChunk, errorText)) {
            translatedText.clear();
            return false;
        }
        translatedText += translatedChunk;
        offset = end;

        // 标准版常见 QPS 为 1，分段请求之间留出间隔，避免连续请求触发频率限制。
        if (offset < sourceText.size()) Sleep(1100);
    }
    return !translatedText.empty();
}
