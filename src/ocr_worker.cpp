#include "ocr_worker.h"
#include <windows.h>
#include <filesystem>
#include <mutex>
#include <string>
#include <vector>
#include <algorithm>
#include <cstdio>

namespace {
struct WorkerRuntime {
    HANDLE pipe = INVALID_HANDLE_VALUE;
    HANDLE process = nullptr;
    HANDLE job = nullptr;
    std::mutex gate;
    ~WorkerRuntime() { Stop(); }
    void Stop() {
        if (pipe != INVALID_HANDLE_VALUE) {
            DWORD ignored = 0;
            const int32_t quit = 0;
            WriteFile(pipe, &quit, sizeof(quit), &ignored, nullptr);
            FlushFileBuffers(pipe);
            DisconnectNamedPipe(pipe);
            CloseHandle(pipe);
            pipe = INVALID_HANDLE_VALUE;
        }
        if (process) {
            if (WaitForSingleObject(process, 250) == WAIT_TIMEOUT) TerminateProcess(process, 1);
            CloseHandle(process);
            process = nullptr;
        }
        if (job) { CloseHandle(job); job = nullptr; }
    }
};
WorkerRuntime g_worker;

static std::wstring ModuleDirectory() {
    wchar_t path[32768]{};
    constexpr DWORD capacity = static_cast<DWORD>(sizeof(path) / sizeof(path[0]));
    DWORD n = GetModuleFileNameW(nullptr, path, capacity);
    if (!n || n >= capacity) return L".";
    return std::filesystem::path(path).parent_path().wstring();
}

static bool WriteAll(HANDLE h, const void* data, size_t size) {
    const BYTE* p = static_cast<const BYTE*>(data);
    while (size) {
        DWORD chunk = static_cast<DWORD>(std::min<size_t>(size, 1u << 20));
        DWORD written = 0;
        if (!WriteFile(h, p, chunk, &written, nullptr) || written == 0) return false;
        p += written; size -= written;
    }
    return true;
}
static bool ReadAll(HANDLE h, void* data, size_t size) {
    BYTE* p = static_cast<BYTE*>(data);
    while (size) {
        DWORD chunk = static_cast<DWORD>(std::min<size_t>(size, 1u << 20));
        DWORD read = 0;
        if (!ReadFile(h, p, chunk, &read, nullptr) || read == 0) return false;
        p += read; size -= read;
    }
    return true;
}
static bool WriteDotNetString(HANDLE h, const std::string& value) {
    uint32_t n = static_cast<uint32_t>(value.size());
    BYTE prefix[5]{}; int count = 0;
    while (n >= 0x80) { prefix[count++] = static_cast<BYTE>(n | 0x80); n >>= 7; }
    prefix[count++] = static_cast<BYTE>(n);
    return WriteAll(h, prefix, count) && WriteAll(h, value.data(), value.size());
}
static bool ReadDotNetString(HANDLE h, std::wstring& value, uint32_t maxBytes = 32u * 1024u * 1024u) {
    uint32_t length = 0; int shift = 0;
    for (int i = 0; i < 5; ++i) {
        BYTE b = 0; if (!ReadAll(h, &b, 1)) return false;
        length |= static_cast<uint32_t>(b & 0x7F) << shift;
        if ((b & 0x80) == 0) break;
        shift += 7;
        if (i == 4) return false;
    }
    if (length > maxBytes) return false;
    std::string utf8(length, '\0');
    if (length && !ReadAll(h, utf8.data(), length)) return false;
    value = Utf8ToWide(utf8);
    return true;
}
static bool ReadCount(HANDLE h, int32_t& value, int32_t maxValue) {
    if (!ReadAll(h, &value, sizeof(value))) return false;
    return value >= 0 && value <= maxValue;
}
static bool WriteTempPng(const std::vector<BYTE>& png, std::wstring& path) {
    wchar_t tempDir[MAX_PATH]{};
    DWORD n = GetTempPathW(MAX_PATH, tempDir);
    if (!n || n >= MAX_PATH) return false;
    wchar_t tempName[MAX_PATH]{};
    if (!GetTempFileNameW(tempDir, L"lno", 0, tempName)) return false;
    path = tempName;
    path += L".png";
    DeleteFileW(tempName);
    HANDLE file = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                              FILE_ATTRIBUTE_TEMPORARY, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    bool ok = WriteAll(file, png.data(), png.size());
    FlushFileBuffers(file);
    CloseHandle(file);
    if (!ok) DeleteFileW(path.c_str());
    return ok;
}
static bool StartWorker(std::wstring& error) {
    g_worker.Stop();
    std::wstring exe = ModuleDirectory() + L"\\ocr\\LinuoOcrWorker.exe";
    if (!std::filesystem::exists(exe)) {
        exe = ModuleDirectory() + L"\\build\\ocr\\LinuoOcrWorker.exe";
    }
    if (!std::filesystem::exists(exe)) {
        error = L"未找到本地 PP-OCRv6 运行组件。请运行 build_manual.bat 或重新安装完整版本。";
        return false;
    }
    const std::wstring pipeName = L"LinuoOcrWorker_" + std::to_wstring(GetCurrentProcessId()) + L"_" +
        std::to_wstring(GetTickCount64());
    const std::wstring pipePath = L"\\\\.\\pipe\\" + pipeName;
    g_worker.pipe = CreateNamedPipeW(pipePath.c_str(), PIPE_ACCESS_DUPLEX,
        PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_NOWAIT | PIPE_REJECT_REMOTE_CLIENTS,
        1, 1024 * 1024, 1024 * 1024, 30000, nullptr);
    if (g_worker.pipe == INVALID_HANDLE_VALUE) {
        error = L"无法创建 OCR 本地通信管道，错误码：" + std::to_wstring(GetLastError());
        return false;
    }

    std::wstring command = L"\"" + exe + L"\" --pipe \"" + pipeName + L"\"";
    std::vector<wchar_t> mutableCommand(command.begin(), command.end());
    mutableCommand.push_back(L'\0');
    STARTUPINFOW si{ sizeof(si) }; si.dwFlags = STARTF_USESHOWWINDOW; si.wShowWindow = SW_HIDE;
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(exe.c_str(), mutableCommand.data(), nullptr, nullptr, FALSE,
            CREATE_NO_WINDOW | CREATE_UNICODE_ENVIRONMENT, nullptr, ModuleDirectory().c_str(), &si, &pi)) {
        error = L"无法启动 PP-OCRv6 工作进程，错误码：" + std::to_wstring(GetLastError());
        g_worker.Stop();
        return false;
    }
    CloseHandle(pi.hThread);
    g_worker.process = pi.hProcess;
    g_worker.job = CreateJobObjectW(nullptr, nullptr);
    if (g_worker.job) {
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION info{};
        info.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
        if (SetInformationJobObject(g_worker.job, JobObjectExtendedLimitInformation, &info, sizeof(info)))
            AssignProcessToJobObject(g_worker.job, g_worker.process);
    }
    bool connected = false;
    const ULONGLONG deadline = GetTickCount64() + 60000;
    while (GetTickCount64() < deadline) {
        if (ConnectNamedPipe(g_worker.pipe, nullptr)) { connected = true; break; }
        const DWORD pipeError = GetLastError();
        if (pipeError == ERROR_PIPE_CONNECTED) { connected = true; break; }
        if (pipeError != ERROR_PIPE_LISTENING && pipeError != ERROR_NO_DATA) {
            error = L"PP-OCRv6 工作进程连接失败，错误码：" + std::to_wstring(pipeError);
            g_worker.Stop(); return false;
        }
        if (WaitForSingleObject(g_worker.process, 20) == WAIT_OBJECT_0) {
            error = L"PP-OCRv6 工作进程启动后立即退出，请检查 OCR 运行文件。";
            g_worker.Stop(); return false;
        }
        Sleep(20);
    }
    if (!connected) { error = L"等待 PP-OCRv6 工作进程连接超时（60 秒）。"; g_worker.Stop(); return false; }
    DWORD pipeMode = PIPE_READMODE_BYTE | PIPE_WAIT;
    if (!SetNamedPipeHandleState(g_worker.pipe, &pipeMode, nullptr, nullptr)) {
        error = L"无法切换 OCR 通信管道为阻塞模式。"; g_worker.Stop(); return false;
    }
    return true;
}

