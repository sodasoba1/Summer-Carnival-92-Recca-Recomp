// ReccaLauncher - native Win32 launcher for the Summer Carnival '92: Recca
// Windows recompilation. It never contains or extracts ROM data: the user
// selects a legally obtained ROM, the launcher validates it, builds the game
// with the bundled build script, and starts the resulting executable.

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define _WIN32_WINNT 0x0A00

#include <windows.h>
#include <commctrl.h>
#include <commdlg.h>
#include <shlobj.h>
#include <shellapi.h>
#include <uxtheme.h>
#include <bcrypt.h>
#include <string>
#include <vector>
#include <algorithm>
#include <iterator>
#include <cstdio>
#include <cstdlib>
#include <cwchar>
#include <cstring>

#include "resource.h"

#ifndef BCRYPT_SHA256_ALGORITHM
#define BCRYPT_SHA256_ALGORITHM L"SHA256"
#endif

#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "comdlg32.lib")
#pragma comment(lib, "bcrypt.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "uxtheme.lib")

#pragma comment(linker, "/manifestdependency:\"type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

namespace {

const wchar_t* kWindowClass = L"ReccaLauncherWindow";
const wchar_t* kWindowTitle = L"Summer Carnival '92: RECCA - Windows Recompilation";

const wchar_t* kExpectedRomSha =
    L"B4197F6D0BB517D5144BFE799E1C03C9FF07048B72884A4487821F1711A59D25";
const wchar_t* kExpectedPayloadSha =
    L"86174A611F526C54E1B08FC102D0867E9F8D3EDB564DFAD845A12414216459EA";

const COLORREF kBg = RGB(13, 14, 20);
const COLORREF kPanel = RGB(24, 26, 36);
const COLORREF kText = RGB(224, 227, 235);
const COLORREF kMuted = RGB(150, 156, 172);
const COLORREF kAccent = RGB(216, 38, 48);
const COLORREF kAccentLight = RGB(242, 86, 92);
const COLORREF kGreen = RGB(82, 205, 128);
const COLORREF kAmber = RGB(238, 186, 82);
const COLORREF kRed = RGB(240, 96, 100);
const COLORREF kCyan = RGB(94, 201, 224);

enum : int {
    IDC_ROM_GROUP = 100,
    IDC_ROM_LABEL,
    IDC_ROM_PATH,
    IDC_BROWSE,
    IDC_ROM_STATUS,
    IDC_BUILD_GROUP,
    IDC_BUILD_STATUS,
    IDC_PROGRESS,
    IDC_LOG,
    IDC_BUILD,
    IDC_OPEN_FOLDER,
    IDC_PLAY,
    IDC_SETTINGS,
    IDC_EXIT,
    IDC_MADE_WITH,
};

enum : UINT {
    WM_APP_BUILD_DONE = WM_APP + 1,
    WM_APP_GAME_EXIT = WM_APP + 2,
};

struct RomInfo {
    bool exists = false;
    bool structureOk = false;
    bool verified = false;
    int mapper = -1;
    int prgBytes = 0;
    int chrBytes = 0;
    std::wstring sha;
    std::wstring payloadSha;
    std::wstring message;
};

struct AppState {
    HWND hwnd = nullptr;
    HWND romLabel = nullptr;
    HWND browse = nullptr;
    HWND romStatus = nullptr;
    HWND buildStatus = nullptr;
    HWND progress = nullptr;
    HWND log = nullptr;
    HWND build = nullptr;
    HWND openFolder = nullptr;
    HWND play = nullptr;
    HWND settings = nullptr;
    HWND exit = nullptr;
    HWND madeWith = nullptr;

    HFONT fontTitle = nullptr;
    HFONT fontKicker = nullptr;
    HFONT fontSub = nullptr;
    HFONT fontNormal = nullptr;
    HFONT fontSmall = nullptr;
    HFONT fontBold = nullptr;
    HFONT fontButton = nullptr;
    HFONT fontPlay = nullptr;
    HFONT fontMono = nullptr;

    HBRUSH bgBrush = nullptr;
    HBRUSH panelBrush = nullptr;

    int dpi = 96;
    RECT romPathRect{};

    std::wstring baseDir;
    std::wstring romPath;
    std::wstring gameExe;
    std::wstring settingsPath;
    std::wstring buildLogPath;

    std::wstring buildDir = L"build-window";
    bool showBuiltInLauncher = false;
    bool pauseUnfocused = false;
    int windowScale = 3;
    int extraScanlines = 0;

    RomInfo rom;
    bool building = false;
    bool gameRunning = false;
    ULONGLONG logOffset = 0;
    HANDLE buildProcess = nullptr;
    DWORD buildThreadId = 0;
};

AppState g;

int D(int value) {
    return MulDiv(value, g.dpi, 96);
}

std::wstring JoinPath(const std::wstring& a, const std::wstring& b) {
    if (a.empty()) return b;
    wchar_t last = a.back();
    if (last == L'\\' || last == L'/') return a + b;
    return a + L"\\" + b;
}

bool FileExists(const std::wstring& path) {
    if (path.empty()) return false;
    DWORD attr = GetFileAttributesW(path.c_str());
    return attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY);
}

bool DirExists(const std::wstring& path) {
    if (path.empty()) return false;
    DWORD attr = GetFileAttributesW(path.c_str());
    return attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY);
}

std::wstring ExeDir() {
    wchar_t buf[MAX_PATH * 4];
    DWORD n = GetModuleFileNameW(nullptr, buf, (DWORD)std::size(buf));
    if (!n) return L".";
    std::wstring path(buf, n);
    size_t slash = path.find_last_of(L"\\/");
    return slash == std::wstring::npos ? L"." : path.substr(0, slash);
}

std::wstring ParentDir(const std::wstring& path) {
    size_t slash = path.find_last_of(L"\\/");
    return slash == std::wstring::npos ? std::wstring() : path.substr(0, slash);
}

std::wstring FileName(const std::wstring& path) {
    size_t slash = path.find_last_of(L"\\/");
    return slash == std::wstring::npos ? path : path.substr(slash + 1);
}

std::wstring Quote(const std::wstring& value) {
    return L"\"" + value + L"\"";
}

std::wstring ToUpper(std::wstring value) {
    for (wchar_t& c : value) { if (c >= L'a' && c <= L'z') c = (wchar_t)(c - L'a' + L'A'); }
    return value;
}

std::wstring Hex(const unsigned char* data, size_t len) {
    static const wchar_t* digits = L"0123456789ABCDEF";
    std::wstring out;
    out.reserve(len * 2);
    for (size_t i = 0; i < len; ++i) {
        out.push_back(digits[data[i] >> 4]);
        out.push_back(digits[data[i] & 15]);
    }
    return out;
}

