#include "text_services.h"
#include "windows_ocr.h"
#include "translator.h"
#include <windows.h>
#include <string>
#include <utility>
#include <vector>
#include <algorithm>
#include <cwchar>
#include <memory>
#include <new>
#include <cstring>
#include <thread>
#include <cmath>

namespace {
constexpr wchar_t OCR_RESULT_CLASS[] = L"LinuoOcrPositionResult";
constexpr wchar_t TRANSLATE_RESULT_CLASS[] = L"LinuoTranslatorResult";
constexpr int TR_COPY_SOURCE = 7301;
constexpr int TR_COPY_TRANSLATED = 7302;
constexpr int TR_TRANSLATE = 7303;
constexpr int TR_SETTINGS = 7304;
constexpr int TR_CLOSE = 7305;
constexpr UINT WM_TRANSLATION_FINISHED = WM_APP + 0x351;

static bool CopyStringToClipboard(HWND owner, const std::wstring& text) {
    if (text.empty()) return false;
    const SIZE_T bytes = (text.size() + 1) * sizeof(wchar_t);
    HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, bytes);
    if (!memory) return false;
    void* target = GlobalLock(memory);
    if (!target) { GlobalFree(memory); return false; }
    std::memcpy(target, text.c_str(), bytes);
    GlobalUnlock(memory);
    if (!OpenClipboard(owner)) { GlobalFree(memory); return false; }
    EmptyClipboard();
    const bool ok = SetClipboardData(CF_UNICODETEXT, memory) != nullptr;
    CloseClipboard();
    if (!ok) GlobalFree(memory);
    return ok;
}

static bool CopyEditText(HWND edit) {
    if (!edit) return false;
    const int length = GetWindowTextLengthW(edit);
    std::wstring text(static_cast<size_t>(std::max(0, length)) + 1, L'\0');
    GetWindowTextW(edit, text.data(), length + 1);
    text.resize(static_cast<size_t>(std::max(0, length)));
    return CopyStringToClipboard(edit, text);
}

constexpr int OCR_TEXT_PANEL_WIDTH = 360;

struct OcrResultState {
    WindowsOcrResult result;
    std::unique_ptr<Gdiplus::Bitmap> image;
    HWND textView = nullptr;
    HFONT textFont = nullptr;
};

static RECT OcrImageRect(HWND hwnd, const WindowsOcrResult& result, double& scale) {
    RECT client{};
    GetClientRect(hwnd, &client);
    const int imageAreaWidth = std::max(160, static_cast<int>(client.right) - OCR_TEXT_PANEL_WIDTH);
    const int margin = 18;
    const int availableW = std::max(80, imageAreaWidth - margin * 2);
    const int availableH = std::max(80, static_cast<int>(client.bottom) - margin * 2);
    const double imageW = std::max<uint32_t>(1, result.imageWidth);
    const double imageH = std::max<uint32_t>(1, result.imageHeight);
    scale = std::min(static_cast<double>(availableW) / imageW,
                     static_cast<double>(availableH) / imageH);
    if (!std::isfinite(scale) || scale <= 0.0) scale = 1.0;
    const int canvasW = std::max(1, static_cast<int>(std::lround(imageW * scale)));
    const int canvasH = std::max(1, static_cast<int>(std::lround(imageH * scale)));
    const int left = (imageAreaWidth - canvasW) / 2;
    const int top = (static_cast<int>(client.bottom) - canvasH) / 2;
    return RECT{ left, top, left + canvasW, top + canvasH };
}

static void LayoutOcrResult(HWND hwnd, OcrResultState* state) {
    if (!state || !state->textView) return;
    RECT client{};
    GetClientRect(hwnd, &client);
    const int panelLeft = std::max(0, static_cast<int>(client.right) - OCR_TEXT_PANEL_WIDTH);
    const int textLeft = panelLeft + 12;
    const int textTop = 50;
    const int textWidth = std::max(80, static_cast<int>(client.right) - textLeft - 12);
    const int textHeight = std::max(80, static_cast<int>(client.bottom) - textTop - 12);
    MoveWindow(state->textView, textLeft, textTop, textWidth, textHeight, TRUE);
}

