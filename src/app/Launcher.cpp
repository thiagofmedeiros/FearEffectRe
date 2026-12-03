#include "Launcher.h"

#include "CheatList.h"
#include "Controls.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <commdlg.h>
#include <commctrl.h>
#include <shellapi.h>

#include <algorithm>
#include <filesystem>

namespace app {

const Resolution kResolutions[5] = {
    {"original", L"Original (640 x 480)", 640, 480},
    {"720p", L"720p (1280 x 720)", 1280, 720},
    {"1080p", L"1080p (1920 x 1080)", 1920, 1080},
    {"1440p", L"1440p (2560 x 1440)", 2560, 1440},
    {"4k", L"4K (3840 x 2160)", 3840, 2160},
};

const Resolution* findResolution(const std::string& id) {
    for (const auto& r : kResolutions)
        if (id == r.id) return &r;
    return nullptr;
}

std::vector<Display> listDisplays() {
    std::vector<Display> out;
    EnumDisplayMonitors(
        nullptr, nullptr,
        [](HMONITOR mon, HDC, LPRECT, LPARAM param) -> BOOL {
            MONITORINFO info{};
            info.cbSize = sizeof info;
            if (GetMonitorInfoW(mon, &info)) {
                const RECT& r = info.rcMonitor;
                reinterpret_cast<std::vector<Display>*>(param)->push_back(
                    {r.left, r.top, r.right - r.left, r.bottom - r.top, (info.dwFlags & MONITORINFOF_PRIMARY) != 0});
            }
            return TRUE;
        },
        reinterpret_cast<LPARAM>(&out));
    std::sort(out.begin(), out.end(), [](const Display& a, const Display& b) {
        if (a.primary != b.primary) return a.primary;
        return a.x != b.x ? a.x < b.x : a.y < b.y;
    });
    if (out.empty()) out.push_back({0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN), true});
    return out;
}

namespace {

enum : int { kIdPath = 101, kIdBrowse, kIdResolution, kIdFullscreen, kIdPlay, kIdQuit, kIdDisplay, kIdVideo, kIdBuildCache, kIdModern, kIdWidescreen, kIdHealth, kIdAmmo, kIdControls, kIdCheats, kIdSmooth, kIdModels, kIdInstallPack, kIdDownload, kIdDownloadCache };

// where the Fear Effect Remaster project offers its asset pack (the remastered characters)
const wchar_t* const kRemasterDownloads = L"https://feremaster.us/downloads";

struct State {
    HWND path = nullptr, combo = nullptr, full = nullptr, display = nullptr;
    HWND video = nullptr, modern = nullptr, widescreen = nullptr, health = nullptr, ammo = nullptr;
    HWND moreCheats = nullptr, smooth = nullptr, models = nullptr;
    bool play = false, done = false;
};

// ---- the look: a dark title band, a white body with titled sections, a grey footer ----
constexpr int kIdSection = 900;  // section titles (drawn in the accent colour)
constexpr int kIdHint = 950;     // small grey notes
constexpr int kHeaderH = 72, kFooterH = 60, kClientW = 620;
constexpr COLORREF kHeaderBg = RGB(24, 26, 32), kHeaderText = RGB(240, 240, 240), kHeaderSub = RGB(150, 156, 168);
constexpr COLORREF kAccent = RGB(176, 30, 40), kHint = RGB(110, 110, 110), kBody = RGB(255, 255, 255), kFooterBg = RGB(243, 243, 243);

struct Theme {
    int dpi = 96;
    HFONT body = nullptr, section = nullptr, title = nullptr, sub = nullptr, hint = nullptr;
    HBRUSH bodyBrush = nullptr, footerBrush = nullptr, headerBrush = nullptr;
    int clientH = 0;
    int px(int v) const { return MulDiv(v, dpi, 96); }
};
Theme theme;

HFONT makeFont(int pt, int weight, const wchar_t* face = L"Segoe UI") {
    LOGFONTW lf{};
    lf.lfHeight = -MulDiv(pt, theme.dpi, 72);
    lf.lfWeight = weight;
    lf.lfQuality = CLEARTYPE_QUALITY;
    wcscpy_s(lf.lfFaceName, face);
    return CreateFontIndirectW(&lf);
}

void paintLauncher(HWND hwnd) {
    PAINTSTRUCT ps;
    HDC dc = BeginPaint(hwnd, &ps);
    RECT rc;
    GetClientRect(hwnd, &rc);
    RECT head{0, 0, rc.right, theme.px(kHeaderH)};
    FillRect(dc, &head, theme.headerBrush);
    RECT body{0, head.bottom, rc.right, rc.bottom - theme.px(kFooterH)};
    FillRect(dc, &body, theme.bodyBrush);
    RECT foot{0, body.bottom, rc.right, rc.bottom};
    FillRect(dc, &foot, theme.footerBrush);
    // a thin line above the footer
    RECT line{0, body.bottom, rc.right, body.bottom + 1};
    HBRUSH lineBrush = CreateSolidBrush(RGB(222, 222, 222));
    FillRect(dc, &line, lineBrush);
    DeleteObject(lineBrush);
    // the title band: the game's name, and what this is
    SetBkMode(dc, TRANSPARENT);
    RECT accent{0, head.bottom - theme.px(3), rc.right, head.bottom};
    HBRUSH accentBrush = CreateSolidBrush(kAccent);
    FillRect(dc, &accent, accentBrush);
    DeleteObject(accentBrush);
    SelectObject(dc, theme.title);
    SetTextColor(dc, kHeaderText);
    RECT t{theme.px(24), theme.px(12), rc.right, theme.px(44)};
    DrawTextW(dc, L"FEAR EFFECT", -1, &t, DT_LEFT | DT_SINGLELINE | DT_VCENTER);
    SelectObject(dc, theme.sub);
    SetTextColor(dc, kHeaderSub);
    RECT s{theme.px(24), theme.px(42), rc.right, theme.px(64)};
    DrawTextW(dc, L"Native PC version  \x2022  plays from your own discs", -1, &s, DT_LEFT | DT_SINGLELINE | DT_VCENTER);
    EndPaint(hwnd, &ps);
}

// controls on the white body take its colour; on the footer, the footer's
LRESULT controlColour(HWND hwnd, HDC dc, HWND control) {
    RECT r;
    GetWindowRect(control, &r);
    POINT p{r.left, r.top};
    ScreenToClient(hwnd, &p);
    const bool footer = p.y >= theme.clientH - theme.px(kFooterH);
    const int id = GetDlgCtrlID(control);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, id == kIdSection ? kAccent : id == kIdHint ? kHint : GetSysColor(COLOR_WINDOWTEXT));
    SetBkColor(dc, footer ? kFooterBg : kBody);
    return reinterpret_cast<LRESULT>(footer ? theme.footerBrush : theme.bodyBrush);
}