bool ReadWholeFile(const std::wstring& path, std::vector<unsigned char>& out) {
    HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                           nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER size{};
    if (!GetFileSizeEx(h, &size) || size.QuadPart <= 0 || size.QuadPart > (64LL << 20)) {
        CloseHandle(h);
        return false;
    }
    out.resize((size_t)size.QuadPart);
    size_t done = 0;
    while (done < out.size()) {
        DWORD chunk = 0;
        DWORD want = (DWORD)std::min<size_t>(out.size() - done, 1u << 20);
        if (!ReadFile(h, out.data() + done, want, &chunk, nullptr) || chunk == 0) {
            CloseHandle(h);
            return false;
        }
        done += chunk;
    }
    CloseHandle(h);
    return true;
}

bool Sha256(const unsigned char* data, size_t len, unsigned char out[32]) {
    BCRYPT_ALG_HANDLE alg = nullptr;
    if (BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr, 0) < 0) return false;
    NTSTATUS status = BCryptHash(alg, nullptr, 0, (PUCHAR)data, (ULONG)len, out, 32);
    BCryptCloseAlgorithmProvider(alg, 0);
    return status >= 0;
}

RomInfo ValidateRom(const std::wstring& path) {
    RomInfo info;
    info.exists = FileExists(path);
    if (!info.exists) {
        info.message = L"ROM file not found.";
        return info;
    }

    std::vector<unsigned char> bytes;
    if (!ReadWholeFile(path, bytes)) {
        info.message = L"Could not read the selected file.";
        return info;
    }

    unsigned char fullHash[32]{};
    if (Sha256(bytes.data(), bytes.size(), fullHash)) {
        info.sha = Hex(fullHash, sizeof(fullHash));
    }

    if (bytes.size() < 16 || bytes[0] != 'N' || bytes[1] != 'E' || bytes[2] != 'S' ||
        bytes[3] != 0x1A) {
        info.message = L"Not an iNES/NES 2.0 ROM (missing NES header).";
        return info;
    }

    const bool nes2 = (bytes[7] & 0x0C) == 0x08;
    info.mapper = (bytes[6] >> 4) | (bytes[7] & 0xF0);
    if (nes2) info.mapper |= (bytes[8] & 0x0F) << 8;

    int prgBanks = bytes[4];
    int chrBanks = bytes[5];
    if (nes2 && (bytes[9] & 0x0F) != 0x0F) {
        // NES 2.0 exponent form for large images; not used by Recca, but parse it.
        prgBanks = (1 << (bytes[4] >> 2)) * ((bytes[4] & 3) * 2 + 1);
        chrBanks = (1 << (bytes[5] >> 2)) * ((bytes[5] & 3) * 2 + 1);
    }
    info.prgBytes = prgBanks * 16384;
    info.chrBytes = chrBanks * 8192;

    info.structureOk = info.mapper == 4 && info.prgBytes == 128 * 1024 &&
                       info.chrBytes == 128 * 1024 &&
                       bytes.size() == (size_t)16 + (size_t)info.prgBytes + (size_t)info.chrBytes;

    // The payload hash accepts the same dump with a differing 16-byte header.
    unsigned char payloadHash[32]{};
    if (bytes.size() >= 16 && Sha256(bytes.data() + 16, bytes.size() - 16, payloadHash)) {
        info.payloadSha = Hex(payloadHash, sizeof(payloadHash));
    }

    info.verified = info.structureOk &&
                    (info.sha == kExpectedRomSha || info.payloadSha == kExpectedPayloadSha);

    if (info.verified) {
        info.message = L"Verified: Summer Carnival '92: Recca (Japan) clean dump";
    } else if (!info.structureOk) {
        wchar_t buf[256];
        swprintf_s(buf, L"Unsupported image: mapper %d, PRG %d KB, CHR %d KB. Recca needs MMC3, 128 KB PRG, 128 KB CHR.",
                   info.mapper, info.prgBytes / 1024, info.chrBytes / 1024);
        info.message = buf;
    } else {
        info.message = L"MMC3 Recca image with an unrecognized SHA-256. Use a verified clean dump.";
    }
    return info;
}

std::wstring SettingsPath() {
    // Prefer a portable launcher.ini beside the launcher. If that directory is
    // read-only (for example Program Files), keep settings in %APPDATA%.
    std::wstring portable = JoinPath(g.baseDir, L"launcher.ini");
    if (FileExists(portable)) return portable;
    std::wstring probe = JoinPath(g.baseDir, L".write-test.tmp");
    HANDLE h = CreateFileW(probe.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS,
                           FILE_ATTRIBUTE_TEMPORARY | FILE_FLAG_DELETE_ON_CLOSE, nullptr);
    if (h != INVALID_HANDLE_VALUE) {
        CloseHandle(h);
        return portable;
    }
    wchar_t* appdata = nullptr;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_RoamingAppData, 0, nullptr, &appdata)) && appdata) {
        std::wstring dir = JoinPath(appdata, L"ReccaRecomp");
        CoTaskMemFree(appdata);
        CreateDirectoryW(dir.c_str(), nullptr);
        return JoinPath(dir, L"launcher.ini");
    }
    return portable;
}

std::wstring GetIniString(const wchar_t* key, const wchar_t* fallback) {
    wchar_t buf[MAX_PATH * 4];
    GetPrivateProfileStringW(L"Launcher", key, fallback, buf, (DWORD)std::size(buf),
                             g.settingsPath.c_str());
    return buf;
}

int GetIniInt(const wchar_t* key, int fallback) {
    return (int)GetPrivateProfileIntW(L"Launcher", key, fallback, g.settingsPath.c_str());
}

void SaveSettings() {
    if (g.settingsPath.empty()) return;
    WritePrivateProfileStringW(L"Launcher", L"RomPath", g.romPath.c_str(), g.settingsPath.c_str());
    WritePrivateProfileStringW(L"Launcher", L"BuildDir", g.buildDir.c_str(), g.settingsPath.c_str());
    WritePrivateProfileStringW(L"Launcher", L"ShowBuiltInLauncher",
                               g.showBuiltInLauncher ? L"1" : L"0", g.settingsPath.c_str());
    WritePrivateProfileStringW(L"Launcher", L"PauseUnfocused",
                               g.pauseUnfocused ? L"1" : L"0", g.settingsPath.c_str());
    wchar_t buf[32];
    swprintf_s(buf, L"%d", g.windowScale);
    WritePrivateProfileStringW(L"Launcher", L"WindowScale", buf, g.settingsPath.c_str());
    swprintf_s(buf, L"%d", g.extraScanlines);
    WritePrivateProfileStringW(L"Launcher", L"ExtraScanlines", buf, g.settingsPath.c_str());
}

void LoadSettings() {
    std::wstring saved = GetIniString(L"RomPath", L"");
    if (!saved.empty()) g.romPath = saved;
    g.buildDir = GetIniString(L"BuildDir", L"build-window");
    if (g.buildDir.empty()) g.buildDir = L"build-window";
    g.showBuiltInLauncher = GetIniInt(L"ShowBuiltInLauncher", 0) != 0;
    g.pauseUnfocused = GetIniInt(L"PauseUnfocused", 0) != 0;
    g.windowScale = std::clamp(GetIniInt(L"WindowScale", 3), 1, 10);
    g.extraScanlines = std::clamp(GetIniInt(L"ExtraScanlines", 0), 0, 512);
}