static LRESULT CALLBACK OcrResultWndProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) {
    auto* state = reinterpret_cast<OcrResultState*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    switch (message) {
    case WM_NCCREATE: {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(cs->lpCreateParams));
        return TRUE;
    }
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps{};
        HDC dc = BeginPaint(hwnd, &ps);
        RECT rc{};
        GetClientRect(hwnd, &rc);
        const int panelLeft = std::max(0, static_cast<int>(rc.right) - OCR_TEXT_PANEL_WIDTH);

        HBRUSH imageBackground = CreateSolidBrush(RGB(238, 241, 246));
        RECT imageArea{ 0, 0, panelLeft, rc.bottom };
        FillRect(dc, &imageArea, imageBackground);
        DeleteObject(imageBackground);

        HBRUSH panelBackground = CreateSolidBrush(RGB(255, 255, 255));
        RECT panel{ panelLeft, 0, rc.right, rc.bottom };
        FillRect(dc, &panel, panelBackground);
        DeleteObject(panelBackground);

        if (state && state->image && state->image->GetLastStatus() == Gdiplus::Ok) {
            double scale = 1.0;
            const RECT imageRect = OcrImageRect(hwnd, state->result, scale);
            Gdiplus::Graphics graphics(dc);
            graphics.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
            graphics.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
            graphics.SetPixelOffsetMode(Gdiplus::PixelOffsetModeHighQuality);
            graphics.DrawImage(state->image.get(),
                Gdiplus::Rect(imageRect.left, imageRect.top,
                    imageRect.right - imageRect.left, imageRect.bottom - imageRect.top),
                0, 0, static_cast<INT>(state->result.imageWidth),
                static_cast<INT>(state->result.imageHeight), Gdiplus::UnitPixel);

            // 用一条细横线标出每行 OCR 文字的原图位置，不遮挡原有文字内容。
            Gdiplus::Pen marker(Gdiplus::Color(225, 35, 125, 220), 1.2f);
            marker.SetStartCap(Gdiplus::LineCapFlat);
            marker.SetEndCap(Gdiplus::LineCapFlat);
            for (const auto& line : state->result.lines) {
                if (line.width <= 0.0f || line.height <= 0.0f) continue;
                const double x1 = std::clamp(static_cast<double>(line.x), 0.0,
                    static_cast<double>(state->result.imageWidth));
                const double x2 = std::clamp(static_cast<double>(line.x + line.width), x1,
                    static_cast<double>(state->result.imageWidth));
                const double y = std::clamp(static_cast<double>(line.y + line.height), 0.0,
                    static_cast<double>(state->result.imageHeight));
                const Gdiplus::REAL drawX1 = static_cast<Gdiplus::REAL>(imageRect.left + x1 * scale);
                const Gdiplus::REAL drawX2 = static_cast<Gdiplus::REAL>(imageRect.left + x2 * scale);
                const Gdiplus::REAL drawY = static_cast<Gdiplus::REAL>(imageRect.top + y * scale);
                if (drawX2 > drawX1)
                    graphics.DrawLine(&marker, drawX1, drawY, drawX2, drawY);
            }

            Gdiplus::Pen imageBorder(Gdiplus::Color(255, 190, 197, 207), 1.0f);
            graphics.DrawRectangle(&imageBorder,
                static_cast<INT>(imageRect.left),
                static_cast<INT>(imageRect.top),
                static_cast<INT>(imageRect.right - imageRect.left - 1),
                static_cast<INT>(imageRect.bottom - imageRect.top - 1));
        }

        // 右侧为单一纯文本区域，保留系统 EDIT 控件的选中和 Ctrl+C 行为。
        HPEN separator = CreatePen(PS_SOLID, 1, RGB(225, 229, 235));
        HGDIOBJ oldPen = SelectObject(dc, separator);
        MoveToEx(dc, panelLeft, 0, nullptr);
        LineTo(dc, panelLeft, rc.bottom);
        SelectObject(dc, oldPen);
        DeleteObject(separator);

        SetBkMode(dc, TRANSPARENT);
        HFONT titleFont = static_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT));
        HGDIOBJ oldFont = SelectObject(dc, titleFont);
        SetTextColor(dc, RGB(38, 45, 58));
        RECT title{ panelLeft + 14, 12, rc.right - 12, 32 };
        DrawTextW(dc, L"识别文本", -1, &title, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        SetTextColor(dc, RGB(135, 144, 158));
        RECT hint{ panelLeft + 14, 30, rc.right - 12, 46 };
        DrawTextW(dc, L"可选中并复制", -1, &hint, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        SelectObject(dc, oldFont);
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_SIZE:
        LayoutOcrResult(hwnd, state);
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;
    case WM_CLOSE:
        DestroyWindow(hwnd);
        return 0;
    case WM_DESTROY:
        if (state) {
            if (state->textFont) DeleteObject(state->textFont);
            delete state;
        }
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
        return 0;
    }
    return DefWindowProcW(hwnd, message, wParam, lParam);
}