// "More cheats..." shows how many of the cheat list are on.
void showCheatCount(HWND button) {
    const size_t n = enabledCheats().size();
    std::wstring text = n ? L"More cheats (" + std::to_wstring(n) + L")..." : L"More cheats...";
    SetWindowTextW(button, text.c_str());
}

std::filesystem::path exeDir() {
    wchar_t exe[MAX_PATH];
    GetModuleFileNameW(nullptr, exe, MAX_PATH);
    return std::filesystem::path(exe).parent_path();
}

// SeedVR2 is installed in ai/seedvr2 by ai/setup_seedvr2.ps1 (portable
// Python, PyTorch, the SeedVR2 code and model), or by hand with a venv.
bool seedvr2Installed() {
    const std::filesystem::path dir = exeDir() / L"ai" / L"seedvr2";
    std::error_code ec;
    const bool python = std::filesystem::exists(dir / L"python" / L"python.exe", ec) ||
                        std::filesystem::exists(dir / L"venv" / L"Scripts" / L"python.exe", ec);
    return python && std::filesystem::exists(dir / L"repo" / L"inference_cli.py", ec) &&
           std::filesystem::exists(dir / L"models" / L"SEEDVR2" / L"seedvr2_ema_3b_fp16.safetensors", ec);
}

// Asks, then runs the installer in its own window. True when it was started.
bool offerSeedvr2Install(HWND hwnd) {
    const std::filesystem::path script = exeDir() / L"ai" / L"setup_seedvr2.ps1";
    std::error_code ec;
    if (!std::filesystem::exists(script, ec)) {
        MessageBoxW(hwnd, L"SeedVR2 is not installed, and its installer (ai\\setup_seedvr2.ps1) is missing.",
                    L"SeedVR2", MB_OK | MB_ICONWARNING);
        return false;
    }
    if (MessageBoxW(hwnd,
                    L"SeedVR2 gives the best-quality movies. To play them, you don't need to install it: "
                    L"press Cancel, then Download HD movies, which gets them ready-made (4.1 GB, any graphics card).\n\n"
                    L"Installing SeedVR2 is only needed to build the movies yourself. It will:\n\n"
                    L"- download about 12 GB: a portable Python 3.12, PyTorch for NVIDIA graphics cards (CUDA), "
                    L"the SeedVR2 code from GitHub and the SeedVR2 3B model from Hugging Face;\n"
                    L"- put everything in the ai\\seedvr2 folder next to the game (about 16 GB on disk). "
                    L"Nothing is installed on the system; deleting that folder removes it.\n\n"
                    L"SeedVR2 needs an NVIDIA graphics card, ideally with 24 GB of video memory. "
                    L"The installation runs in a separate window and can take a while.\n\n"
                    L"Install SeedVR2 now?",
                    L"Install SeedVR2", MB_OKCANCEL | MB_ICONWARNING) != IDOK)
        return false;
    std::wstring cmd = L"powershell.exe -NoProfile -ExecutionPolicy Bypass -File \"" + script.wstring() + L"\" -Dir \"" +
                       (exeDir() / L"ai" / L"seedvr2").wstring() + L"\"";
    STARTUPINFOW si{};
    si.cb = sizeof si;
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE, CREATE_NEW_CONSOLE, nullptr, nullptr, &si, &pi)) {
        MessageBoxW(hwnd, L"The SeedVR2 installer could not be started.", L"SeedVR2", MB_OK | MB_ICONWARNING);
        return false;
    }
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return true;
}

