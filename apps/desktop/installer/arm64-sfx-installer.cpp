// Native 64-bit ARM64 self-extracting installer for DeepSeek Harness Desktop.
// Built with MSVC ARM64 (/MT) so it runs natively on Windows 11 ARM64 and PocketNT (no 32-bit WoW64/NSIS).

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <commctrl.h>
#include <objbase.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shobjidl.h>

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace {

constexpr char kPayloadMagic[16] = {'D', 'S', 'H', 'A', 'R', 'M', '6', '4', 'Z', 'I', 'P', 'V', '1', '\0', '\0', '\0'};
constexpr UINT kMsgStatus = WM_APP + 1;
constexpr UINT kMsgDone = WM_APP + 2;

struct PayloadHeader {
    char magic[16];
    uint64_t zipSize;
};
static_assert(sizeof(PayloadHeader) == 24, "PayloadHeader must be 24 bytes");

struct Options {
    bool silent = false;
    bool noLaunch = false;
    bool noShortcuts = false;
    std::wstring installDir;
};

struct UiStrings {
    const wchar_t* title;
    const wchar_t* preparing;
    const wchar_t* extracting;
    const wchar_t* installing;
    const wchar_t* shortcuts;
    const wchar_t* launching;
    const wchar_t* errTitle;
};

bool IsChineseUi() {
    return PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_CHINESE;
}

UiStrings GetStrings() {
    if (IsChineseUi()) {
        return {
            L"DeepSeek Harness (ARM64) \u5b89\u88c5\u7a0b\u5e8f",
            L"\u6b63\u5728\u8bfb\u53d6\u5b89\u88c5\u5305\u6570\u636e...",
            L"\u6b63\u5728\u89e3\u538b DeepSeek Harness (ARM64) \u6587\u4ef6\uff0c\u8bf7\u7a0d\u5019...",
            L"\u6b63\u5728\u5b8c\u6210\u5b89\u88c5\u76ee\u5f55\u90e8\u7f72...",
            L"\u6b63\u5728\u521b\u5efa\u684c\u9762\u4e0e\u5f00\u59cb\u83dc\u5355\u5feb\u6377\u65b9\u5f0f...",
            L"\u5b89\u88c5\u5b8c\u6210\uff0c\u6b63\u5728\u542f\u52a8 DeepSeek Harness...",
            L"DeepSeek Harness \u5b89\u88c5\u5931\u8d25",
        };
    }
    return {
        L"DeepSeek Harness (ARM64) Installer",
        L"Reading installer package...",
        L"Extracting DeepSeek Harness (ARM64), please wait...",
        L"Finalizing installation directory...",
        L"Creating Desktop and Start Menu shortcuts...",
        L"Installation complete, launching DeepSeek Harness...",
        L"DeepSeek Harness Installation Failed",
    };
}

std::wstring GetEnvString(const wchar_t* name) {
    DWORD len = GetEnvironmentVariableW(name, nullptr, 0);
    if (len == 0) return L"";
    std::wstring value(len, L'\0');
    DWORD written = GetEnvironmentVariableW(name, value.data(), len);
    value.resize(written);
    return value;
}

std::wstring GetTempDir() {
    wchar_t buf[MAX_PATH] = {};
    DWORD len = GetTempPathW(MAX_PATH, buf);
    if (len == 0 || len >= MAX_PATH) return L".";
    std::wstring path(buf, len);
    while (!path.empty() && (path.back() == L'\\' || path.back() == L'/')) path.pop_back();
    return path;
}

std::wstring DefaultInstallDir() {
    std::wstring localAppData = GetEnvString(L"LOCALAPPDATA");
    if (localAppData.empty()) {
        wchar_t buf[MAX_PATH] = {};
        if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_LOCAL_APPDATA, nullptr, 0, buf))) {
            localAppData = buf;
        }
    }
    if (localAppData.empty()) return L"C:\\Program Files\\DeepSeek Harness";
    return localAppData + L"\\Programs\\DeepSeek Harness";
}