bool IsBuildScript() {
    return FileExists(JoinPath(g.baseDir, L"build.ps1"));
}

std::wstring FindGameExe() {
    std::vector<std::wstring> candidates;
    auto add = [&](const std::wstring& rel) {
        if (!rel.empty()) candidates.push_back(JoinPath(g.baseDir, rel));
    };
    add(JoinPath(g.buildDir, L"Release\\ReccaRecomp.exe"));
    add(JoinPath(g.buildDir, L"ReccaRecomp.exe"));
    add(L"build-window\\Release\\ReccaRecomp.exe");
    add(L"build\\Release\\ReccaRecomp.exe");
    add(L"build-window\\ReccaRecomp.exe");
    add(L"Release\\ReccaRecomp.exe");
    add(L"ReccaRecomp.exe");
    add(L"game\\ReccaRecomp.exe");

    for (const std::wstring& path : candidates) {
        if (FileExists(path)) return path;
    }
    return L"";
}

void SetControlText(HWND control, const std::wstring& text) {
    if (control) SetWindowTextW(control, text.c_str());
}

void AppendLog(const std::wstring& text) {
    if (!g.log || text.empty()) return;
    if (GetWindowTextLengthW(g.log) > 240000) {
        SetWindowTextW(g.log, L"[Earlier build output trimmed]\r\n");
    }
    int len = GetWindowTextLengthW(g.log);
    SendMessageW(g.log, EM_SETSEL, (WPARAM)len, (LPARAM)len);
    SendMessageW(g.log, EM_REPLACESEL, FALSE, (LPARAM)text.c_str());
    SendMessageW(g.log, EM_SCROLLCARET, 0, 0);
}

void UpdateUi() {
    if (!g.hwnd) return;

    const bool romReady = g.rom.verified;
    const bool gameReady = !g.gameExe.empty();
    const bool busy = g.building || g.gameRunning;

    EnableWindow(g.browse, !g.building);
    EnableWindow(g.build, romReady && !busy && IsBuildScript());
    EnableWindow(g.play, romReady && gameReady && !busy);
    EnableWindow(g.openFolder, !g.building);
    EnableWindow(g.settings, !g.building);

    InvalidateRect(g.hwnd, &g.romPathRect, FALSE);

    if (g.romPath.empty()) {
        SetControlText(g.romStatus, L"Select a clean Recca (Japan) ROM to continue.");
    } else {
        SetControlText(g.romStatus, g.rom.message);
    }

    if (g.building) {
        SetControlText(g.buildStatus, L"Building the recompiled game. This can take several minutes...");
    } else if (g.gameRunning) {
        SetControlText(g.buildStatus, L"Game is running.");
    } else if (!romReady) {
        SetControlText(g.buildStatus, L"Build is locked until a verified ROM is selected.");
    } else if (gameReady) {
        SetControlText(g.buildStatus, L"Ready to play  -  " + FileName(g.gameExe));
    } else if (!IsBuildScript()) {
        SetControlText(g.buildStatus, L"build.ps1 was not found beside the launcher.");
    } else {
        SetControlText(g.buildStatus, L"No game build found. Click Build / Prepare Game.");
    }

    if (g.building) {
        SendMessageW(g.progress, PBM_SETBARCOLOR, 0, (LPARAM)kAmber);
        SendMessageW(g.progress, PBM_SETMARQUEE, TRUE, 35);
    } else {
        SendMessageW(g.progress, PBM_SETMARQUEE, FALSE, 0);
        SendMessageW(g.progress, PBM_SETBARCOLOR, 0, (LPARAM)(gameReady ? kGreen : kAccent));
        SendMessageW(g.progress, PBM_SETPOS, gameReady ? 100 : 0, 0);
    }

    InvalidateRect(g.romStatus, nullptr, TRUE);
    InvalidateRect(g.buildStatus, nullptr, TRUE);
    InvalidateRect(g.play, nullptr, TRUE);
    InvalidateRect(g.build, nullptr, TRUE);
}

bool AutoDetectRom() {
    if (!g.romPath.empty() && FileExists(g.romPath)) return true;
    const wchar_t* names[] = {
        L"Summer Carnival '92 - Recca (Japan) (En).nes",
        L"Summer Carnival '92 - Recca (Japan).nes",
        L"Summer Carnival '92 - Recca (Japan) (En) (Proto).nes",
        L"Recca (Japan) (En).nes",
        L"Recca (Japan).nes",
        L"Recca.nes",
    };
    std::vector<std::wstring> roots = {g.baseDir, JoinPath(g.baseDir, L"roms"),
                                       JoinPath(g.baseDir, L"ROMs")};
    for (const std::wstring& root : roots) {
        for (const wchar_t* name : names) {
            std::wstring path = JoinPath(root, name);
            if (FileExists(path)) {
                g.romPath = path;
                return true;
            }
        }
    }
    // If there is exactly one .nes in the launcher folder or roms/, use it.
    for (const std::wstring& root : roots) {
        WIN32_FIND_DATAW fd{};
        HANDLE find = FindFirstFileW(JoinPath(root, L"*.nes").c_str(), &fd);
        if (find == INVALID_HANDLE_VALUE) continue;
        std::vector<std::wstring> found;
        do {
            if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) found.push_back(JoinPath(root, fd.cFileName));
        } while (FindNextFileW(find, &fd));
        FindClose(find);
        if (found.size() == 1) {
            g.romPath = found[0];
            return true;
        }
    }
    return false;
}

void RefreshRom() {
    g.rom = ValidateRom(g.romPath);
    g.gameExe = FindGameExe();
    UpdateUi();
}

void BrowseForRom() {
    wchar_t file[MAX_PATH * 4] = L"";
    if (!g.romPath.empty()) {
        wcsncpy_s(file, g.romPath.c_str(), _TRUNCATE);
    }
    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = g.hwnd;
    ofn.lpstrFilter = L"NES ROM images (*.nes)\0*.nes\0All files (*.*)\0*.*\0\0";
    ofn.lpstrFile = file;
    ofn.nMaxFile = (DWORD)std::size(file);
    ofn.lpstrTitle = L"Select a legally obtained Summer Carnival '92: Recca ROM";
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY;
    ofn.lpstrDefExt = L"nes";
    if (GetOpenFileNameW(&ofn)) {
        g.romPath = file;
        SaveSettings();
        RefreshRom();
    }
}