std::wstring iniPath() {
    wchar_t exe[MAX_PATH];
    GetModuleFileNameW(nullptr, exe, MAX_PATH);
    return (std::filesystem::path(exe).parent_path() / L"FearEffectRe.ini").wstring();
}

std::wstring widen(const std::string& s) {
    if (s.empty()) return {};
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    std::wstring w(static_cast<size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), w.data(), n);
    return w;
}

std::string narrow(const std::wstring& w) {
    if (w.empty()) return {};
    int n = WideCharToMultiByte(CP_ACP, 0, w.data(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
    std::string s(static_cast<size_t>(n), '\0');
    WideCharToMultiByte(CP_ACP, 0, w.data(), static_cast<int>(w.size()), s.data(), n, nullptr, nullptr);
    return s;
}

std::wstring windowText(HWND h) {
    int n = GetWindowTextLengthW(h);
    std::wstring s(static_cast<size_t>(n) + 1, L'\0');
    GetWindowTextW(h, s.data(), n + 1);
    s.resize(static_cast<size_t>(n));
    return s;
}

LRESULT CALLBACK proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    auto* st = reinterpret_cast<State*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    switch (msg) {
        case WM_PAINT:
            paintLauncher(hwnd);
            return 0;
        case WM_ERASEBKGND:
            return 1;  // painted whole in WM_PAINT
        case WM_CTLCOLORSTATIC:
        case WM_CTLCOLORBTN:
            return controlColour(hwnd, reinterpret_cast<HDC>(wp), reinterpret_cast<HWND>(lp));
        case WM_NOTIFY: {
            // the download link: the Remaster project's page, in the browser
            const auto* n = reinterpret_cast<const NMHDR*>(lp);
            if (n->idFrom == kIdDownload && (n->code == NM_CLICK || n->code == NM_RETURN))
                ShellExecuteW(hwnd, L"open", kRemasterDownloads, nullptr, nullptr, SW_SHOWNORMAL);
            break;
        }
        case WM_COMMAND:
            if (!st) break;
            switch (LOWORD(wp)) {
                case kIdVideo:
                    // choosing SeedVR2 the first time: offer to install it (playing works without it,
                    // from the x4plus pictures, but its cache can only be built once it is installed)
                    if (HIWORD(wp) == CBN_SELCHANGE && SendMessageW(st->video, CB_GETCURSEL, 0, 0) == 3 &&
                        !seedvr2Installed() &&
                        !std::filesystem::exists(exeDir() / L"hdcache" / L"seedvr2.vpack"))
                        offerSeedvr2Install(hwnd);
                    return 0;
                case kIdBrowse: {
                    wchar_t file[MAX_PATH] = L"";
                    OPENFILENAMEW ofn{};
                    ofn.lStructSize = sizeof ofn;
                    ofn.hwndOwner = hwnd;
                    ofn.lpstrFilter = L"Disc images (*.cue;*.bin;*.iso;*.img)\0*.cue;*.bin;*.iso;*.img\0All files\0*.*\0";
                    ofn.lpstrFile = file;
                    ofn.nMaxFile = MAX_PATH;
                    ofn.lpstrTitle = L"Select Fear Effect (USA) disc 1";
                    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
                    if (GetOpenFileNameW(&ofn)) SetWindowTextW(st->path, file);
                    return 0;
                }
                case kIdPlay: {
                    std::error_code ec;
                    if (!std::filesystem::is_regular_file(windowText(st->path), ec)) {
                        MessageBoxW(hwnd, L"Choose the disc 1 image of Fear Effect (USA) first.", L"FearEffectRe",
                                    MB_OK | MB_ICONINFORMATION);
                        return 0;
                    }
                    st->play = true;
                    st->done = true;
                    return 0;
                }
                case kIdBuildCache: {
                    std::wstring disc = windowText(st->path);
                    std::error_code ec;
                    if (!std::filesystem::is_regular_file(disc, ec)) {
                        MessageBoxW(hwnd, L"Choose the disc 1 image of Fear Effect (USA) first.", L"FearEffectRe",
                                    MB_OK | MB_ICONINFORMATION);
                        return 0;
                    }
                    // the cache for the Video choice: SeedVR2 has its own
                    const bool seedvr = SendMessageW(st->video, CB_GETCURSEL, 0, 0) == 3;
                    if (seedvr && !seedvr2Installed()) {
                        offerSeedvr2Install(hwnd);
                        return 0;
                    }
                    const wchar_t* text =
                        seedvr ? L"This decodes every movie and background frame on all four discs found next to "
                                 L"disc 1 and enlarges them with SeedVR2, as video, into the file hdcache/seedvr2.vpack.\n\n"
                                 L"It takes about two days on an RTX 3090 class graphics card and about 4 GB of disk "
                                 L"space. It can be stopped by closing its window and resumed later.\n\nStart now?"
                               : L"This decodes every movie and background frame on all four discs found next to "
                                 L"disc 1 and enlarges each with the best AI model into the file hdcache/hdcache.vpack.\n\n"
                                 L"It takes several hours on a fast graphics card and needs a few GB of disk "
                                 L"space. It can be stopped by closing its window and resumed later.\n\nStart now?";
                    if (MessageBoxW(hwnd, text, seedvr ? L"Build SeedVR2 HD cache" : L"Build HD cache",
                                    MB_OKCANCEL | MB_ICONINFORMATION) != IDOK)
                        return 0;
                    wchar_t exe[MAX_PATH];
                    GetModuleFileNameW(nullptr, exe, MAX_PATH);
                    std::wstring cmd = L"\"" + std::wstring(exe) + L"\" \"" + disc + L"\" " +
                                       (seedvr ? L"--build-seedvr2-cache --pause" : L"--build-hd-cache --pause");
                    STARTUPINFOW si{};
                    si.cb = sizeof si;
                    PROCESS_INFORMATION pi{};
                    if (CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE, CREATE_NEW_CONSOLE, nullptr,
                                       nullptr, &si, &pi)) {
                        CloseHandle(pi.hThread);
                        CloseHandle(pi.hProcess);
                    }
                    return 0;
                }
                case kIdDownloadCache: {
                    // the prepared movies for the Video choice, ready-made (high or SeedVR2)
                    const bool seedvr = SendMessageW(st->video, CB_GETCURSEL, 0, 0) == 3;
                    wchar_t exe[MAX_PATH];
                    GetModuleFileNameW(nullptr, exe, MAX_PATH);
                    const auto target = std::filesystem::path(exe).parent_path() / L"hdcache" /
                                        (seedvr ? L"seedvr2.vpack" : L"hdcache.vpack");
                    std::error_code ec;
                    const bool have = std::filesystem::exists(target, ec);
                    std::wstring text =
                        seedvr ? L"This downloads the movies already enlarged with SeedVR2, the best quality (hdcache/seedvr2.vpack, "
                                 L"about 4 GB), instead of building them, which takes days. They play on any graphics card."
                               : L"This downloads the movies already enlarged with the high AI model (hdcache/hdcache.vpack, "
                                 L"about 1.2 GB), instead of building them, which takes hours.\n\nFor the SeedVR2 movies, "
                                 L"choose \"SeedVR2 - best quality\" for Video first.";
                    if (have) text += L"\n\nThe file is already there and will be replaced.";
                    text += L"\n\nDownload now?";
                    if (MessageBoxW(hwnd, text.c_str(), seedvr ? L"Download SeedVR2 movies" : L"Download HD movies",
                                    MB_OKCANCEL | MB_ICONINFORMATION) != IDOK)
                        return 0;
                    std::wstring cmd = L"\"" + std::wstring(exe) + L"\" - --download-hd-cache " +
                                       (seedvr ? L"seedvr2" : L"best") + L" --pause";
                    STARTUPINFOW si{};
                    si.cb = sizeof si;
                    PROCESS_INFORMATION pi{};
                    if (CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE, CREATE_NEW_CONSOLE, nullptr,
                                       nullptr, &si, &pi)) {
                        CloseHandle(pi.hThread);
                        CloseHandle(pi.hProcess);
                    }
                    return 0;
                }
                case kIdInstallPack: {
                    // the Fear Effect Remaster's asset pack, downloaded by the player from the Remaster project
                    if (MessageBoxW(hwnd,
                                    L"The remastered characters come from the Fear Effect Remaster project's asset pack "
                                    L"(fe1-assets-*.7z, about 15 GB), downloaded from feremaster.us/downloads.\n\n"
                                    L"Installing takes the models out of it (about 1 GB) and "
                                    L"compresses them into the remaster folder next to the program. The .7z is deleted "
                                    L"once it has been installed (it is kept if anything fails).\n\nChoose the pack now?",
                                    L"Install asset pack", MB_OKCANCEL | MB_ICONINFORMATION) != IDOK)
                        return 0;
                    wchar_t file[MAX_PATH] = L"";
                    OPENFILENAMEW ofn{};
                    ofn.lStructSize = sizeof ofn;
                    ofn.hwndOwner = hwnd;
                    ofn.lpstrFilter = L"Fear Effect Remaster asset pack (fe1-assets-*.7z)\0fe1-assets*.7z\0All files\0*.*\0";
                    ofn.lpstrFile = file;
                    ofn.nMaxFile = MAX_PATH;
                    ofn.lpstrTitle = L"Select the Fear Effect Remaster asset pack";
                    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
                    if (!GetOpenFileNameW(&ofn)) return 0;
                    wchar_t exe[MAX_PATH];
                    GetModuleFileNameW(nullptr, exe, MAX_PATH);
                    std::wstring cmd = L"\"" + std::wstring(exe) + L"\" - --install-remaster \"" + file + L"\" --pause";
                    STARTUPINFOW si{};
                    si.cb = sizeof si;
                    PROCESS_INFORMATION pi{};
                    if (CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE, CREATE_NEW_CONSOLE, nullptr, nullptr, &si, &pi)) {
                        CloseHandle(pi.hThread);
                        CloseHandle(pi.hProcess);
                        SendMessageW(st->models, BM_SETCHECK, BST_CHECKED, 0);
                    }
                    return 0;
                }
                case kIdQuit: st->done = true; return 0;
                case kIdCheats:
                    runCheatDialog(hwnd);
                    showCheatCount(st->moreCheats);
                    return 0;
                case kIdControls: {
                    Controls controls = Controls::load(iniPath());
                    runControlsDialog(hwnd, controls, iniPath());
                    return 0;
                }
                default: break;
            }
            break;
        case WM_CLOSE:
            if (st) st->done = true;
            return 0;
        default: break;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

}  // namespace