static bool ReadOcrResponse(HANDLE pipe, WindowsOcrResult& output, std::wstring& error) {
    int32_t status = 0;
    if (!ReadAll(pipe, &status, sizeof(status))) { error = L"读取 PP-OCRv6 响应失败。"; return false; }
    if (status != 0) {
        if (!ReadDotNetString(pipe, error, 4096 * 4)) error = L"PP-OCRv6 识别失败，且无法读取错误信息。";
        return false;
    }
    if (!ReadAll(pipe, &output.imageWidth, sizeof(output.imageWidth)) ||
        !ReadAll(pipe, &output.imageHeight, sizeof(output.imageHeight)) ||
        !ReadDotNetString(pipe, output.text)) {
        error = L"PP-OCRv6 响应数据不完整。"; return false;
    }
    int32_t lineCount = 0;
    if (!ReadCount(pipe, lineCount, 200000)) { error = L"PP-OCRv6 行坐标数据无效。"; return false; }
    output.lines.reserve(static_cast<size_t>(lineCount));
    for (int32_t i = 0; i < lineCount; ++i) {
        WindowsOcrLine line;
        if (!ReadDotNetString(pipe, line.text, 1024 * 1024) ||
            !ReadAll(pipe, &line.x, sizeof(float)) || !ReadAll(pipe, &line.y, sizeof(float)) ||
            !ReadAll(pipe, &line.width, sizeof(float)) || !ReadAll(pipe, &line.height, sizeof(float)) ||
            !ReadAll(pipe, &line.textStart, sizeof(line.textStart)) ||
            !ReadAll(pipe, &line.textLength, sizeof(line.textLength))) {
            error = L"PP-OCRv6 行坐标数据损坏。"; return false;
        }
        output.lines.push_back(std::move(line));
    }
    int32_t charCount = 0;
    if (!ReadCount(pipe, charCount, 1000000)) { error = L"PP-OCRv6 字符坐标数据无效。"; return false; }
    output.characters.reserve(static_cast<size_t>(charCount));
    for (int32_t i = 0; i < charCount; ++i) {
        WindowsOcrCharacter ch;
        if (!ReadDotNetString(pipe, ch.text, 1024) ||
            !ReadAll(pipe, &ch.x, sizeof(float)) || !ReadAll(pipe, &ch.y, sizeof(float)) ||
            !ReadAll(pipe, &ch.width, sizeof(float)) || !ReadAll(pipe, &ch.height, sizeof(float)) ||
            !ReadAll(pipe, &ch.textStart, sizeof(ch.textStart)) ||
            !ReadAll(pipe, &ch.textLength, sizeof(ch.textLength))) {
            error = L"PP-OCRv6 字符坐标数据损坏。"; return false;
        }
        output.characters.push_back(std::move(ch));
    }
    output.engineName = L"PP-OCRv6 Tiny（本地 CPU）";
    return true;
}
} // namespace