static bool EnsureWindowClass(const wchar_t* className, WNDPROC proc) {
    WNDCLASSEXW wc{ sizeof(wc) };
    wc.style = CS_DROPSHADOW | CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = proc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = GetSysColorBrush(COLOR_WINDOW);
    wc.lpszClassName = className;
    if (!RegisterClassExW(&wc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) return false;
    return true;
}

static bool CreateOcrTextControl(HWND hwnd, OcrResultState* state) {
    if (!state) return false;
    const HINSTANCE instance = GetModuleHandleW(nullptr);
    state->textFont = CreateFontW(-15, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
        DEFAULT_PITCH | FF_DONTCARE, L"Microsoft YaHei UI");
    if (!state->textFont) return false;

    state->textView = CreateWindowExW(0, L"EDIT", state->result.text.c_str(),
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_VSCROLL |
        ES_MULTILINE | ES_AUTOVSCROLL | ES_READONLY | ES_NOHIDESEL,
        0, 0, 100, 100, hwnd, nullptr, instance, nullptr);
    if (!state->textView) return false;
    SendMessageW(state->textView, WM_SETFONT,
        reinterpret_cast<WPARAM>(state->textFont), TRUE);
    SendMessageW(state->textView, EM_SETMARGINS,
        EC_LEFTMARGIN | EC_RIGHTMARGIN, MAKELPARAM(2, 2));
    LayoutOcrResult(hwnd, state);
    return true;
}

struct TranslateState {
    std::wstring sourceText;
    std::wstring translatedText;
    HWND sourceEdit = nullptr;
    HWND translatedEdit = nullptr;
    HWND status = nullptr;
    HWND translateButton = nullptr;
    bool busy = false;
};

struct TranslatePayload {
    bool success = false;
    std::wstring translated;
    std::wstring error;
};

static void LayoutTranslateWindow(HWND hwnd, TranslateState* state) {
    if (!state) return;
    RECT rc{}; GetClientRect(hwnd, &rc);
    const int margin = 18, top = 62, footer = 102, gap = 14;
    const int colW = std::max(120, (static_cast<int>(rc.right) - margin * 2 - gap) / 2);
    const int editH = std::max(120, static_cast<int>(rc.bottom) - top - footer);
    if (state->sourceEdit) MoveWindow(state->sourceEdit, margin, top, colW, editH, TRUE);
    if (state->translatedEdit) MoveWindow(state->translatedEdit, margin + colW + gap, top, colW, editH, TRUE);
    if (state->status) MoveWindow(state->status, margin, static_cast<int>(rc.bottom) - 78,
                                  std::max(100, static_cast<int>(rc.right) - margin * 2), 34, TRUE);
    const int buttonY = static_cast<int>(rc.bottom) - 40;
    const struct { int id; int width; } buttons[] = {
        {TR_TRANSLATE, 94}, {TR_COPY_SOURCE, 94}, {TR_COPY_TRANSLATED, 94}, {TR_SETTINGS, 94}, {TR_CLOSE, 76}
    };
    int totalWidth = 0;
    for (const auto& item : buttons) totalWidth += item.width;
    int x = std::max(margin, static_cast<int>(rc.right) - margin - totalWidth);
    for (const auto& item : buttons) {
        HWND button = GetDlgItem(hwnd, item.id);
        if (button) MoveWindow(button, x, buttonY, item.width - 8, 28, TRUE);
        x += item.width;
    }
}

static void StartTranslation(HWND hwnd, TranslateState* state) {
    if (!state || state->busy) return;
    TranslatorConfig config;
    if (!LoadTranslatorConfig(config)) {
        Store store;
        std::wstring cached;
        if (store.FindTranslationHistory(state->sourceText, L"zh-Hans", cached)) {
            state->translatedText = cached;
            SetWindowTextW(state->translatedEdit, cached.c_str());
            SetWindowTextW(state->status, L"尚未配置联网翻译，已使用本地 SQLite 历史缓存。可通过“翻译设置”配置百度翻译。");
            return;
        }
        SetWindowTextW(state->status, L"首次使用请先配置百度翻译 APP ID 和密钥。保存后将自动开始翻译。");
        OpenTranslatorSettings(hwnd);
        return;
    }

    state->busy = true;
    EnableWindow(state->translateButton, FALSE);
    SetWindowTextW(state->status, L"正在连接百度翻译，请稍候……");
    SetWindowTextW(state->translatedEdit, L"");

    const std::wstring source = state->sourceText;
    std::thread([hwnd, config = std::move(config), source]() mutable {
        auto* payload = new (std::nothrow) TranslatePayload();
        if (!payload) return;
        try {
            payload->success = TranslateBaiduText(config, source, L"zh-Hans",
                                                        payload->translated, payload->error);
        } catch (...) {
            payload->success = false;
            payload->error = L"翻译过程发生未处理错误，请重试。";
        }
        if (!config.appId.empty())
            SecureZeroMemory(config.appId.data(), config.appId.size() * sizeof(wchar_t));
        if (!config.key.empty())
            SecureZeroMemory(config.key.data(), config.key.size() * sizeof(wchar_t));
        if (!PostMessageW(hwnd, WM_TRANSLATION_FINISHED, 0, reinterpret_cast<LPARAM>(payload)))
            delete payload;
    }).detach();
}

static LRESULT CALLBACK TranslateResultWndProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) {
    auto* state = reinterpret_cast<TranslateState*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    switch (message) {
    case WM_NCCREATE: {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lParam);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(cs->lpCreateParams));
        return TRUE;
    }
    case WM_CREATE: {
        state = reinterpret_cast<TranslateState*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
        const HINSTANCE instance = GetModuleHandleW(nullptr);
        HFONT font = static_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT));
        CreateWindowExW(0, L"STATIC", L"识别原文", WS_CHILD | WS_VISIBLE,
            18, 36, 300, 22, hwnd, nullptr, instance, nullptr);
        CreateWindowExW(0, L"STATIC", L"简体中文译文", WS_CHILD | WS_VISIBLE,
            494, 36, 300, 22, hwnd, nullptr, instance, nullptr);
        state->sourceEdit = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", state->sourceText.c_str(),
            WS_CHILD | WS_VISIBLE | ES_MULTILINE | ES_AUTOVSCROLL | ES_READONLY | WS_VSCROLL | ES_NOHIDESEL,
            18, 62, 450, 480, hwnd, nullptr, instance, nullptr);
        state->translatedEdit = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
            WS_CHILD | WS_VISIBLE | ES_MULTILINE | ES_AUTOVSCROLL | ES_READONLY | WS_VSCROLL | ES_NOHIDESEL,
            482, 62, 450, 480, hwnd, nullptr, instance, nullptr);
        state->status = CreateWindowExW(0, L"STATIC", L"正在准备翻译……",
            WS_CHILD | WS_VISIBLE | SS_LEFT, 18, 552, 900, 22, hwnd, nullptr, instance, nullptr);
        state->translateButton = CreateWindowExW(0, L"BUTTON", L"重新翻译",
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON, 500, 584, 94, 28,
            hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(TR_TRANSLATE)), instance, nullptr);
        HWND copySource = CreateWindowExW(0, L"BUTTON", L"复制原文",
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON, 600, 584, 94, 28,
            hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(TR_COPY_SOURCE)), instance, nullptr);
        HWND copyTranslated = CreateWindowExW(0, L"BUTTON", L"复制译文",
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON, 700, 584, 94, 28,
            hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(TR_COPY_TRANSLATED)), instance, nullptr);
        HWND settings = CreateWindowExW(0, L"BUTTON", L"翻译设置",
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON, 800, 584, 94, 28,
            hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(TR_SETTINGS)), instance, nullptr);
        HWND close = CreateWindowExW(0, L"BUTTON", L"关闭",
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON, 900, 584, 76, 28,
            hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(TR_CLOSE)), instance, nullptr);
        for (HWND control : { state->sourceEdit, state->translatedEdit, state->status,
                              state->translateButton, copySource, copyTranslated, settings, close })
            SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
        return 0;
    }
    case WM_SIZE:
        LayoutTranslateWindow(hwnd, state);
        return 0;
    case WM_COMMAND:
        switch (LOWORD(wParam)) {
        case TR_TRANSLATE: StartTranslation(hwnd, state); return 0;
        case TR_COPY_SOURCE:
            if (!CopyEditText(state ? state->sourceEdit : nullptr))
                MessageBoxW(hwnd, L"原文复制失败。", L"翻译", MB_ICONWARNING);
            return 0;
        case TR_COPY_TRANSLATED:
            if (!CopyEditText(state ? state->translatedEdit : nullptr))
                MessageBoxW(hwnd, L"译文尚未生成或复制失败。", L"翻译", MB_ICONINFORMATION);
            return 0;
        case TR_SETTINGS: OpenTranslatorSettings(hwnd); return 0;
        case TR_CLOSE:
            if (state && state->busy) {
                MessageBoxW(hwnd, L"翻译请求正在进行，请等请求完成后再关闭窗口。", L"翻译", MB_ICONINFORMATION);
                return 0;
            }
            DestroyWindow(hwnd);
            return 0;
        }
        break;
    case WM_TRANSLATOR_CONFIG_SAVED:
        StartTranslation(hwnd, state);
        return 0;
    case WM_TRANSLATION_FINISHED: {
        std::unique_ptr<TranslatePayload> payload(reinterpret_cast<TranslatePayload*>(lParam));
        if (!state || !payload) return 0;
        state->busy = false;
        EnableWindow(state->translateButton, TRUE);
        if (payload->success) {
            state->translatedText = payload->translated;
            SetWindowTextW(state->translatedEdit, state->translatedText.c_str());
            SetWindowTextW(state->status, L"翻译完成。目标语言：中文（简体）。");
            Store store;
            store.AddTranslationHistory(state->sourceText, state->translatedText, L"zh-Hans");
        } else {
            Store store;
            std::wstring cached;
            if (store.FindTranslationHistory(state->sourceText, L"zh-Hans", cached)) {
                state->translatedText = cached;
                SetWindowTextW(state->translatedEdit, cached.c_str());
                std::wstring status = L"联网翻译失败，已使用本地 SQLite 历史缓存。原因：" + payload->error;
                SetWindowTextW(state->status, status.c_str());
            } else {
                std::wstring status = L"翻译失败：" + payload->error;
                SetWindowTextW(state->status, status.c_str());
            }
        }
        return 0;
    }
    case WM_CLOSE:
        if (state && state->busy) {
            MessageBoxW(hwnd, L"翻译请求正在进行，请等请求完成后再关闭窗口。", L"翻译", MB_ICONINFORMATION);
            return 0;
        }
        DestroyWindow(hwnd);
        return 0;
    case WM_DESTROY:
        delete state;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
        return 0;
    }
    return DefWindowProcW(hwnd, message, wParam, lParam);
}
} // namespace