bool EnsureDirectory(const std::wstring& dir) {
    int rc = SHCreateDirectoryExW(nullptr, dir.c_str(), nullptr);
    return rc == ERROR_SUCCESS || rc == ERROR_ALREADY_EXISTS || rc == ERROR_FILE_EXISTS;
}

void RemoveTree(const std::wstring& dir) {
    DWORD attrs = GetFileAttributesW(dir.c_str());
    if (attrs == INVALID_FILE_ATTRIBUTES) return;
    if ((attrs & FILE_ATTRIBUTE_REPARSE_POINT) != 0) {
        if ((attrs & FILE_ATTRIBUTE_DIRECTORY) != 0) RemoveDirectoryW(dir.c_str());
        else DeleteFileW(dir.c_str());
        return;
    }
    if ((attrs & FILE_ATTRIBUTE_DIRECTORY) == 0) {
        SetFileAttributesW(dir.c_str(), FILE_ATTRIBUTE_NORMAL);
        DeleteFileW(dir.c_str());
        return;
    }
    WIN32_FIND_DATAW fd{};
    HANDLE h = FindFirstFileW((dir + L"\\*").c_str(), &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            if (wcscmp(fd.cFileName, L".") == 0 || wcscmp(fd.cFileName, L"..") == 0) continue;
            std::wstring full = dir + L"\\" + fd.cFileName;
            if ((fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0) {
                if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0) RemoveDirectoryW(full.c_str());
                else DeleteFileW(full.c_str());
            } else if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0) {
                RemoveTree(full);
            } else {
                SetFileAttributesW(full.c_str(), FILE_ATTRIBUTE_NORMAL);
                DeleteFileW(full.c_str());
            }
        } while (FindNextFileW(h, &fd));
        FindClose(h);
    }
    SetFileAttributesW(dir.c_str(), FILE_ATTRIBUTE_NORMAL);
    RemoveDirectoryW(dir.c_str());
}

bool ReadExact(HANDLE file, void* buffer, DWORD size) {
    auto* ptr = static_cast<uint8_t*>(buffer);
    DWORD remaining = size;
    while (remaining > 0) {
        DWORD got = 0;
        if (!ReadFile(file, ptr, remaining, &got, nullptr) || got == 0) return false;
        ptr += got;
        remaining -= got;
    }
    return true;
}

bool WriteExact(HANDLE file, const void* buffer, DWORD size) {
    const auto* ptr = static_cast<const uint8_t*>(buffer);
    DWORD remaining = size;
    while (remaining > 0) {
        DWORD written = 0;
        if (!WriteFile(file, ptr, remaining, &written, nullptr) || written == 0) return false;
        ptr += written;
        remaining -= written;
    }
    return true;
}