void PollBuildLog() {
    if (g.buildLogPath.empty()) return;
    HANDLE h = CreateFileW(g.buildLogPath.c_str(), GENERIC_READ,
                           FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                           nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return;
    LARGE_INTEGER size{};
    if (GetFileSizeEx(h, &size) && (ULONGLONG)size.QuadPart > g.logOffset) {
        LARGE_INTEGER pos{};
        pos.QuadPart = (LONGLONG)g.logOffset;
        SetFilePointerEx(h, pos, nullptr, FILE_BEGIN);
        std::string bytes;
        bytes.resize((size_t)(size.QuadPart - pos.QuadPart));
        DWORD got = 0;
        if (ReadFile(h, bytes.data(), (DWORD)bytes.size(), &got, nullptr) && got) {
            g.logOffset += got;
            bytes.resize(got);
            int wideLen = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, bytes.data(),
                                              (int)bytes.size(), nullptr, 0);
            UINT cp = CP_UTF8;
            DWORD flags = MB_ERR_INVALID_CHARS;
            if (wideLen <= 0) {
                cp = CP_ACP;
                flags = 0;
                wideLen = MultiByteToWideChar(cp, flags, bytes.data(), (int)bytes.size(), nullptr, 0);
            }
            if (wideLen > 0) {
                std::wstring wide((size_t)wideLen, L'\0');
                MultiByteToWideChar(cp, flags, bytes.data(), (int)bytes.size(), wide.data(), wideLen);
                AppendLog(wide);
            }
        }
    }
    CloseHandle(h);
}

struct BuildContext {
    std::wstring command;
    std::wstring cwd;
    std::wstring logPath;
    HWND hwnd;
};

DWORD WINAPI BuildThreadProc(LPVOID param) {
    BuildContext* ctx = (BuildContext*)param;
    SECURITY_ATTRIBUTES sa{};
    sa.nLength = sizeof(sa);
    sa.bInheritHandle = TRUE;

    HANDLE logFile = CreateFileW(ctx->logPath.c_str(), GENERIC_WRITE,
                                 FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, CREATE_ALWAYS,
                                 FILE_ATTRIBUTE_NORMAL, nullptr);
    HANDLE nul = CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa,
                             OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    DWORD exitCode = (DWORD)-1;

    if (logFile != INVALID_HANDLE_VALUE) {
        STARTUPINFOW si{};
        si.cb = sizeof(si);
        si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
        si.wShowWindow = SW_HIDE;
        si.hStdOutput = logFile;
        si.hStdError = logFile;
        si.hStdInput = (nul != INVALID_HANDLE_VALUE) ? nul : GetStdHandle(STD_INPUT_HANDLE);
        PROCESS_INFORMATION pi{};

        std::vector<wchar_t> command(ctx->command.begin(), ctx->command.end());
        command.push_back(L'\0');
        if (CreateProcessW(nullptr, command.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW,
                           nullptr, ctx->cwd.c_str(), &si, &pi)) {
            InterlockedExchangePointer((PVOID volatile*)&g.buildProcess, pi.hProcess);
            WaitForSingleObject(pi.hProcess, INFINITE);
            GetExitCodeProcess(pi.hProcess, &exitCode);
            InterlockedCompareExchangePointer((PVOID volatile*)&g.buildProcess, nullptr,
                                              pi.hProcess);
            CloseHandle(pi.hThread);
            CloseHandle(pi.hProcess);
        } else {
            std::string msg = "Could not start PowerShell. Error " + std::to_string(GetLastError()) + "\r\n";
            DWORD wrote = 0;
            WriteFile(logFile, msg.data(), (DWORD)msg.size(), &wrote, nullptr);
        }
        CloseHandle(logFile);
    }
    if (nul != INVALID_HANDLE_VALUE) CloseHandle(nul);

    if (ctx->hwnd) PostMessageW(ctx->hwnd, WM_APP_BUILD_DONE, (WPARAM)exitCode, 0);
    delete ctx;
    return 0;
}

void StartBuild() {
    if (g.building) return;
    if (!g.rom.verified) {
        MessageBoxW(g.hwnd, L"Select and verify the Recca ROM before building.",
                    L"Verified ROM required", MB_OK | MB_ICONWARNING);
        return;
    }
    std::wstring script = JoinPath(g.baseDir, L"build.ps1");
    if (!FileExists(script)) {
        MessageBoxW(g.hwnd, L"build.ps1 was not found beside ReccaLauncher.exe.",
                    L"Build script missing", MB_OK | MB_ICONERROR);
        return;
    }

    wchar_t tempDir[MAX_PATH]{};
    DWORD n = GetTempPathW((DWORD)std::size(tempDir), tempDir);
    if (!n) wcscpy_s(tempDir, L".\\");
    wchar_t tempName[MAX_PATH]{};
    if (!GetTempFileNameW(tempDir, L"recca", 0, tempName)) {
        MessageBoxW(g.hwnd, L"Could not create a temporary build log.", L"Build error",
                    MB_OK | MB_ICONERROR);
        return;
    }
    g.buildLogPath = tempName;
    g.logOffset = 0;

    std::wstring command = L"powershell.exe -NoLogo -NoProfile -ExecutionPolicy Bypass -File " +
                           Quote(script) + L" -Rom " + Quote(g.romPath) + L" -BuildDir " +
                           Quote(g.buildDir) + L" -Configuration Release";

    BuildContext* ctx = new BuildContext{command, g.baseDir, g.buildLogPath, g.hwnd};
    g.building = true;
    SetControlText(g.log, L"");
    AppendLog(L"Starting build...\r\n" + command + L"\r\n\r\n");
    UpdateUi();
    SetTimer(g.hwnd, 1, 250, nullptr);

    HANDLE thread = CreateThread(nullptr, 0, BuildThreadProc, ctx, 0, &g.buildThreadId);
    if (!thread) {
        g.building = false;
        KillTimer(g.hwnd, 1);
        delete ctx;
        MessageBoxW(g.hwnd, L"Could not start the build thread.", L"Build error",
                    MB_OK | MB_ICONERROR);
        UpdateUi();
    } else {
        CloseHandle(thread);
    }
}

void FinishBuild(DWORD exitCode) {
    if (!g.building) return;
    KillTimer(g.hwnd, 1);
    PollBuildLog();
    g.building = false;
    g.gameExe = FindGameExe();

    if (exitCode == 0 && !g.gameExe.empty()) {
        AppendLog(L"\r\nBuild succeeded: " + g.gameExe + L"\r\n");
        SetControlText(g.buildStatus, L"Build complete. Ready to play.");
        MessageBoxW(g.hwnd, L"The game is built and ready to play.", L"Build complete",
                    MB_OK | MB_ICONINFORMATION);
    } else {
        AppendLog(L"\r\nBuild failed with exit code " + std::to_wstring(exitCode) + L".\r\n");
        SetControlText(g.buildStatus, L"Build failed. See the log above for details.");
        MessageBoxW(g.hwnd,
                    L"The build did not finish successfully.\r\n\r\n"
                    L"Review the build log in the launcher window. Common causes are a missing "
                    L"Visual Studio C++ workload, CMake, or a path containing unusual characters.",
                    L"Build failed", MB_OK | MB_ICONERROR);
    }
    DeleteFileW(g.buildLogPath.c_str());
    g.buildLogPath.clear();
    UpdateUi();
}