void OpenOcrTool(HWND owner, const std::vector<BYTE>& png) {
    if (png.empty()) {
        MessageBoxW(owner, L"当前图片数据为空，无法识别。", L"文字识别", MB_OK | MB_ICONINFORMATION);
        return;
    }

    WindowsOcrResult result = RecognizeWindowsOcrPng(png);
    if (!result.error.empty()) {
        MessageBoxW(owner, result.error.c_str(), L"文字识别", MB_OK | MB_ICONINFORMATION);
        return;
    }
    if (!EnsureWindowClass(OCR_RESULT_CLASS, OcrResultWndProc)) {
        MessageBoxW(owner, L"无法创建 OCR 结果窗口。", L"文字识别", MB_OK | MB_ICONWARNING);
        return;
    }

    auto* state = new (std::nothrow) OcrResultState();
    if (!state) return;
    state->result = std::move(result);
    state->image = BitmapFromPng(png);
    if (!state->image || state->image->GetLastStatus() != Gdiplus::Ok) {
        delete state;
        MessageBoxW(owner, L"识别已完成，但无法加载原图进行位置显示。", L"文字识别", MB_OK | MB_ICONWARNING);
        return;
    }

    // 获取编辑窗口所在显示器的工作区，结果窗按“原图 + 固定 360px 文本栏”布局。
    RECT work{};
    HMONITOR monitor = owner && IsWindow(owner)
        ? MonitorFromWindow(owner, MONITOR_DEFAULTTONEAREST)
        : MonitorFromPoint(POINT{ 0, 0 }, MONITOR_DEFAULTTOPRIMARY);
    MONITORINFO monitorInfo{ sizeof(monitorInfo) };
    if (monitor && GetMonitorInfoW(monitor, &monitorInfo)) work = monitorInfo.rcWork;
    else SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);

    const int workWidth = std::max(640, static_cast<int>(work.right - work.left));
    const int workHeight = std::max(420, static_cast<int>(work.bottom - work.top));
    const int maxClientWidth = std::max(520, std::min(1440, workWidth - 40));
    const int maxClientHeight = std::max(320, std::min(900, workHeight - 110));
    const double sourceWidth = std::max<uint32_t>(1, state->result.imageWidth);
    const double sourceHeight = std::max<uint32_t>(1, state->result.imageHeight);
    const int maxImageWidth = std::max(160, maxClientWidth - OCR_TEXT_PANEL_WIDTH - 36);
    const int maxImageHeight = std::max(140, maxClientHeight - 36);
    const double displayScale = std::min(
        static_cast<double>(maxImageWidth) / sourceWidth,
        static_cast<double>(maxImageHeight) / sourceHeight);
    const int displayWidth = std::max(1, static_cast<int>(std::lround(sourceWidth * displayScale)));
    const int displayHeight = std::max(1, static_cast<int>(std::lround(sourceHeight * displayScale)));
    // 根据原图比例确定窗口高度，使右侧文本栏与左侧图片区域等高。
    const int clientWidth = displayWidth + 36 + OCR_TEXT_PANEL_WIDTH;
    const int clientHeight = displayHeight + 36;
    const DWORD style = WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN;
    const DWORD exStyle = WS_EX_APPWINDOW;
    RECT outer{ 0, 0, clientWidth, clientHeight };
    AdjustWindowRectEx(&outer, style, FALSE, exStyle);
    const int windowWidth = outer.right - outer.left;
    const int windowHeight = outer.bottom - outer.top;
    int x = work.left + (static_cast<int>(work.right - work.left) - windowWidth) / 2;
    int y = work.top + (static_cast<int>(work.bottom - work.top) - windowHeight) / 2;
    x = std::clamp(x, static_cast<int>(work.left),
        std::max(static_cast<int>(work.left), static_cast<int>(work.right) - windowWidth));
    y = std::clamp(y, static_cast<int>(work.top),
        std::max(static_cast<int>(work.top), static_cast<int>(work.bottom) - windowHeight));

    HWND dialog = CreateWindowExW(exStyle,
        OCR_RESULT_CLASS, L"图片文字识别",
        style,
        x, y, windowWidth, windowHeight, owner, nullptr, GetModuleHandleW(nullptr), state);
    if (!dialog) {
        delete state;
        MessageBoxW(owner, L"无法打开 OCR 结果窗口。", L"文字识别", MB_OK | MB_ICONWARNING);
        return;
    }
    if (!CreateOcrTextControl(dialog, state)) {
        DestroyWindow(dialog);
        MessageBoxW(owner, L"无法创建右侧识别文本区域。", L"文字识别", MB_OK | MB_ICONWARNING);
        return;
    }
    ShowWindow(dialog, SW_SHOW);
    UpdateWindow(dialog);
    SetForegroundWindow(dialog);
    SetFocus(state->textView);
}