bool LocateOverlayPayload(HANDLE selfFile, uint64_t& zipOffset, uint64_t& zipSize, std::wstring& err) {
    IMAGE_DOS_HEADER dos{};
    LARGE_INTEGER zero{};
    if (!SetFilePointerEx(selfFile, zero, nullptr, FILE_BEGIN) || !ReadExact(selfFile, &dos, sizeof(dos))) {
        err = L"Failed to read DOS header.";
        return false;
    }
    if (dos.e_magic != IMAGE_DOS_SIGNATURE) {
        err = L"Invalid executable DOS signature.";
        return false;
    }
    LARGE_INTEGER ntPos{};
    ntPos.QuadPart = dos.e_lfanew;
    IMAGE_NT_HEADERS64 nt{};
    if (!SetFilePointerEx(selfFile, ntPos, nullptr, FILE_BEGIN) || !ReadExact(selfFile, &nt, sizeof(nt))) {
        err = L"Failed to read PE64 headers.";
        return false;
    }
    if (nt.Signature != IMAGE_NT_SIGNATURE || nt.FileHeader.NumberOfSections == 0) {
        err = L"Invalid PE64 headers.";
        return false;
    }
    LARGE_INTEGER secPos{};
    secPos.QuadPart = static_cast<LONGLONG>(dos.e_lfanew) + sizeof(DWORD) + sizeof(IMAGE_FILE_HEADER) +
                      nt.FileHeader.SizeOfOptionalHeader;
    if (!SetFilePointerEx(selfFile, secPos, nullptr, FILE_BEGIN)) {
        err = L"Failed to seek PE section table.";
        return false;
    }
    uint64_t overlayStart = 0;
    for (WORD i = 0; i < nt.FileHeader.NumberOfSections; ++i) {
        IMAGE_SECTION_HEADER sec{};
        if (!ReadExact(selfFile, &sec, sizeof(sec))) {
            err = L"Failed to read PE section table.";
            return false;
        }
        uint64_t end = static_cast<uint64_t>(sec.PointerToRawData) + static_cast<uint64_t>(sec.SizeOfRawData);
        if (end > overlayStart) overlayStart = end;
    }

    LARGE_INTEGER headerPos{};
    headerPos.QuadPart = static_cast<LONGLONG>(overlayStart);
    PayloadHeader hdr{};
    if (!SetFilePointerEx(selfFile, headerPos, nullptr, FILE_BEGIN) || !ReadExact(selfFile, &hdr, sizeof(hdr))) {
        err = L"Embedded installation payload header was not found.";
        return false;
    }
    if (memcmp(hdr.magic, kPayloadMagic, sizeof(kPayloadMagic)) != 0 || hdr.zipSize == 0) {
        err = L"Embedded installation payload header is invalid.";
        return false;
    }
    zipOffset = overlayStart + sizeof(PayloadHeader);
    zipSize = hdr.zipSize;
    return true;
}

bool ExtractPayloadZip(const std::wstring& selfPath, const std::wstring& outZipPath, std::wstring& err) {
    HANDLE selfFile = CreateFileW(selfPath.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                                  FILE_ATTRIBUTE_NORMAL, nullptr);
    if (selfFile == INVALID_HANDLE_VALUE) {
        err = L"Could not open installer executable for reading.";
        return false;
    }
    uint64_t zipOffset = 0;
    uint64_t zipSize = 0;
    if (!LocateOverlayPayload(selfFile, zipOffset, zipSize, err)) {
        CloseHandle(selfFile);
        return false;
    }

    LARGE_INTEGER seekPos{};
    seekPos.QuadPart = static_cast<LONGLONG>(zipOffset);
    if (!SetFilePointerEx(selfFile, seekPos, nullptr, FILE_BEGIN)) {
        CloseHandle(selfFile);
        err = L"Could not seek to embedded archive.";
        return false;
    }

    HANDLE outFile = CreateFileW(outZipPath.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                                 FILE_ATTRIBUTE_TEMPORARY, nullptr);
    if (outFile == INVALID_HANDLE_VALUE) {
        CloseHandle(selfFile);
        err = L"Could not create temporary archive file in %TEMP%.";
        return false;
    }

    constexpr size_t kChunk = 4 * 1024 * 1024;
    std::vector<uint8_t> buf(kChunk);
    uint64_t remaining = zipSize;
    bool ok = true;
    while (remaining > 0) {
        DWORD toRead = static_cast<DWORD>(remaining < kChunk ? remaining : kChunk);
        if (!ReadExact(selfFile, buf.data(), toRead) || !WriteExact(outFile, buf.data(), toRead)) {
            ok = false;
            err = L"Failed while copying embedded archive to temporary directory (check free disk space).";
            break;
        }
        remaining -= toRead;
    }

    CloseHandle(outFile);
    CloseHandle(selfFile);
    if (!ok) DeleteFileW(outZipPath.c_str());
    return ok;
}

bool RunProcessWait(const std::wstring& app, const std::wstring& cmdLine, DWORD& exitCode) {
    std::wstring mutableCmd = cmdLine;
    STARTUPINFOW si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(app.empty() ? nullptr : app.c_str(), mutableCmd.data(), nullptr, nullptr, FALSE,
                        CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
        return false;
    }
    WaitForSingleObject(pi.hProcess, INFINITE);
    exitCode = 1;
    GetExitCodeProcess(pi.hProcess, &exitCode);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return true;
}