std::vector<wchar_t> EnvironmentWith(const wchar_t* name, const wchar_t* value) {
    std::vector<wchar_t> out;
    LPWCH block = GetEnvironmentStringsW();
    if (block) {
        for (const wchar_t* p = block; *p;) {
            size_t len = wcslen(p);
            if (_wcsnicmp(p, name, wcslen(name)) != 0 ||
                p[wcslen(name)] != L'=') {
                out.insert(out.end(), p, p + len + 1);
            }
            p += len + 1;
        }
        FreeEnvironmentStringsW(block);
    }
    std::wstring entry = std::wstring(name) + L"=" + value;
    out.insert(out.end(), entry.begin(), entry.end());
    out.push_back(L'\0');
    return out;
}

struct GameContext {
    HANDLE process;
    HWND hwnd;
};

DWORD WINAPI GameThreadProc(LPVOID param) {
    GameContext* ctx = (GameContext*)param;
    WaitForSingleObject(ctx->process, INFINITE);
    CloseHandle(ctx->process);
    if (ctx->hwnd) PostMessageW(ctx->hwnd, WM_APP_GAME_EXIT, 0, 0);
    delete ctx;
    return 0;
}

void PlayGame() {
    g.gameExe = FindGameExe();
    if (!g.rom.verified) {
        MessageBoxW(g.hwnd, L"Select and verify the Recca ROM before playing.",
                    L"Verified ROM required", MB_OK | MB_ICONWARNING);
        return;
    }
    if (g.gameExe.empty()) {
        int answer = MessageBoxW(g.hwnd,
                                 L"No game build was found. Build it now?",
                                 L"Game not built", MB_YESNO | MB_ICONQUESTION);
        if (answer == IDYES) StartBuild();
        return;
    }

    std::wstring command = Quote(g.gameExe) + L" " + Quote(g.romPath);
    if (g.windowScale != 3) {
        command += L" --scale " + std::to_wstring(std::clamp(g.windowScale, 1, 10));
    }
    if (g.extraScanlines > 0) {
        command += L" --extra-scanlines " + std::to_wstring(std::clamp(g.extraScanlines, 0, 512));
    }
    if (g.pauseUnfocused) command += L" --pause-unfocused";

    std::vector<wchar_t> envStorage;
    LPVOID env = nullptr;
    if (!g.showBuiltInLauncher) {
        envStorage = EnvironmentWith(L"NESRECOMP_NO_LAUNCHER", L"1");
        env = envStorage.data();
    }

    STARTUPINFOW si{};
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi{};
    std::vector<wchar_t> cmd(command.begin(), command.end());
    cmd.push_back(L'\0');
    std::wstring working = ParentDir(g.gameExe);

    if (!CreateProcessW(g.gameExe.c_str(), cmd.data(), nullptr, nullptr, FALSE,
                        CREATE_UNICODE_ENVIRONMENT, env, working.c_str(), &si, &pi)) {
        DWORD err = GetLastError();
        MessageBoxW(g.hwnd,
                    (L"Could not start the game.\r\n\r\n" + g.gameExe + L"\r\n\r\nError " +
                     std::to_wstring(err)).c_str(),
                    L"Launch failed", MB_OK | MB_ICONERROR);
        return;
    }
    CloseHandle(pi.hThread);

    g.gameRunning = true;
    SetControlText(g.buildStatus, L"Game is running...");
    UpdateUi();

    GameContext* ctx = new GameContext{pi.hProcess, g.hwnd};
    HANDLE thread = CreateThread(nullptr, 0, GameThreadProc, ctx, 0, nullptr);
    if (thread) {
        CloseHandle(thread);
    } else {
        CloseHandle(pi.hProcess);
        delete ctx;
        g.gameRunning = false;
        UpdateUi();
    }
}

void OpenGameFolder() {
    std::wstring dir = g.gameExe.empty() ? JoinPath(g.baseDir, g.buildDir) : ParentDir(g.gameExe);
    if (!DirExists(dir)) dir = g.baseDir;
    ShellExecuteW(g.hwnd, L"open", dir.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
}

void SaveSettingsFromDialog(HWND dlg) {
    g.showBuiltInLauncher = IsDlgButtonChecked(dlg, IDC_SET_SKIP) == BST_CHECKED;
    g.pauseUnfocused = IsDlgButtonChecked(dlg, IDC_SET_PAUSE) == BST_CHECKED;

    int sel = (int)SendDlgItemMessageW(dlg, IDC_SET_SCALE, CB_GETCURSEL, 0, 0);
    if (sel >= 0 && sel <= 9) g.windowScale = sel + 1;

    wchar_t buf[64]{};
    GetDlgItemTextW(dlg, IDC_SET_SCAN, buf, (int)std::size(buf));
    int scan = _wtoi(buf);
    if (scan < 0) scan = 0;
    if (scan > 512) scan = 512;
    g.extraScanlines = scan;

    GetDlgItemTextW(dlg, IDC_SET_BUILDDIR, buf, (int)std::size(buf));
    std::wstring dir = buf;
    while (!dir.empty() && (dir.back() == L' ' || dir.back() == L'\t')) dir.pop_back();
    while (!dir.empty() && (dir.front() == L' ' || dir.front() == L'\t')) dir.erase(dir.begin());
    if (!dir.empty()) g.buildDir = dir;

    SaveSettings();
    g.gameExe = FindGameExe();
    UpdateUi();
}

INT_PTR CALLBACK SettingsProc(HWND dlg, UINT msg, WPARAM wParam, LPARAM lParam) {
    (void)lParam;
    switch (msg) {
    case WM_INITDIALOG: {
        CheckDlgButton(dlg, IDC_SET_SKIP, g.showBuiltInLauncher ? BST_CHECKED : BST_UNCHECKED);
        CheckDlgButton(dlg, IDC_SET_PAUSE, g.pauseUnfocused ? BST_CHECKED : BST_UNCHECKED);
        HWND combo = GetDlgItem(dlg, IDC_SET_SCALE);
        for (int i = 1; i <= 10; ++i) {
            std::wstring label = std::to_wstring(i) + L"x";
            if (i == 3) label += L" (default)";
            SendMessageW(combo, CB_ADDSTRING, 0, (LPARAM)label.c_str());
        }
        SendMessageW(combo, CB_SETCURSEL, (WPARAM)(std::clamp(g.windowScale, 1, 10) - 1), 0);
        SetDlgItemInt(dlg, IDC_SET_SCAN, (UINT)std::clamp(g.extraScanlines, 0, 512), FALSE);
        SetDlgItemTextW(dlg, IDC_SET_BUILDDIR, g.buildDir.c_str());
        return TRUE;
    }
    case WM_COMMAND:
        switch (LOWORD(wParam)) {
        case IDOK:
            SaveSettingsFromDialog(dlg);
            EndDialog(dlg, IDOK);
            return TRUE;
        case IDCANCEL:
            EndDialog(dlg, IDCANCEL);
            return TRUE;
        }
        break;
    case WM_CLOSE:
        EndDialog(dlg, IDCANCEL);
        return TRUE;
    }
    return FALSE;
}

void ShowSettings() {
    DialogBoxW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDD_SETTINGS), g.hwnd, SettingsProc);
}