WindowsOcrResult RecognizePpOcrPng(const std::vector<BYTE>& pngData) {
    WindowsOcrResult output;
    if (pngData.empty()) { output.error = L"图片数据为空。"; return output; }
    std::lock_guard<std::mutex> lock(g_worker.gate);
    std::wstring tempPath, error;
    if (!WriteTempPng(pngData, tempPath)) { output.error = L"无法创建 OCR 临时图片。"; return output; }
    auto cleanup = [&]() { if (!tempPath.empty()) DeleteFileW(tempPath.c_str()); };

    bool ok = true;
    if (g_worker.pipe == INVALID_HANDLE_VALUE || !g_worker.process ||
        WaitForSingleObject(g_worker.process, 0) != WAIT_TIMEOUT) {
        ok = StartWorker(error);
    }
    if (ok) {
        const int32_t command = 1;
        const std::string pathUtf8 = WideToUtf8(tempPath);
        ok = WriteAll(g_worker.pipe, &command, sizeof(command)) && WriteDotNetString(g_worker.pipe, pathUtf8);
        if (ok) ok = ReadOcrResponse(g_worker.pipe, output, error);
        if (!ok && output.error.empty()) {
            g_worker.Stop();
        }
    }
    cleanup();
    if (!ok) output.error = error.empty() ? L"PP-OCRv6 本地识别失败。" : error;
    else if (output.text.empty()) output.error = L"PP-OCRv6 没有识别到可读文字。";
    return output;
}

WindowsOcrResult RecognizePreferredOcrPng(const std::vector<BYTE>& pngData) {
    WindowsOcrResult pp = RecognizePpOcrPng(pngData);
    if (pp.error.empty() && !pp.text.empty()) return pp;

    const std::wstring ppError = pp.error;
    WindowsOcrResult native = RecognizeWindowsOcrPng(pngData);
    if (native.error.empty() && !native.text.empty()) {
        native.engineName = L"Windows 原生 OCR（PP-OCRv6 不可用时自动备用）";
        return native;
    }
    if (native.error.empty()) native.error = L"Windows 原生 OCR 未识别到文字。";
    native.error = L"PP-OCRv6 主引擎不可用：" + ppError + L"\r\n\r\nWindows OCR 备用引擎也不可用：" + native.error;
    return native;
}