bool UnpackZipArchive(const std::wstring& zipPath, const std::wstring& destDir, std::wstring& err) {
    if (!EnsureDirectory(destDir)) {
        err = L"Could not create staging directory: " + destDir;
        return false;
    }

    // 1. Primary: Windows 11 built-in native ARM64 tar.exe (bsdtar/libarchive).
    std::wstring sysDir(MAX_PATH, L'\0');
    UINT sysLen = GetSystemDirectoryW(sysDir.data(), MAX_PATH);
    sysDir.resize(sysLen);
    std::wstring tarExe = sysDir + L"\\tar.exe";
    if (GetFileAttributesW(tarExe.c_str()) != INVALID_FILE_ATTRIBUTES) {
        std::wstring cmd = L"\"" + tarExe + L"\" -xf \"" + zipPath + L"\" -C \"" + destDir + L"\"";
        DWORD code = 1;
        if (RunProcessWait(tarExe, cmd, code) && code == 0) {
            return true;
        }
    }

    // 2. Fallback: .NET System.IO.Compression.ZipFile via Windows PowerShell.
    SetEnvironmentVariableW(L"DSH_SFX_ZIP", zipPath.c_str());
    SetEnvironmentVariableW(L"DSH_SFX_DST", destDir.c_str());
    std::wstring psExe = sysDir + L"\\WindowsPowerShell\\v1.0\\powershell.exe";
    std::wstring psCmd =
        L"\"" + psExe +
        L"\" -NoProfile -NonInteractive -ExecutionPolicy Bypass -Command "
        L"\"Add-Type -AssemblyName System.IO.Compression.FileSystem; "
        L"[System.IO.Compression.ZipFile]::ExtractToDirectory($env:DSH_SFX_ZIP, $env:DSH_SFX_DST)\"";
    DWORD psCode = 1;
    bool ran = RunProcessWait(psExe, psCmd, psCode);
    SetEnvironmentVariableW(L"DSH_SFX_ZIP", nullptr);
    SetEnvironmentVariableW(L"DSH_SFX_DST", nullptr);
    if (ran && psCode == 0) {
        return true;
    }

    err = L"Failed to extract archive with both tar.exe and PowerShell ZipFile.";
    return false;
}

void CreateShortcut(const std::wstring& linkPath, const std::wstring& targetExe, const std::wstring& workDir) {
    IShellLinkW* sl = nullptr;
    if (FAILED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&sl)))) return;
    sl->SetPath(targetExe.c_str());
    sl->SetWorkingDirectory(workDir.c_str());
    sl->SetDescription(L"DeepSeek Harness Desktop (ARM64)");
    IPersistFile* pf = nullptr;
    if (SUCCEEDED(sl->QueryInterface(IID_PPV_ARGS(&pf)))) {
        pf->Save(linkPath.c_str(), TRUE);
        pf->Release();
    }
    sl->Release();
}

void InstallShortcuts(const std::wstring& installDir, const std::wstring& exePath) {
    HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    wchar_t buf[MAX_PATH] = {};
    if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_PROGRAMS, nullptr, 0, buf))) {
        std::wstring startDir(buf);
        EnsureDirectory(startDir);
        CreateShortcut(startDir + L"\\DeepSeek Harness.lnk", exePath, installDir);
    }
    if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_DESKTOPDIRECTORY, nullptr, 0, buf))) {
        std::wstring deskDir(buf);
        EnsureDirectory(deskDir);
        CreateShortcut(deskDir + L"\\DeepSeek Harness.lnk", exePath, installDir);
    }
    if (SUCCEEDED(hr)) CoUninitialize();
}

struct WorkerContext {
    Options options;
    UiStrings strings;
    HWND hwnd = nullptr;
    bool ok = false;
    std::wstring error;
};

void PostStatus(HWND hwnd, const wchar_t* text) {
    if (hwnd) PostMessageW(hwnd, kMsgStatus, 0, reinterpret_cast<LPARAM>(text));
}