void DrawButton(const DRAWITEMSTRUCT* dis) {
    wchar_t text[256]{};
    GetWindowTextW(dis->hwndItem, text, (int)std::size(text));

    const bool isPlay = dis->CtlID == IDC_PLAY;
    const bool isBuild = dis->CtlID == IDC_BUILD;
    const bool disabled = (dis->itemState & ODS_DISABLED) != 0;
    const bool pressed = (dis->itemState & ODS_SELECTED) != 0;
    const bool focused = (dis->itemState & ODS_FOCUS) != 0;

    COLORREF fill = kPanel;
    COLORREF border = RGB(62, 67, 84);
    COLORREF ink = kText;
    if (isPlay) {
        fill = pressed ? RGB(155, 20, 30) : kAccent;
        border = kAccentLight;
        ink = RGB(255, 255, 255);
    } else if (isBuild) {
        fill = pressed ? RGB(35, 74, 86) : RGB(25, 54, 64);
        border = kCyan;
        ink = RGB(225, 249, 255);
    }
    if (pressed && !isPlay && !isBuild) fill = RGB(42, 45, 58);
    if (disabled) {
        fill = RGB(31, 32, 40);
        border = RGB(48, 50, 60);
        ink = RGB(105, 110, 122);
    }

    HDC dc = dis->hDC;
    RECT rc = dis->rcItem;
    const bool inBuildPanel = dis->CtlID == IDC_BUILD || dis->CtlID == IDC_OPEN_FOLDER;
    FillRect(dc, &rc, inBuildPanel ? g.panelBrush : g.bgBrush);

    HRGN region = CreateRoundRectRgn(rc.left, rc.top, rc.right + 1, rc.bottom + 1,
                                     D(isPlay ? 10 : 7), D(isPlay ? 10 : 7));
    HBRUSH brush = CreateSolidBrush(fill);
    HGDIOBJ oldBrush = SelectObject(dc, brush);
    HPEN pen = CreatePen(PS_SOLID, D(1), border);
    HGDIOBJ oldPen = SelectObject(dc, pen);
    SelectClipRgn(dc, region);
    RoundRect(dc, rc.left, rc.top, rc.right, rc.bottom,
              D(isPlay ? 10 : 7), D(isPlay ? 10 : 7));
    SelectClipRgn(dc, nullptr);
    SelectObject(dc, oldPen);
    SelectObject(dc, oldBrush);
    DeleteObject(pen);
    DeleteObject(brush);
    DeleteObject(region);

    if (focused && !disabled) {
        RECT focus = rc;
        InflateRect(&focus, -D(3), -D(3));
        DrawFocusRect(dc, &focus);
    }

    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, ink);
    HFONT font = isPlay ? g.fontPlay : g.fontButton;
    HGDIOBJ oldFont = SelectObject(dc, font);
    DrawTextW(dc, text, -1, &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    SelectObject(dc, oldFont);
}

void Layout(HWND hwnd) {
    RECT client{};
    GetClientRect(hwnd, &client);
    const int w = client.right;
    const int margin = D(24);

    MoveWindow(g.romLabel, margin + D(16), D(154), D(80), D(18), TRUE);
    g.romPathRect = {margin + D(16), D(172), w - margin - D(134), D(196)};
    MoveWindow(g.browse, w - margin - D(122), D(170), D(106), D(28), TRUE);
    MoveWindow(g.romStatus, margin + D(16), D(200), w - margin * 2 - D(32), D(18), TRUE);

    MoveWindow(g.buildStatus, margin + D(16), D(262), w - margin * 2 - D(32), D(18), TRUE);
    MoveWindow(g.progress, margin + D(16), D(284), w - margin * 2 - D(32), D(14), TRUE);
    MoveWindow(g.log, margin + D(16), D(308), w - margin * 2 - D(32), D(154), TRUE);
    MoveWindow(g.build, margin + D(16), D(472), D(196), D(38), TRUE);
    MoveWindow(g.openFolder, margin + D(224), D(472), D(130), D(38), TRUE);

    MoveWindow(g.play, margin, D(548), D(232), D(56), TRUE);
    MoveWindow(g.settings, w - margin - D(196), D(558), D(92), D(36), TRUE);
    MoveWindow(g.exit, w - margin - D(92), D(558), D(92), D(36), TRUE);
    MoveWindow(g.madeWith, margin, D(614), w - margin * 2, D(16), TRUE);
}

void CreateFonts() {
    auto make = [](int points, int weight, const wchar_t* face) {
        return CreateFontW(-MulDiv(points, g.dpi, 72), 0, 0, 0, weight, FALSE, FALSE, FALSE,
                           DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                           CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, face);
    };
    g.fontTitle = make(38, FW_HEAVY, L"Bahnschrift");
    g.fontKicker = make(10, FW_SEMIBOLD, L"Segoe UI");
    g.fontSub = make(10, FW_NORMAL, L"Segoe UI");
    g.fontNormal = make(9, FW_NORMAL, L"Segoe UI");
    g.fontSmall = make(8, FW_NORMAL, L"Segoe UI");
    g.fontBold = make(9, FW_SEMIBOLD, L"Segoe UI");
    g.fontButton = make(10, FW_SEMIBOLD, L"Segoe UI");
    g.fontPlay = make(14, FW_BOLD, L"Segoe UI");
    g.fontMono = make(9, FW_NORMAL, L"Consolas");
}

void DestroyFonts() {
    HFONT fonts[] = {g.fontTitle, g.fontKicker, g.fontSub, g.fontNormal, g.fontSmall,
                     g.fontBold, g.fontButton, g.fontPlay, g.fontMono};
    for (HFONT f : fonts) {
        if (f) DeleteObject(f);
    }
}

HWND MakeStatic(HWND parent, int id, const wchar_t* text, HFONT font) {
    HWND h = CreateWindowExW(0, L"STATIC", text,
                             WS_CHILD | WS_VISIBLE | SS_LEFT | SS_NOPREFIX,
                             0, 0, 10, 10, parent, (HMENU)(INT_PTR)id,
                             GetModuleHandleW(nullptr), nullptr);
    SendMessageW(h, WM_SETFONT, (WPARAM)font, TRUE);
    return h;
}

HWND MakeButton(HWND parent, int id, const wchar_t* text, HFONT font) {
    HWND h = CreateWindowExW(0, L"BUTTON", text,
                             WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW,
                             0, 0, 10, 10, parent, (HMENU)(INT_PTR)id,
                             GetModuleHandleW(nullptr), nullptr);
    SendMessageW(h, WM_SETFONT, (WPARAM)font, TRUE);
    return h;
}