void OpenTranslateTool(HWND owner, const std::vector<BYTE>& png) {
    if (png.empty()) {
        MessageBoxW(owner, L"当前图片数据为空，无法翻译。", L"文字翻译", MB_ICONINFORMATION);
        return;
    }

    WindowsOcrResult recognized = RecognizeWindowsOcrPng(png);
    if (!recognized.error.empty()) {
        MessageBoxW(owner, recognized.error.c_str(), L"文字翻译", MB_OK | MB_ICONINFORMATION);
        return;
    }
    if (!EnsureWindowClass(TRANSLATE_RESULT_CLASS, TranslateResultWndProc)) {
        MessageBoxW(owner, recognized.text.c_str(), L"文字翻译", MB_OK | MB_ICONINFORMATION);
        return;
    }

    auto* state = new (std::nothrow) TranslateState();
    if (!state) return;
    state->sourceText = std::move(recognized.text);

    RECT ownerRect{};
    if (owner && IsWindow(owner)) GetWindowRect(owner, &ownerRect);
    else SystemParametersInfoW(SPI_GETWORKAREA, 0, &ownerRect, 0);
    RECT work{}; SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
    constexpr int width = 980, height = 660;
    int x = ownerRect.left + (ownerRect.right - ownerRect.left - width) / 2;
    int y = ownerRect.top + (ownerRect.bottom - ownerRect.top - height) / 2;
    x = std::clamp(x, static_cast<int>(work.left), static_cast<int>(work.right) - width);
    y = std::clamp(y, static_cast<int>(work.top), static_cast<int>(work.bottom) - height);

    HWND dialog = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_DLGMODALFRAME,
        TRANSLATE_RESULT_CLASS, L"图片文字翻译",
        WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_CLIPCHILDREN,
        x, y, width, height, owner, nullptr, GetModuleHandleW(nullptr), state);
    if (!dialog) { delete state; return; }
    ShowWindow(dialog, SW_SHOW);
    UpdateWindow(dialog);
    SetForegroundWindow(dialog);
    StartTranslation(dialog, state);
}