bool PerformInstall(WorkerContext& ctx) {
    wchar_t selfBuf[MAX_PATH] = {};
    DWORD selfLen = GetModuleFileNameW(nullptr, selfBuf, MAX_PATH);
    if (selfLen == 0 || selfLen >= MAX_PATH) {
        ctx.error = L"Could not resolve installer executable path.";
        return false;
    }
    std::wstring selfPath(selfBuf, selfLen);
    std::wstring installDir = ctx.options.installDir.empty() ? DefaultInstallDir() : ctx.options.installDir;
    while (installDir.size() > 3 && (installDir.back() == L'\\' || installDir.back() == L'/')) {
        installDir.pop_back();
    }
    size_t lastSep = installDir.find_last_of(L"\\/");
    if (lastSep != std::wstring::npos) {
        EnsureDirectory(installDir.substr(0, lastSep));
    }

    PostStatus(ctx.hwnd, ctx.strings.preparing);
    std::wstring tempZip = GetTempDir() + L"\\dsh-arm64-setup-" + std::to_wstring(GetCurrentProcessId()) + L".zip";
    if (!ExtractPayloadZip(selfPath, tempZip, ctx.error)) {
        return false;
    }

    PostStatus(ctx.hwnd, ctx.strings.extracting);
    std::wstring stagingDir = installDir + L".installing";
    RemoveTree(stagingDir);
    bool unpacked = UnpackZipArchive(tempZip, stagingDir, ctx.error);
    DeleteFileW(tempZip.c_str());
    if (!unpacked) {
        RemoveTree(stagingDir);
        return false;
    }

    PostStatus(ctx.hwnd, ctx.strings.installing);
    std::wstring stagedExe = stagingDir + L"\\DeepSeek Harness.exe";
    if (GetFileAttributesW(stagedExe.c_str()) == INVALID_FILE_ATTRIBUTES) {
        RemoveTree(stagingDir);
        ctx.error = L"Extracted package is missing DeepSeek Harness.exe.";
        return false;
    }

    if (GetFileAttributesW(installDir.c_str()) != INVALID_FILE_ATTRIBUTES) {
        std::wstring backupDir = installDir + L".old";
        RemoveTree(backupDir);
        if (!MoveFileExW(installDir.c_str(), backupDir.c_str(), 0)) {
            RemoveTree(installDir);
        } else {
            RemoveTree(backupDir);
        }
    }
    if (!MoveFileExW(stagingDir.c_str(), installDir.c_str(), 0)) {
        RemoveTree(stagingDir);
        ctx.error = L"Could not move extracted files into " + installDir +
                    L". Please close any running DeepSeek Harness instance and retry.";
        return false;
    }

    std::wstring targetExe = installDir + L"\\DeepSeek Harness.exe";
    if (!ctx.options.noShortcuts) {
        PostStatus(ctx.hwnd, ctx.strings.shortcuts);
        InstallShortcuts(installDir, targetExe);
    }

    if (!ctx.options.noLaunch) {
        PostStatus(ctx.hwnd, ctx.strings.launching);
        std::wstring cmd = L"\"" + targetExe + L"\"";
        STARTUPINFOW si{};
        si.cb = sizeof(si);
        PROCESS_INFORMATION pi{};
        if (CreateProcessW(targetExe.c_str(), cmd.data(), nullptr, nullptr, FALSE, 0, nullptr, installDir.c_str(),
                           &si, &pi)) {
            CloseHandle(pi.hThread);
            CloseHandle(pi.hProcess);
        }
    }
    return true;
}

DWORD WINAPI WorkerProc(LPVOID param) {
    auto* ctx = static_cast<WorkerContext*>(param);
    ctx->ok = PerformInstall(*ctx);
    if (ctx->hwnd) PostMessageW(ctx->hwnd, kMsgDone, ctx->ok ? 1 : 0, 0);
    return ctx->ok ? 0 : 1;
}

struct WindowState {
    HWND label = nullptr;
    HWND progress = nullptr;
    WorkerContext* ctx = nullptr;
};