void CreateControls(HWND hwnd) {
    g.romLabel = MakeStatic(hwnd, IDC_ROM_LABEL, L"ROM file:", g.fontNormal);
    g.browse = MakeButton(hwnd, IDC_BROWSE, L"Select ROM...", g.fontButton);
    g.romStatus = MakeStatic(hwnd, IDC_ROM_STATUS, L"", g.fontNormal);

    g.buildStatus = MakeStatic(hwnd, IDC_BUILD_STATUS, L"", g.fontNormal);
    g.progress = CreateWindowExW(0, PROGRESS_CLASSW, L"",
                                 WS_CHILD | WS_VISIBLE | PBS_SMOOTH, 0, 0, 10, 10, hwnd,
                                 (HMENU)(INT_PTR)IDC_PROGRESS, GetModuleHandleW(nullptr), nullptr);
    SetWindowTheme(g.progress, L"", L"");
    SendMessageW(g.progress, PBM_SETRANGE32, 0, 100);
    SendMessageW(g.progress, PBM_SETPOS, 0, 0);
    SendMessageW(g.progress, PBM_SETBKCOLOR, 0, (LPARAM)RGB(18, 19, 27));
    SendMessageW(g.progress, PBM_SETBARCOLOR, 0, (LPARAM)kAccent);

    g.log = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
                            WS_CHILD | WS_VISIBLE | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL |
                                WS_VSCROLL,
                            0, 0, 10, 10, hwnd, (HMENU)(INT_PTR)IDC_LOG,
                            GetModuleHandleW(nullptr), nullptr);
    SendMessageW(g.log, WM_SETFONT, (WPARAM)g.fontMono, TRUE);
    SendMessageW(g.log, EM_SETLIMITTEXT, 0, 0);

    g.build = MakeButton(hwnd, IDC_BUILD, L"Build / Prepare Game", g.fontButton);
    g.openFolder = MakeButton(hwnd, IDC_OPEN_FOLDER, L"Open Folder", g.fontButton);
    g.play = MakeButton(hwnd, IDC_PLAY, L"PLAY RECCA", g.fontPlay);
    g.settings = MakeButton(hwnd, IDC_SETTINGS, L"Settings", g.fontButton);
    g.exit = MakeButton(hwnd, IDC_EXIT, L"Exit", g.fontButton);

    g.madeWith = MakeStatic(hwnd, IDC_MADE_WITH,
                            L"Powered by NESRecomp  -  the original ROM is required and never redistributed.",
                            g.fontSmall);
}

void StopBuild() {
    // The build thread owns the process handle and closes it after the wait.
    // Exchanging it here stops the child without introducing a close race.
    HANDLE process = (HANDLE)InterlockedExchangePointer((PVOID volatile*)&g.buildProcess, nullptr);
    if (process) TerminateProcess(process, 1);
}

void OnCommand(HWND hwnd, int id, int code) {
    if (code != BN_CLICKED && id != IDOK) return;
    switch (id) {
    case IDC_BROWSE: BrowseForRom(); break;
    case IDC_BUILD: StartBuild(); break;
    case IDC_OPEN_FOLDER: OpenGameFolder(); break;
    case IDC_PLAY: PlayGame(); break;
    case IDC_SETTINGS: ShowSettings(); break;
    case IDC_EXIT:
        if (g.building) {
            int answer = MessageBoxW(hwnd,
                                     L"A build is still running. Stop it and exit?",
                                     L"Build in progress", MB_YESNO | MB_ICONQUESTION);
            if (answer != IDYES) return;
            StopBuild();
        }
        DestroyWindow(hwnd);
        break;
    }
}

COLORREF StatusColor(HWND control) {
    if (control == g.romStatus) {
        if (g.romPath.empty()) return kMuted;
        return g.rom.verified ? kGreen : kRed;
    }
    if (control == g.buildStatus) {
        if (g.building) return kAmber;
        if (g.gameRunning) return kCyan;
        if (g.rom.verified && !g.gameExe.empty()) return kGreen;
        if (!g.rom.verified) return kMuted;
        return kAmber;
    }
    return kText;
}

LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_CREATE: {
        g.hwnd = hwnd;
        g.dpi = GetDpiForWindow(hwnd);
        if (g.dpi < 96) g.dpi = 96;
        g.bgBrush = CreateSolidBrush(kBg);
        g.panelBrush = CreateSolidBrush(kPanel);
        CreateFonts();
        CreateControls(hwnd);
        g.settingsPath = SettingsPath();
        LoadSettings();
        AutoDetectRom();
        RefreshRom();
        Layout(hwnd);
        UpdateUi();
        SetTimer(hwnd, 2, 500, nullptr);
        return 0;
    }

    case WM_SIZE:
        if (wParam != SIZE_MINIMIZED) Layout(hwnd);
        return 0;

    case WM_GETMINMAXINFO: {
        MINMAXINFO* mmi = (MINMAXINFO*)lParam;
        mmi->ptMinTrackSize.x = D(640);
        mmi->ptMinTrackSize.y = D(560);
        return 0;
    }

    case WM_ERASEBKGND: {
        HDC dc = (HDC)wParam;
        RECT rc;
        GetClientRect(hwnd, &rc);
        FillRect(dc, &rc, g.bgBrush);
        return 1;
    }

    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(hwnd, &ps);
        RECT client;
        GetClientRect(hwnd, &client);
        FillRect(dc, &client, g.bgBrush);

        // Header accent line and title text are painted here so the red wordmark
        // and orange kicker keep their exact colors.
        RECT line = {D(24), D(114), client.right - D(24), D(115)};
        HBRUSH accent = CreateSolidBrush(kAccent);
        FillRect(dc, &line, accent);
        DeleteObject(accent);

        auto drawPanel = [&](RECT panel, const wchar_t* title, COLORREF edge) {
            FillRect(dc, &panel, g.panelBrush);
            HBRUSH border = CreateSolidBrush(RGB(44, 48, 62));
            FrameRect(dc, &panel, border);
            DeleteObject(border);
            RECT bar = {panel.left, panel.top, panel.left + D(3), panel.bottom};
            HBRUSH barBrush = CreateSolidBrush(edge);
            FillRect(dc, &bar, barBrush);
            DeleteObject(barBrush);
            SetBkMode(dc, TRANSPARENT);
            SetTextColor(dc, kMuted);
            HGDIOBJ oldFont = SelectObject(dc, g.fontBold);
            RECT text = {panel.left + D(14), panel.top + D(8), panel.right - D(12),
                         panel.top + D(24)};
            DrawTextW(dc, title, -1, &text, DT_LEFT | DT_SINGLELINE | DT_NOPREFIX);
            SelectObject(dc, oldFont);
        };
        RECT romPanel = {D(24), D(124), client.right - D(24), D(220)};
        RECT buildPanel = {D(24), D(232), client.right - D(24), D(532)};
        drawPanel(romPanel, L"GAME ROM", kAccent);
        drawPanel(buildPanel, L"GAME BUILD", kCyan);

        // The selected path is painted directly so it can be ellipsized and
        // keep readable contrast on the dark panel.
        HBRUSH inputBrush = CreateSolidBrush(RGB(18, 19, 27));
        FillRect(dc, &g.romPathRect, inputBrush);
        HBRUSH inputBorder = CreateSolidBrush(RGB(56, 61, 76));
        FrameRect(dc, &g.romPathRect, inputBorder);
        DeleteObject(inputBrush);
        DeleteObject(inputBorder);
        RECT pathText = g.romPathRect;
        InflateRect(&pathText, -D(8), 0);
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, g.romPath.empty() ? kMuted : kText);
        HGDIOBJ pathFont = SelectObject(dc, g.fontNormal);
        DrawTextW(dc, g.romPath.empty() ? L"No ROM selected" : g.romPath.c_str(), -1,
                  &pathText, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS |
                                DT_NOPREFIX);
        SelectObject(dc, pathFont);

        SetBkMode(dc, TRANSPARENT);
        RECT kicker = {D(24), D(18), client.right - D(24), D(40)};
        SetTextColor(dc, RGB(238, 156, 74));
        HGDIOBJ old = SelectObject(dc, g.fontKicker);
        DrawTextW(dc, L"SUMMER CARNIVAL '92", -1, &kicker, DT_LEFT | DT_SINGLELINE | DT_NOPREFIX);
        SelectObject(dc, old);

        RECT title = {D(22), D(32), client.right - D(24), D(96)};
        SetTextColor(dc, kAccentLight);
        old = SelectObject(dc, g.fontTitle);
        DrawTextW(dc, L"RECCA", -1, &title, DT_LEFT | DT_SINGLELINE | DT_NOPREFIX);
        SelectObject(dc, old);

        RECT sub = {D(24), D(92), client.right - D(24), D(112)};
        SetTextColor(dc, kMuted);
        old = SelectObject(dc, g.fontSub);
        DrawTextW(dc, L"Windows recompilation launcher", -1, &sub,
                  DT_LEFT | DT_SINGLELINE | DT_NOPREFIX);
        SelectObject(dc, old);

        EndPaint(hwnd, &ps);
        return 0;
    }

    case WM_CTLCOLORSTATIC: {
        HDC dc = (HDC)wParam;
        HWND control = (HWND)lParam;
        static HBRUSH darkEditBrush = CreateSolidBrush(RGB(18, 19, 27));
        SetBkMode(dc, OPAQUE);
        SetTextColor(dc, StatusColor(control));

        if (control == g.log) {
            SetBkColor(dc, RGB(18, 19, 27));
            SetTextColor(dc, RGB(205, 210, 222));
            return (LRESULT)darkEditBrush;
        }
        if (control == g.romLabel || control == g.romStatus || control == g.buildStatus) {
            SetBkColor(dc, kPanel);
            return (LRESULT)g.panelBrush;
        }
        SetBkColor(dc, kBg);
        return (LRESULT)g.bgBrush;
    }

    case WM_CTLCOLORBTN: {
        // Group boxes (not the owner-drawn push buttons) get their face colour
        // here. Without this they paint the system light 3D face on our dark UI.
        HDC dc = (HDC)wParam;
        SetBkMode(dc, OPAQUE);
        SetBkColor(dc, kBg);
        SetTextColor(dc, kText);
        return (LRESULT)g.bgBrush;
    }

    case WM_CTLCOLOREDIT: {
        HDC dc = (HDC)wParam;
        SetBkColor(dc, RGB(18, 19, 27));
        SetTextColor(dc, kText);
        static HBRUSH editBrush = CreateSolidBrush(RGB(18, 19, 27));
        return (LRESULT)editBrush;
    }

    case WM_DRAWITEM:
        DrawButton((const DRAWITEMSTRUCT*)lParam);
        return TRUE;

    case WM_COMMAND:
        OnCommand(hwnd, LOWORD(wParam), HIWORD(wParam));
        return 0;

    case WM_TIMER:
        if (wParam == 1) PollBuildLog();
        return 0;

    case WM_APP_BUILD_DONE:
        FinishBuild((DWORD)wParam);
        return 0;

    case WM_APP_GAME_EXIT:
        g.gameRunning = false;
        SetControlText(g.buildStatus, L"Game exited.");
        UpdateUi();
        return 0;

    case WM_CLOSE:
        if (g.building) {
            int answer = MessageBoxW(hwnd,
                                     L"A build is still running. Stop it and exit?",
                                     L"Build in progress", MB_YESNO | MB_ICONQUESTION);
            if (answer != IDYES) return 0;
            StopBuild();
        }
        DestroyWindow(hwnd);
        return 0;

    case WM_DESTROY:
        KillTimer(hwnd, 1);
        KillTimer(hwnd, 2);
        if (g.buildLogPath.size()) DeleteFileW(g.buildLogPath.c_str());
        DestroyFonts();
        if (g.bgBrush) DeleteObject(g.bgBrush);
        if (g.panelBrush) DeleteObject(g.panelBrush);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

bool EnableDpiAwareness() {
    HMODULE user32 = GetModuleHandleW(L"user32.dll");
    if (user32) {
        typedef BOOL(WINAPI * SetCtxFn)(void*);
        auto setCtx = (SetCtxFn)GetProcAddress(user32, "SetProcessDpiAwarenessContext");
        if (setCtx && setCtx((void*)-4)) return true; // PER_MONITOR_AWARE_V2
    }
    typedef BOOL(WINAPI * SetAwareFn)(void);
    auto setAware = (SetAwareFn)GetProcAddress(GetModuleHandleW(L"user32.dll"), "SetProcessDPIAware");
    if (setAware) setAware();
    return true;
}

} // namespace

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int show) {
    EnableDpiAwareness();

    INITCOMMONCONTROLSEX controls{};
    controls.dwSize = sizeof(controls);
    controls.dwICC = ICC_STANDARD_CLASSES | ICC_PROGRESS_CLASS | ICC_WIN95_CLASSES;
    InitCommonControlsEx(&controls);

    HRESULT co = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    (void)co;

    g.baseDir = ExeDir();

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = instance;
    wc.hIcon = LoadIconW(instance, MAKEINTRESOURCEW(IDI_RECCA));
    wc.hIconSm = LoadIconW(instance, MAKEINTRESOURCEW(IDI_RECCA));
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = nullptr;
    wc.lpszClassName = kWindowClass;
    if (!RegisterClassExW(&wc)) return 1;

    const int dpi = GetDpiForSystem();
    RECT desired = {0, 0, MulDiv(760, dpi, 96), MulDiv(640, dpi, 96)};
    DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_CLIPCHILDREN;
    AdjustWindowRectEx(&desired, style, FALSE, 0);

    HWND hwnd = CreateWindowExW(0, kWindowClass, kWindowTitle, style,
                                CW_USEDEFAULT, CW_USEDEFAULT,
                                desired.right - desired.left, desired.bottom - desired.top,
                                nullptr, nullptr, instance, nullptr);
    if (!hwnd) return 1;

    ShowWindow(hwnd, show);
    UpdateWindow(hwnd);
    RefreshRom();

    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        if (!IsDialogMessageW(hwnd, &msg)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    CoUninitialize();
    return (int)msg.wParam;
}