std::wstring settingsPath() { return iniPath(); }

bool runLauncher(LaunchSettings& settings) {
    std::wstring ini = iniPath();
    wchar_t buf[MAX_PATH];
    GetPrivateProfileStringW(L"launcher", L"disc", widen(settings.discPath).c_str(), buf, MAX_PATH, ini.c_str());
    std::wstring disc = buf;
    int res = static_cast<int>(GetPrivateProfileIntW(L"launcher", L"resolution", settings.resolution, ini.c_str()));
    if (res < 0 || res > 4) res = 1;
    bool full = GetPrivateProfileIntW(L"launcher", L"fullscreen", settings.fullscreen ? 1 : 0, ini.c_str()) != 0;
    std::vector<Display> displays = listDisplays();
    int disp = static_cast<int>(GetPrivateProfileIntW(L"launcher", L"display", settings.display, ini.c_str()));
    if (disp < 0 || disp >= static_cast<int>(displays.size())) disp = 0;
    int vid = static_cast<int>(GetPrivateProfileIntW(L"launcher", L"video", settings.video, ini.c_str()));
    if (vid < 0 || vid > 3) vid = 1;
    bool modern = GetPrivateProfileIntW(L"launcher", L"modern", settings.modern ? 1 : 0, ini.c_str()) != 0;
    bool wide = GetPrivateProfileIntW(L"launcher", L"widescreen", settings.widescreen ? 1 : 0, ini.c_str()) != 0;
    bool smooth = GetPrivateProfileIntW(L"launcher", L"smooth", settings.smooth ? 1 : 0, ini.c_str()) != 0;
    bool models = GetPrivateProfileIntW(L"launcher", L"models", settings.models ? 1 : 0, ini.c_str()) != 0;
    bool health = GetPrivateProfileIntW(L"cheats", L"health", settings.infiniteHealth ? 1 : 0, ini.c_str()) != 0;
    bool ammo = GetPrivateProfileIntW(L"cheats", L"ammo", settings.infiniteAmmo ? 1 : 0, ini.c_str()) != 0;
    const bool multiDisplay = displays.size() > 1;  // the display row is only there when there is a choice

    HINSTANCE inst = GetModuleHandleW(nullptr);
    {
        HDC screen = GetDC(nullptr);
        theme.dpi = GetDeviceCaps(screen, LOGPIXELSY);
        ReleaseDC(nullptr, screen);
    }
    theme.body = makeFont(9, FW_NORMAL);
    theme.section = makeFont(9, FW_SEMIBOLD);
    theme.title = makeFont(17, FW_BOLD);
    theme.sub = makeFont(9, FW_NORMAL);
    theme.hint = makeFont(8, FW_NORMAL);
    theme.bodyBrush = CreateSolidBrush(kBody);
    theme.footerBrush = CreateSolidBrush(kFooterBg);
    theme.headerBrush = CreateSolidBrush(kHeaderBg);

    WNDCLASSW wc{};
    wc.lpfnWndProc = proc;
    wc.hInstance = inst;
    wc.lpszClassName = L"FearEffectReLauncher";
    wc.hCursor = LoadCursorW(nullptr, reinterpret_cast<LPCWSTR>(IDC_ARROW));
    wc.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(1));
    wc.hbrBackground = nullptr;  // painted in WM_PAINT
    RegisterClassW(&wc);

    // layout, in 96-dpi units: two columns under the disc row
    const int L = 24, colW = 272, R = L + colW + 28, top = kHeaderH + 16;
    const int leftBottom = top + 56 + 34 + (multiDisplay ? 32 : 0) + 26 + 34 + 32 + 26 + 26 + 28;
    const int rightBottom = top + 56 + 8 + 26 + 30 + 40 + 26 + 30 + 40 + 26 + 30 + 28 + 24;
    const int bodyBottom = std::max(leftBottom, rightBottom);
    const int clientH = bodyBottom + kFooterH;

    const DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    RECT r{0, 0, theme.px(kClientW), theme.px(clientH)};
    AdjustWindowRect(&r, style, FALSE);
    int w = r.right - r.left, h = r.bottom - r.top;
    HWND hwnd = CreateWindowW(wc.lpszClassName, L"FearEffectRe", style, (GetSystemMetrics(SM_CXSCREEN) - w) / 2,
                              (GetSystemMetrics(SM_CYSCREEN) - h) / 2, w, h, nullptr, nullptr, inst, nullptr);
    if (!hwnd) return false;
    {
        RECT cr;
        GetClientRect(hwnd, &cr);
        theme.clientH = cr.bottom;
    }

    State st;
    INITCOMMONCONTROLSEX icc{sizeof icc, ICC_LINK_CLASS | ICC_TAB_CLASSES};
    InitCommonControlsEx(&icc);
    HWND tips = CreateWindowExW(WS_EX_TOPMOST, TOOLTIPS_CLASSW, nullptr, WS_POPUP | TTS_ALWAYSTIP | TTS_NOPREFIX, CW_USEDEFAULT,
                                CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, hwnd, nullptr, inst, nullptr);
    SendMessageW(tips, TTM_SETMAXTIPWIDTH, 0, theme.px(360));
    auto tip = [&](HWND c, const wchar_t* text) {
        TOOLINFOW ti{};
        ti.cbSize = sizeof ti;
        ti.uFlags = TTF_IDISHWND | TTF_SUBCLASS;
        ti.hwnd = hwnd;
        ti.uId = reinterpret_cast<UINT_PTR>(c);
        ti.lpszText = const_cast<wchar_t*>(text);
        SendMessageW(tips, TTM_ADDTOOLW, 0, reinterpret_cast<LPARAM>(&ti));
    };
    auto make = [&](const wchar_t* cls, const wchar_t* text, DWORD extraStyle, int x, int y, int cw, int ch, int id,
                    HFONT font = nullptr) {
        HWND c = CreateWindowW(cls, text, WS_CHILD | WS_VISIBLE | extraStyle, theme.px(x), theme.px(y), theme.px(cw), theme.px(ch),
                               hwnd, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), inst, nullptr);
        SendMessageW(c, WM_SETFONT, reinterpret_cast<WPARAM>(font ? font : theme.body), TRUE);
        return c;
    };
    auto section = [&](const wchar_t* text, int x, int y) { make(L"STATIC", text, 0, x, y, colW, 18, kIdSection, theme.section); };
    auto check = [&](HWND c, bool on) { SendMessageW(c, BM_SETCHECK, on ? BST_CHECKED : BST_UNCHECKED, 0); };

    // the game disc
    section(L"GAME DISC", L, top);
    st.path = make(L"EDIT", disc.c_str(), WS_TABSTOP | ES_AUTOHSCROLL, L, top + 22, kClientW - 2 * L - 104, 26, kIdPath);
    SetWindowLongPtrW(st.path, GWL_EXSTYLE, GetWindowLongPtrW(st.path, GWL_EXSTYLE) | WS_EX_CLIENTEDGE);
    SetWindowPos(st.path, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
    SendMessageW(st.path, EM_SETCUEBANNER, TRUE, reinterpret_cast<LPARAM>(L"Fear Effect (USA) disc 1: .cue, .bin or .iso"));
    make(L"BUTTON", L"Browse\x2026", WS_TABSTOP, kClientW - L - 96, top + 21, 96, 28, kIdBrowse);

    // left column: display and picture
    int y = top + 56 + 8;
    section(L"DISPLAY", L, y);
    y += 26;
    make(L"STATIC", L"Resolution", SS_CENTERIMAGE, L, y, 76, 26, 0);
    st.combo = make(L"COMBOBOX", L"", WS_TABSTOP | CBS_DROPDOWNLIST | WS_VSCROLL, L + 80, y, colW - 80, 200, kIdResolution);
    for (const auto& item : kResolutions) SendMessageW(st.combo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(item.label));
    SendMessageW(st.combo, CB_SETCURSEL, static_cast<WPARAM>(res), 0);
    if (multiDisplay) {
        y += 32;
        make(L"STATIC", L"Monitor", SS_CENTERIMAGE, L, y, 76, 26, 0);
        st.display = make(L"COMBOBOX", L"", WS_TABSTOP | CBS_DROPDOWNLIST | WS_VSCROLL, L + 80, y, colW - 80, 200, kIdDisplay);
        for (size_t i = 0; i < displays.size(); ++i) {
            std::wstring label = L"Display " + std::to_wstring(i + 1) + L"  (" + std::to_wstring(displays[i].width) + L" \x00D7 " +
                                 std::to_wstring(displays[i].height) + (displays[i].primary ? L", main)" : L")");
            SendMessageW(st.display, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(label.c_str()));
        }
        SendMessageW(st.display, CB_SETCURSEL, static_cast<WPARAM>(disp), 0);
    }
    y += 34;
    st.full = make(L"BUTTON", L"Fullscreen", WS_TABSTOP | BS_AUTOCHECKBOX, L, y, colW, 22, kIdFullscreen);
    check(st.full, full);
    y += 34;
    section(L"PICTURE", L, y);
    y += 26;
    make(L"STATIC", L"Movies", SS_CENTERIMAGE, L, y, 76, 26, 0);
    st.video = make(L"COMBOBOX", L"", WS_TABSTOP | CBS_DROPDOWNLIST | WS_VSCROLL, L + 80, y, colW - 80, 200, kIdVideo);
    for (const wchar_t* label : {L"Original", L"AI upscale \x2013 fast", L"AI upscale \x2013 high", L"SeedVR2 \x2013 best quality"})
        SendMessageW(st.video, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(label));
    SendMessageW(st.video, CB_SETCURSEL, static_cast<WPARAM>(vid), 0);
    tip(st.video, L"How movies and backgrounds are enlarged.\n\nOriginal: as they are.\nFast: live on the graphics card.\n"
                  L"High: a large AI model, cached (slow the first time; Build HD cache does it ahead).\n"
                  L"SeedVR2: the best quality, the steadiest and cleanest movies. From its own cache only: download it "
                  L"(Download HD movies) or build it first.");
    y += 34;
    st.widescreen = make(L"BUTTON", L"Widescreen", WS_TABSTOP | BS_AUTOCHECKBOX, L, y, colW, 22, kIdWidescreen);
    check(st.widescreen, wide);
    tip(st.widescreen, L"Gameplay and movies fill the width, without the black bands. Menus stay 4:3.");
    y += 26;
    st.smooth = make(L"BUTTON", L"Smooth 60 fps", WS_TABSTOP | BS_AUTOCHECKBOX, L, y, colW, 22, kIdSmooth);
    check(st.smooth, smooth);
    tip(st.smooth, L"A frame drawn in between each two of the game's (the picture is shown 1/60 s later).");

    // right column: characters, controls, cheats
    y = top + 56 + 8;
    section(L"CHARACTERS", R, y);
    y += 26;
    st.models = make(L"BUTTON", L"Remastered characters", WS_TABSTOP | BS_AUTOCHECKBOX, R, y, colW, 22, kIdModels);
    check(st.models, models);
    tip(st.models, L"The Fear Effect Remaster project's remodelled characters, weapons and props, with soft shadows. "
                   L"Needs their asset pack: download it, then Install asset pack.");
    y += 30;
    make(L"BUTTON", L"Install asset pack\x2026", WS_TABSTOP, R, y, 150, 28, kIdInstallPack);
    make(WC_LINK, L"<a>Get the models</a>", WS_TABSTOP, R + 162, y + 5, colW - 162, 20, kIdDownload);
    y += 40;
    section(L"CONTROLS", R, y);
    y += 26;
    st.modern = make(L"BUTTON", L"Modern movement", WS_TABSTOP | BS_AUTOCHECKBOX, R, y, colW, 22, kIdModern);
    check(st.modern, modern);
    tip(st.modern, L"Walk where the stick points on the screen, instead of the original tank controls.");
    y += 30;
    make(L"BUTTON", L"Buttons and keys\x2026", WS_TABSTOP, R, y, 150, 28, kIdControls);
    y += 40;
    section(L"CHEATS", R, y);
    y += 26;
    st.health = make(L"BUTTON", L"Infinite health", WS_TABSTOP | BS_AUTOCHECKBOX, R, y, 130, 22, kIdHealth);
    check(st.health, health);
    st.ammo = make(L"BUTTON", L"Infinite ammo", WS_TABSTOP | BS_AUTOCHECKBOX, R + 136, y, colW - 136, 22, kIdAmmo);
    check(st.ammo, ammo);
    y += 30;
    st.moreCheats = make(L"BUTTON", L"More cheats\x2026", WS_TABSTOP, R, y, 150, 28, kIdCheats);
    showCheatCount(st.moreCheats);

    // footer: the HD cache on the left, Quit and Play on the right
    const int fy = bodyBottom + (kFooterH - 32) / 2;
    HWND cacheButton = make(L"BUTTON", L"Build HD cache\x2026", WS_TABSTOP, L, fy, 140, 32, kIdBuildCache);
    tip(cacheButton, L"Enlarges every movie and background of all four discs ahead of time, for the High or SeedVR2 "
                     L"setting (hours to days; it can be stopped and resumed).");
    HWND downloadButton = make(L"BUTTON", L"Download HD movies\x2026", WS_TABSTOP, L + 148, fy, 170, 32, kIdDownloadCache);
    tip(downloadButton, L"Downloads the movies already enlarged for the High setting, or for SeedVR2 when it is chosen, "
                        L"instead of building them.");
    make(L"BUTTON", L"Quit", WS_TABSTOP, kClientW - L - 100 - 8 - 120, fy, 100, 32, kIdQuit);
    HWND play = make(L"BUTTON", L"Play", WS_TABSTOP | BS_DEFPUSHBUTTON, kClientW - L - 120, fy, 120, 32, kIdPlay, theme.section);
    SetFocus(play);

    SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(&st));
    ShowWindow(hwnd, SW_SHOW);
    SetForegroundWindow(hwnd);

    MSG msg;
    while (!st.done && GetMessageW(&msg, nullptr, 0, 0) > 0) {
        if (msg.message == WM_KEYDOWN && msg.wParam == VK_RETURN) {
            SendMessageW(hwnd, WM_COMMAND, kIdPlay, 0);
            continue;
        }
        if (msg.message == WM_KEYDOWN && msg.wParam == VK_ESCAPE) {
            st.done = true;
            continue;
        }
        if (IsDialogMessageW(hwnd, &msg)) continue;
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    if (st.play) {
        std::wstring chosen = windowText(st.path);
        settings.discPath = narrow(chosen);
        settings.resolution = static_cast<int>(SendMessageW(st.combo, CB_GETCURSEL, 0, 0));
        if (settings.resolution < 0 || settings.resolution > 4) settings.resolution = 1;
        settings.fullscreen = SendMessageW(st.full, BM_GETCHECK, 0, 0) == BST_CHECKED;
        WritePrivateProfileStringW(L"launcher", L"disc", chosen.c_str(), ini.c_str());
        WritePrivateProfileStringW(L"launcher", L"resolution", std::to_wstring(settings.resolution).c_str(), ini.c_str());
        settings.display = st.display ? static_cast<int>(SendMessageW(st.display, CB_GETCURSEL, 0, 0)) : 0;
        if (settings.display < 0) settings.display = 0;
        WritePrivateProfileStringW(L"launcher", L"fullscreen", settings.fullscreen ? L"1" : L"0", ini.c_str());
        WritePrivateProfileStringW(L"launcher", L"display", std::to_wstring(settings.display).c_str(), ini.c_str());
        settings.video = static_cast<int>(SendMessageW(st.video, CB_GETCURSEL, 0, 0));
        if (settings.video < 0 || settings.video > 3) settings.video = 1;
        WritePrivateProfileStringW(L"launcher", L"video", std::to_wstring(settings.video).c_str(), ini.c_str());
        settings.modern = SendMessageW(st.modern, BM_GETCHECK, 0, 0) == BST_CHECKED;
        WritePrivateProfileStringW(L"launcher", L"modern", settings.modern ? L"1" : L"0", ini.c_str());
        settings.widescreen = SendMessageW(st.widescreen, BM_GETCHECK, 0, 0) == BST_CHECKED;
        settings.smooth = SendMessageW(st.smooth, BM_GETCHECK, 0, 0) == BST_CHECKED;
        WritePrivateProfileStringW(L"launcher", L"smooth", settings.smooth ? L"1" : L"0", ini.c_str());
        settings.models = SendMessageW(st.models, BM_GETCHECK, 0, 0) == BST_CHECKED;
        WritePrivateProfileStringW(L"launcher", L"models", settings.models ? L"1" : L"0", ini.c_str());
        WritePrivateProfileStringW(L"launcher", L"widescreen", settings.widescreen ? L"1" : L"0", ini.c_str());
        settings.infiniteHealth = SendMessageW(st.health, BM_GETCHECK, 0, 0) == BST_CHECKED;
        settings.infiniteAmmo = SendMessageW(st.ammo, BM_GETCHECK, 0, 0) == BST_CHECKED;
        WritePrivateProfileStringW(L"cheats", L"health", settings.infiniteHealth ? L"1" : L"0", ini.c_str());
        WritePrivateProfileStringW(L"cheats", L"ammo", settings.infiniteAmmo ? L"1" : L"0", ini.c_str());
        settings.cheats = enabledCheats();
        settings.cheatFile = narrow(cheatFilePath());
    }
    SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
    DestroyWindow(hwnd);
    return st.play;
}

}  // namespace app