LRESULT CALLBACK InstallerWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    auto* st = reinterpret_cast<WindowState*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    switch (msg) {
    case WM_CREATE: {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(cs->lpCreateParams));
        return 0;
    }
    case kMsgStatus:
        if (st && st->label && lp) SetWindowTextW(st->label, reinterpret_cast<const wchar_t*>(lp));
        return 0;
    case kMsgDone:
        DestroyWindow(hwnd);
        return 0;
    case WM_CLOSE:
        return 0;  // Keep window open until installation finishes to avoid partial state.
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    default:
        return DefWindowProcW(hwnd, msg, wp, lp);
    }
}

Options ParseOptions() {
    Options opt;
    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (!argv) return opt;
    for (int i = 1; i < argc; ++i) {
        std::wstring arg = argv[i];
        if (arg == L"--silent" || arg == L"/S") {
            opt.silent = true;
        } else if (arg == L"--no-launch") {
            opt.noLaunch = true;
        } else if (arg == L"--no-shortcuts") {
            opt.noShortcuts = true;
        } else if (arg == L"--install-dir" && i + 1 < argc) {
            opt.installDir = argv[++i];
        }
    }
    LocalFree(argv);
    return opt;
}

}  // namespace

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, PWSTR, int) {
    SetProcessDPIAware();
    WorkerContext ctx;
    ctx.options = ParseOptions();
    ctx.strings = GetStrings();

    if (ctx.options.silent) {
        if (!PerformInstall(ctx)) {
            fwprintf(stderr, L"ARM64 installer failed: %s\n", ctx.error.c_str());
            return 1;
        }
        return 0;
    }

    INITCOMMONCONTROLSEX icc{sizeof(icc), ICC_PROGRESS_CLASS};
    InitCommonControlsEx(&icc);

    WNDCLASSW wc{};
    wc.lpfnWndProc = InstallerWndProc;
    wc.hInstance = hInstance;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    wc.lpszClassName = L"DshArm64SfxInstaller";
    RegisterClassW(&wc);

    WindowState st;
    st.ctx = &ctx;

    const int width = 460;
    const int height = 140;
    RECT work{};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
    int x = work.left + ((work.right - work.left) - width) / 2;
    int y = work.top + ((work.bottom - work.top) - height) / 2;

    HWND hwnd = CreateWindowExW(
        0, wc.lpszClassName, ctx.strings.title,
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU,
        x, y, width, height, nullptr, nullptr, hInstance, &st);

    if (!hwnd) {
        if (!PerformInstall(ctx)) {
            MessageBoxW(nullptr, ctx.error.c_str(), ctx.strings.errTitle, MB_OK | MB_ICONERROR);
            return 1;
        }
        return 0;
    }

    HFONT font = static_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT));
    st.label = CreateWindowExW(0, L"STATIC", ctx.strings.preparing,
                               WS_CHILD | WS_VISIBLE | SS_LEFT,
                               20, 22, 410, 28, hwnd, nullptr, hInstance, nullptr);
    SendMessageW(st.label, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);

    st.progress = CreateWindowExW(0, PROGRESS_CLASSW, nullptr,
                                  WS_CHILD | WS_VISIBLE | PBS_MARQUEE,
                                  20, 60, 410, 22, hwnd, nullptr, hInstance, nullptr);
    SendMessageW(st.progress, PBM_SETMARQUEE, TRUE, 40);

    ShowWindow(hwnd, SW_SHOW);
    UpdateWindow(hwnd);

    ctx.hwnd = hwnd;
    HANDLE worker = CreateThread(nullptr, 0, WorkerProc, &ctx, 0, nullptr);
    if (!worker) {
        DestroyWindow(hwnd);
        MessageBoxW(nullptr, L"Failed to start installation thread.", ctx.strings.errTitle, MB_OK | MB_ICONERROR);
        return 1;
    }

    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    WaitForSingleObject(worker, INFINITE);
    CloseHandle(worker);

    if (!ctx.ok) {
        MessageBoxW(nullptr, ctx.error.c_str(), ctx.strings.errTitle, MB_OK | MB_ICONERROR);
        return 1;
    }
    return 0;
}
