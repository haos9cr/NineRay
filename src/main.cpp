// main.cpp - NineRay: a small graphical shell for Xray (TUN mode).
// C++ / Win32 / Direct2D / DirectWrite. Author: haos9cr. MIT License.
//
// Same UI toolkit as VTFViewer: Windows 11 Mica across the whole window, title
// bar merged with the toolbar, own caption buttons (snap layouts supported),
// Fluent-style controls drawn with Direct2D, a settings page, light/dark theme,
// English/Russian. Windows 10: same UI under the standard title bar.
//
// Servers are imported from vless:// links and can only be renamed, deleted or
// made active: their parameters are never shown and can't be copied back out.
// Links are stored encrypted with DPAPI; the Xray config goes to xray.exe
// through stdin and never touches the disk.

#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00   // Windows 10
#endif
#ifndef WINVER
#define WINVER 0x0A00
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <objbase.h>
#include <windowsx.h>
#include <shellapi.h>
#include <dwmapi.h>
#include <d2d1.h>
#include <d2d1helper.h>
#include <dwrite.h>
#include <winsock2.h>
#include <ws2ipdef.h>
#include <iphlpapi.h>
#include <netioapi.h>
#include <commdlg.h>
#include <memory>
#include <climits>
#include <map>
#include <deque>
#include <ctime>

#include <string>
#include <vector>
#include <deque>
#include <unordered_map>
#include <cstdint>
#include <cstdio>
#include <cstdarg>
#include <cstring>
#include <cmath>
#include <algorithm>

#include "platform.h"
#include "links.h"
#include "rules.h"
#include "xrayconf.h"
#include "singconf.h"
#include "version.h"
#include "core.h"
#include "tester.h"
#include "strings.h"

#define NR_WIDEN2(x) L##x
#define NR_WIDEN(x) NR_WIDEN2(x)

#pragma comment(lib, "d2d1.lib")
#pragma comment(lib, "dwrite.lib")
#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "iphlpapi.lib")
#pragma comment(lib, "comdlg32.lib")
#pragma comment(lib, "version.lib")

// --- DWM attribute ids (numeric: older SDK headers may lack them) -----------
static const DWORD kDwmCloak              = 13;
static const DWORD kDwmDarkModeOld        = 19;
static const DWORD kDwmDarkMode           = 20;
static const DWORD kDwmCornerPreference   = 33;
static const DWORD kDwmSystemBackdropType = 38;   // Win11 22H2+
static const DWORD kDwmMicaEffect         = 1029; // Win11 21H2 (undocumented)

static const UINT WM_APP_TRAY = WM_APP + 1;
static const UINT WM_APP_SHOW = WM_APP + 2;       // another instance asks us to show up
static const wchar_t* kRegPath = L"Software\\haos9cr\\NineRay";
static const wchar_t* kClassName = L"NineRayWindow";
static const wchar_t* kProxyBackup = L"Software\\haos9cr\\NineRay\\ProxyBackup";
static const int kIconId = 1, kIconOffId = 2;
static const int kSocksPort = 10808;
static const size_t kLogMax = 1500;

enum {
    TIMER_TIP = 1, TIMER_SPIN, TIMER_STATS, TIMER_TOAST, TIMER_RETRY, TIMER_CONNECT,
    TIMER_AUTOUPD, TIMER_CONFIRM, TIMER_SUBS, TIMER_CHECK,
};
static const UINT WM_SUB_DONE = WM_APP + 40;    // lParam: SubResult* (delete it)
static const UINT WM_TEST_DONE = WM_APP + 41;   // lParam: TestDone* (delete it)
static const UINT WM_CHECK_DONE = WM_APP + 42;  // wParam: connection serial, lParam: tester::Result* (delete it)
static const UINT WM_STOP_DONE = WM_APP + 43;   // wParam: 0 = a core stopped, 1 = the TUN adapter wait ended

template <class T> static void SafeRelease(T*& p) { if (p) { p->Release(); p = nullptr; } }

// ---------------------------------------------------------------------------
// Fluent theme (same palette as VTFViewer)
// ---------------------------------------------------------------------------
struct Theme {
    bool dark = true;
    D2D1_COLOR_F solidBg, cardBg, textPri, textSec, textTer, textDis, error, closeRed, onAccent, danger;
};
static Theme T;

static D2D1_COLOR_F ink(float a) {
    return T.dark ? D2D1::ColorF(1.0f, 1.0f, 1.0f, a) : D2D1::ColorF(0.0f, 0.0f, 0.0f, a * 0.62f);
}

static void fillTheme(bool dark) {
    T.dark = dark;
    if (dark) {
        T.solidBg = D2D1::ColorF(0x202020);
        T.cardBg  = D2D1::ColorF(0x2C2C2C);
        T.textPri = D2D1::ColorF(0xFFFFFF);   T.textSec = D2D1::ColorF(1, 1, 1, 0.786f);
        T.textTer = D2D1::ColorF(1, 1, 1, 0.544f); T.textDis = D2D1::ColorF(1, 1, 1, 0.362f);
        T.error   = D2D1::ColorF(0xFF99A4);
        T.onAccent = D2D1::ColorF(0x000000);
    } else {
        T.solidBg = D2D1::ColorF(0xF3F3F3);
        T.cardBg  = D2D1::ColorF(0xFBFBFB);
        T.textPri = D2D1::ColorF(0, 0, 0, 0.896f); T.textSec = D2D1::ColorF(0, 0, 0, 0.606f);
        T.textTer = D2D1::ColorF(0, 0, 0, 0.446f); T.textDis = D2D1::ColorF(0, 0, 0, 0.361f);
        T.error   = D2D1::ColorF(0xC42B1C);
        T.onAccent = D2D1::ColorF(0xFFFFFF);
    }
    T.closeRed = D2D1::ColorF(0xC42B1C);
    T.danger = D2D1::ColorF(0xC42B1C);
}

// Icon glyphs (shared by Segoe Fluent Icons and Segoe MDL2 Assets)
namespace glyph {
    static const wchar_t Power = 0xE7E8, Gear = 0xE713, Add = 0xE710, Paste = 0xE77F;
    static const wchar_t Rename = 0xE8AC, Delete = 0xE74D, Sync = 0xE895, Log = 0xE8A5;
    static const wchar_t Globe = 0xE774, Edit = 0xE70F, Cancel = 0xE711, More = 0xE712;
    static const wchar_t ChevronDown = 0xE70D, Check = 0xE73E;
    static const wchar_t Back = 0xE72B;
    static const wchar_t Min = 0xE921, Max = 0xE922, Restore = 0xE923, Close = 0xE8BB;
}

// ---------------------------------------------------------------------------
// UI model
// ---------------------------------------------------------------------------
enum ButtonId {
    BID_NONE = 0,
    BID_SETTINGS, BID_POWER, BID_ROUTE, BID_ROUTE_MORE, BID_MENU_ITEM, BID_PASTE,
    BID_PROFILE, BID_RENAME, BID_DELETE, BID_LOG, BID_LOG_CLOSE, BID_UPDATE,
    BID_BACK, BID_TUN, BID_SET_TOGGLE, BID_SET_COMBO, BID_SET_ACTION,   // settings page: index = SetId / SetAction
    BID_FIELD, BID_RULE_ADD, BID_RULE_DEL, BID_RULE_COMBO, BID_RULE_CAT,  // rules page
    BID_APPS_RUNNING, BID_APPS_BROWSE, BID_RULES_TEXT, BID_PROC, BID_PICK_REFRESH,
    BID_SUB_REFRESH, BID_SUB_DEL, BID_SUB_RENAME, BID_GROUP,              // list groups: index = subscription
    BID_TEST, BID_TEST_ALL,                                               // server checks
    BID_RULES_SAVE, BID_RULES_CANCEL,                                     // rules page bottom bar
};
enum Group { GRP_BAR = 0, GRP_MAIN, GRP_LIST, GRP_PAGE, GRP_MENU };
enum MenuKind { MENU_NONE = 0, MENU_ROUTES, MENU_ROUTE_ACT, MENU_SETTING, MENU_RULE, MENU_CAT, MENU_TEST, MENU_TEST_ALL };
enum EditTarget { EDIT_PROFILE = 0, EDIT_ROUTE, EDIT_FIELD, EDIT_SUB };

struct MenuItem {
    std::wstring text;
    int value = 0;
    bool check = false, sep = false, enabled = true, danger = false;
};

struct Button {
    D2D1_RECT_F rect{};
    ButtonId id = BID_NONE;
    int index = 0;
    wchar_t icon = 0;
    std::wstring text, tip;
    bool active = false, enabled = true;
    bool seg = false;           // item of a segmented control
    bool pill = false;          // small rounded text button
    bool danger = false;        // red filled (delete confirmation)
    bool dim = false;           // quiet icon (row actions)
    bool filled = false;        // standard (filled) button
    bool accentFill = false;    // ... in the accent colour (the main action)
    Group group = GRP_BAR;
    int key() const { return (int)id * 4096 + index; }
};

struct PageRow { D2D1_RECT_F r; wchar_t icon; std::wstring title, desc; };   // settings page card

struct ListRow {                  // a line on the rules page (or a muted note)
    D2D1_RECT_F r{};
    std::wstring text;
    wchar_t icon = 0;
    bool mono = false, bad = false, note = false;
};

struct ProcInfo {                 // running-apps picker
    std::wstring name, path, desc;
    bool window = false;
    std::vector<uint32_t> px;     // 32x32 premultiplied BGRA icon
    ID2D1Bitmap* bmp = nullptr;
};

enum FieldId { FLD_APP = 0, FLD_PROXY, FLD_DIRECT, FLD_BLOCK, FLD_FILTER, FLD_COUNT };

enum ItemKind { SI_TEXT = 0, SI_LINE };
struct Item {
    ItemKind kind = SI_TEXT;
    D2D1_RECT_F r{};
    std::wstring text;
    IDWriteTextFormat* f = nullptr;
    D2D1_COLOR_F col{};
    DWRITE_TEXT_ALIGNMENT align = DWRITE_TEXT_ALIGNMENT_LEADING;
};


struct Profile {
    std::wstring name;
    std::string link;
    // derived (never shown in full)
    int kind = 0;                      // links::Kind
    bool valid = false;
    std::wstring summary;
    std::string host, fragment;
    std::string sub;                   // id of the subscription it came from ("" = added by hand)
};

// A subscription: a link that returns server links (base64 or plain, one per line).
struct Sub {
    std::string id, url;               // the url carries the person's token: never shown in full
    std::wstring title;
    int64_t last = 0;                  // unix time of the last good update
    int hours = 12;                    // update interval (the server may set it)
    int64_t expire = 0;                // subscription-userinfo, 0 = not given
    uint64_t used = 0, total = 0;
    std::wstring error;
    bool busy = false;
    bool collapsed = false;            // its group is folded in the list
    bool named = false;                // renamed by the user: keep the title the server sends
};

struct TestRes {                       // last check of a server (keyed by its link)
    int ms = -1;                       // delay; -1 = not checked
    double mbps = -1;                  // speed; -1 = not checked
    bool pingFail = false, speedFail = false;
    int running = 0;                   // 0, or 1 + tester::Kind
    bool queued = false;
};

struct ListEntry { bool header; int sub; int prof; };   // server list: group headers and rows
struct HeaderRect { D2D1_RECT_F r; int sub; };

enum ConnState { CS_OFF = 0, CS_PREPARING, CS_CONNECTING, CS_RECONNECTING, CS_ON, CS_STOPPING };

struct App {
    HWND hwnd = nullptr;
    HINSTANCE hinst = nullptr;
    UINT dpi = 96;
    DWORD build = 0;
    bool customFrame = false;
    bool active = true;
    bool elevated = false;
    bool quitting = false;
    D2D1_COLOR_F accent = D2D1::ColorF(0x60CDFF);

    // settings
    int lang = LANG_EN;
    int themeMode = 0;
    std::string route = "b:0";       // selected routing list (see loadList)
    std::vector<std::wstring> userLists;
    bool autostart = false, connectOnStart = false, autoUpdate = true;
    bool ipv6 = true, leakProtect = true, blockAds = false, closeToTray = true;
    bool tun = true, fakeip = false, mux = false, logToFile = false;
    int fragment = 0, mtuIdx = 0, stack = 0, dnsRemote = 0, dnsDirect = 0;
    int hy2Up = 0, hy2Down = 0, hy2Hop = 1, logLevel = 0;   // indexes into the choice tables

    // D2D / DWrite
    ID2D1Factory* d2d = nullptr;
    IDWriteFactory* dwrite = nullptr;
    ID2D1StrokeStyle* roundCap = nullptr;
    ID2D1HwndRenderTarget* rt = nullptr;
    ID2D1SolidColorBrush* brush = nullptr;
    IDWriteTextFormat *fText = nullptr, *fSmall = nullptr, *fTrim = nullptr, *fStrong = nullptr;
    IDWriteTextFormat *fHead = nullptr, *fTitle = nullptr, *fIcon = nullptr, *fIconSm = nullptr;
    IDWriteTextFormat *fBigIcon = nullptr, *fMono = nullptr, *fPage = nullptr, *fSmallTrim = nullptr, *fSmallWrap = nullptr;
    IDWriteInlineObject* ellipsis = nullptr;
    IDWriteInlineObject* ellipsisMono = nullptr;
    IDWriteInlineObject* ellipsisSmall = nullptr;

    // servers
    std::vector<Profile> profiles;
    int activeProfile = -1;

    // connection
    core::Runner runner;
    int conn = CS_OFF;
    bool wantOn = false;
    int retries = 0;
    std::wstring lastError;
    std::wstring lastErrLine;
    bool fatal = false;            // Xray rejected the config: retrying won't help
    ULONGLONG connectedAt = 0;
    bool haveCounters = false;
    uint64_t prevIn = 0, prevOut = 0;
    double rateIn = 0, rateOut = 0;
    std::vector<std::string> redactList;
    uint64_t listMtime = 0;
    int listBase = 0, listRules = 0;   // of the selected user list (tooltip)
    bool sbViaFile = false, switchToFile = false;
    int statTick = 0;

    // updates
    int updStage = 0, updPct = -1;
    std::string xrayVer, sbVer;
    std::wstring rulesDate;

    // log
    std::deque<std::wstring> log;
    bool logOn = false;
    float logScroll = 0;   // lines scrolled up from the bottom

    // toast
    std::wstring toast;
    bool toastError = false;

    // editing (rename)
    int editIndex = -1;
    int editTarget = EDIT_PROFILE;
    std::wstring editBuf;
    bool editAll = false;
    int confirmDel = -1;
    std::vector<Sub> subs;
    int confirmSub = -1;
    std::vector<HeaderRect> listHeaders;
    std::map<std::string, TestRes> tests;
    std::deque<std::pair<std::string, int>> testQueue;
    int testsRunning = 0;
    int checkMs = -1;                  // traffic check through the running core
    bool checkFail = false, checkBusy = false;
    std::wstring checkErr;
    unsigned connSerial = 0;           // so a check from an older connection is ignored
    // the core is stopped on worker threads; a start waits for them (no frozen window)
    int stopsPending = 0, tunWaits = 0;
    bool startPending = false, tunWaited = false;
    int busySetting = -1;              // settings row that triggered the running reconnect
    bool preferHy2 = true;
    struct {                           // automatic server choice
        bool on = false, manual = false, reconnect = false;
        std::vector<std::string> links;
    } pick;

    // tray
    NOTIFYICONDATAW nid = {};
    bool trayAdded = false;
    bool trayHintShown = false;
    UINT msgTaskbarCreated = 0;
    HICON iconOn = nullptr, iconOff = nullptr;

    // layout (DIPs)
    float W = 0, H = 0, rowH = 48, barH = 44;
    std::vector<Button> buttons;
    std::vector<D2D1_RECT_F> segs;
    D2D1_RECT_F capRect[3] = {};
    D2D1_RECT_F card{}, listRect{}, infoText{}, pageRect{};
    D2D1_POINT_2F powerC{};
    float powerR = 40;
    float listScroll = 0, listContentH = 0;
    bool settingsOpen = false;   // the settings page is shown
    bool rulesOpen = false;      // the rules editor page is shown
    bool appsOpen = false;       // ... with the running-apps picker on top
    rules::Doc doc;              // the list being edited
    std::wstring docName;
    bool docDirty = false;       // saved but not applied yet
    uint64_t docMtime = 0;
    std::wstring fieldBuf[FLD_COUNT];
    std::vector<ListRow> pageList;
    std::vector<ProcInfo> procs;
    float rulesScroll = 0;
    float pageScroll = 0, pageContentH = 0;
    std::vector<Item> pageItems;
    std::vector<PageRow> pageRows;
    int menuSetting = -1;
    HANDLE logFile = INVALID_HANDLE_VALUE;
    int logFileDay = -1;
    bool sysProxy = false;       // our system proxy is set
    D2D1_RECT_F routeCombo{};
    float routeLabelY = 0;
    int menu = MENU_NONE;
    std::vector<MenuItem> menuItems;
    D2D1_RECT_F menuRect{}, menuAnchor{};
    bool menuConfirm = false;

    // interaction
    bool trackingLeave = false, trackingNcLeave = false;
    float mouseX = -1, mouseY = -1;
    int hotKey = 0, pressedKey = 0, capHot = 0, capPressed = 0;
    bool showTip = false;
};

static App g;

static void redraw() { if (g.hwnd) InvalidateRect(g.hwnd, nullptr, FALSE); }
static float toDip(int px) { return px * 96.0f / g.dpi; }
static bool ptIn(const D2D1_RECT_F& r, float x, float y) {
    return x >= r.left && x < r.right && y >= r.top && y < r.bottom;
}
static bool hasRect(const D2D1_RECT_F& r) { return r.right > r.left && r.bottom > r.top; }
static bool pageOpen() { return g.settingsOpen || g.rulesOpen; }

// ---------------------------------------------------------------------------
// Localisation
// ---------------------------------------------------------------------------
static const wchar_t* tr(int id) {
    if (id < 0 || id >= STR_COUNT) return L"";
    return (g.lang == LANG_RU ? kStrRu : kStrEn)[id];
}
static std::wstring trf(int id, ...) {
    wchar_t buf[1024];
    va_list ap;
    va_start(ap, id);
    vswprintf_s(buf, 1024, tr(id), ap);
    va_end(ap);
    return buf;
}

// ---------------------------------------------------------------------------
// Settings (HKCU\Software\haos9cr\NineRay)
// ---------------------------------------------------------------------------
static DWORD regGet(const wchar_t* name, DWORD def) {
    DWORD v = 0, size = sizeof(v);
    if (RegGetValueW(HKEY_CURRENT_USER, kRegPath, name, RRF_RT_REG_DWORD, nullptr, &v, &size) == ERROR_SUCCESS)
        return v;
    return def;
}
static void regSet(const wchar_t* name, DWORD v) {
    HKEY k;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, kRegPath, 0, nullptr, 0, KEY_SET_VALUE, nullptr, &k, nullptr) == ERROR_SUCCESS) {
        RegSetValueExW(k, name, 0, REG_DWORD, (const BYTE*)&v, sizeof(v));
        RegCloseKey(k);
    }
}
static std::string regGetStr(const wchar_t* name) {
    wchar_t buf[1024];
    DWORD size = sizeof(buf);
    if (RegGetValueW(HKEY_CURRENT_USER, kRegPath, name, RRF_RT_REG_SZ, nullptr, buf, &size) == ERROR_SUCCESS)
        return plat::toUtf8(buf);
    return "";
}
static void regSetStr(const wchar_t* name, const std::string& v) {
    HKEY k;
    std::wstring w = plat::fromUtf8(v);
    if (RegCreateKeyExW(HKEY_CURRENT_USER, kRegPath, 0, nullptr, 0, KEY_SET_VALUE, nullptr, &k, nullptr) == ERROR_SUCCESS) {
        RegSetValueExW(k, name, 0, REG_SZ, (const BYTE*)w.c_str(), (DWORD)((w.size() + 1) * sizeof(wchar_t)));
        RegCloseKey(k);
    }
}
static uint64_t nowUnix() {
    FILETIME ft;
    GetSystemTimeAsFileTime(&ft);
    uint64_t t = ((uint64_t)ft.dwHighDateTime << 32) | ft.dwLowDateTime;
    return t / 10000000ULL - 11644473600ULL;
}
static void saveWindowState() {
    WINDOWPLACEMENT wp = {};
    wp.length = sizeof(wp);
    if (!GetWindowPlacement(g.hwnd, &wp)) return;
    RECT r = wp.rcNormalPosition;
    regSet(L"WindowWidth",  (DWORD)MulDiv(r.right - r.left, 96, g.dpi));
    regSet(L"WindowHeight", (DWORD)MulDiv(r.bottom - r.top, 96, g.dpi));
}

// ---------------------------------------------------------------------------
// System helpers
// ---------------------------------------------------------------------------
static DWORD windowsBuild() {
    typedef LONG (WINAPI *RtlGetVersionFn)(OSVERSIONINFOW*);
    HMODULE nt = GetModuleHandleW(L"ntdll.dll");
    if (!nt) return 0;
    RtlGetVersionFn fn = reinterpret_cast<RtlGetVersionFn>(reinterpret_cast<void*>(GetProcAddress(nt, "RtlGetVersion")));
    OSVERSIONINFOW vi = {};
    vi.dwOSVersionInfoSize = sizeof(vi);
    if (fn && fn(&vi) == 0) return vi.dwBuildNumber;
    return 0;
}

static D2D1_COLOR_F readAccent(bool dark) {
    BYTE pal[32] = {};
    DWORD size = sizeof(pal);
    if (RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Accent",
                     L"AccentPalette", RRF_RT_REG_BINARY, nullptr, pal, &size) == ERROR_SUCCESS && size >= 20) {
        int i = dark ? 4 : 16;
        return D2D1::ColorF(pal[i] / 255.0f, pal[i + 1] / 255.0f, pal[i + 2] / 255.0f, 1.0f);
    }
    return dark ? D2D1::ColorF(0x60CDFF) : D2D1::ColorF(0x005FB8);
}

static bool systemPrefersDark() {
    DWORD v = 1, size = sizeof(v);
    if (RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                     L"AppsUseLightTheme", RRF_RT_REG_DWORD, nullptr, &v, &size) == ERROR_SUCCESS)
        return v == 0;
    return false;
}

static int frameThicknessPx() {
    return GetSystemMetricsForDpi(SM_CYFRAME, g.dpi) + GetSystemMetricsForDpi(SM_CXPADDEDBORDER, g.dpi);
}

static std::wstring rateString(double bytesPerSec) {
    wchar_t b[64];
    const bool ru = g.lang == LANG_RU;
    if (bytesPerSec >= 1024.0 * 1024.0) swprintf_s(b, ru ? L"%.1f \u041C\u0411/\u0441" : L"%.1f MB/s", bytesPerSec / (1024.0 * 1024.0));
    else if (bytesPerSec >= 1024.0)     swprintf_s(b, ru ? L"%.0f \u041A\u0411/\u0441" : L"%.0f KB/s", bytesPerSec / 1024.0);
    else                                swprintf_s(b, ru ? L"%.0f \u0411/\u0441" : L"%.0f B/s", bytesPerSec);
    return b;
}

static std::wstring profilesPath() { return plat::join(plat::dataDir(), L"profiles.dat"); }

// ---------------------------------------------------------------------------
// Profiles (DPAPI-encrypted file)
// ---------------------------------------------------------------------------
static void deriveProfile(Profile& p) {
    std::string err;
    p.kind = links::kindOf(p.link);
    p.valid = false;
    p.host.clear();
    p.fragment.clear();
    if (p.kind == links::K_VLESS) {
        links::Vless v;
        if ((p.valid = links::parse(p.link, v, err))) {
            p.summary = plat::fromUtf8(links::summary(v));
            p.host = v.host;
            p.fragment = v.name;
        }
    } else if (p.kind == links::K_HY2) {
        links::Hy2 h;
        if ((p.valid = links::parseHy2(p.link, h, err))) {
            p.summary = plat::fromUtf8(links::summary(h));
            p.host = h.host;
            p.fragment = h.name;
        }
    }
    if (!p.valid) p.summary = tr(S_INVALID);
}

static std::wstring cleanName(std::wstring s) {
    for (auto& c : s) if (c == L'\t' || c == L'\r' || c == L'\n') c = L' ';
    size_t a = s.find_first_not_of(L' '), b = s.find_last_not_of(L' ');
    if (a == std::wstring::npos) return L"";
    s = s.substr(a, b - a + 1);
    if (s.size() > 64) s.resize(64);
    return s;
}

static void saveProfiles() {
    std::string text = "NRP1\nactive\t" + std::to_string(g.activeProfile) + "\n";
    for (auto& s : g.subs)
        text += "sub\t" + s.id + "\t" + s.url + "\t" + plat::toUtf8(cleanName(s.title)) + "\t" + std::to_string(s.last) + "\t" +
                std::to_string(s.hours) + "\t" + std::to_string(s.expire) + "\t" + std::to_string(s.used) + "\t" +
                std::to_string(s.total) + "\t" + (s.collapsed ? "1" : "0") + "\t" + (s.named ? "1" : "0") + "\n";
    for (auto& p : g.profiles)
        text += plat::toUtf8(cleanName(p.name)) + "\t" + p.link + (p.sub.empty() ? "" : "\t" + p.sub) + "\n";
    std::string blob;
    if (plat::protect(text, blob)) plat::writeFile(profilesPath(), blob);
    SecureZeroMemory(&text[0], text.size());
}

static void loadProfiles() {
    g.profiles.clear();
    g.subs.clear();
    g.activeProfile = -1;
    std::string blob, text;
    if (!plat::readFile(profilesPath(), blob) || !plat::unprotect(blob, text)) return;
    size_t pos = 0;
    bool first = true;
    while (pos < text.size()) {
        size_t e = text.find('\n', pos);
        if (e == std::string::npos) e = text.size();
        std::string line = text.substr(pos, e - pos);
        pos = e + 1;
        if (first) { first = false; if (line != "NRP1") return; continue; }
        std::vector<std::string> f;
        for (size_t s = 0;;) {
            size_t t = line.find('\t', s);
            f.push_back(line.substr(s, t == std::string::npos ? std::string::npos : t - s));
            if (t == std::string::npos) break;
            s = t + 1;
        }
        if (f.size() < 2) continue;
        if (f[0] == "active") { g.activeProfile = atoi(f[1].c_str()); continue; }
        if (f[0] == "sub" && f.size() >= 4 && f[1].find("://") == std::string::npos) {
            Sub s;
            s.id = f[1]; s.url = f[2]; s.title = plat::fromUtf8(f[3]);
            if (f.size() > 4) s.last = _atoi64(f[4].c_str());
            if (f.size() > 5) s.hours = std::max(1, atoi(f[5].c_str()));
            if (f.size() > 6) s.expire = _atoi64(f[6].c_str());
            if (f.size() > 7) s.used = _strtoui64(f[7].c_str(), nullptr, 10);
            if (f.size() > 8) s.total = _strtoui64(f[8].c_str(), nullptr, 10);
            if (f.size() > 9) s.collapsed = f[9] == "1";
            if (f.size() > 10) s.named = f[10] == "1";
            g.subs.push_back(s);
            continue;
        }
        Profile p;
        p.name = plat::fromUtf8(f[0]);
        p.link = f[1];
        if (f.size() > 2) p.sub = f[2];
        deriveProfile(p);
        g.profiles.push_back(p);
    }
    SecureZeroMemory(&text[0], text.size());
    if (g.activeProfile >= (int)g.profiles.size()) g.activeProfile = g.profiles.empty() ? -1 : 0;
    if (g.activeProfile < 0 && !g.profiles.empty()) g.activeProfile = 0;
}

// ---------------------------------------------------------------------------
// Device resources
// ---------------------------------------------------------------------------
static bool createDeviceResources() {
    if (g.rt) return true;
    RECT rc; GetClientRect(g.hwnd, &rc);
    D2D1_SIZE_U size = D2D1::SizeU((UINT32)(rc.right - rc.left), (UINT32)(rc.bottom - rc.top));
    D2D1_RENDER_TARGET_PROPERTIES rtp = D2D1::RenderTargetProperties(
        D2D1_RENDER_TARGET_TYPE_DEFAULT, D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED));
    if (FAILED(g.d2d->CreateHwndRenderTarget(rtp, D2D1::HwndRenderTargetProperties(g.hwnd, size), &g.rt)))
        return false;
    g.rt->SetDpi((float)g.dpi, (float)g.dpi);
    g.rt->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
    g.rt->CreateSolidColorBrush(T.textPri, &g.brush);
    return true;
}

static void discardDeviceResources() {
    for (auto& p : g.procs) SafeRelease(p.bmp);
    SafeRelease(g.brush);
    SafeRelease(g.rt);
}

static void applyTheme() {
    bool dark = g.themeMode == 2 || (g.themeMode == 0 && systemPrefersDark());
    fillTheme(dark);
    g.accent = readAccent(dark);
    if (g.hwnd) {
        BOOL d = dark ? TRUE : FALSE;
        if (FAILED(DwmSetWindowAttribute(g.hwnd, kDwmDarkMode, &d, sizeof(d))))
            DwmSetWindowAttribute(g.hwnd, kDwmDarkModeOld, &d, sizeof(d));
        redraw();
    }
}

// ---------------------------------------------------------------------------
// Drawing helpers
// ---------------------------------------------------------------------------
static float measureText(IDWriteTextFormat* fmt, const std::wstring& s) {
    static std::unordered_map<std::wstring, float> cache;
    if (!g.dwrite || !fmt || s.empty()) return 0;
    std::wstring key = s;
    key += L'\x1';
    key += std::to_wstring((uintptr_t)fmt);
    auto it = cache.find(key);
    if (it != cache.end()) return it->second;
    IDWriteTextLayout* layout = nullptr;
    float w = 0;
    if (SUCCEEDED(g.dwrite->CreateTextLayout(s.c_str(), (UINT32)s.size(), fmt, 8000.0f, 200.0f, &layout))) {
        DWRITE_TEXT_METRICS m{};
        layout->GetMetrics(&m);
        w = m.widthIncludingTrailingWhitespace;
        layout->Release();
    }
    if (cache.size() > 4096) cache.clear();
    cache[key] = w;
    return w;
}

static void drawText(const std::wstring& s, const D2D1_RECT_F& r, IDWriteTextFormat* fmt, const D2D1_COLOR_F& col,
                     DWRITE_TEXT_ALIGNMENT align = DWRITE_TEXT_ALIGNMENT_LEADING) {
    if (s.empty() || !fmt || r.right <= r.left) return;
    fmt->SetTextAlignment(align);
    fmt->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
    g.brush->SetColor(col);
    g.rt->DrawTextW(s.c_str(), (UINT32)s.size(), fmt, r, g.brush, D2D1_DRAW_TEXT_OPTIONS_CLIP);
}

static void drawGlyph(wchar_t ch, const D2D1_RECT_F& r, IDWriteTextFormat* fmt, const D2D1_COLOR_F& col) {
    wchar_t s[2] = { ch, 0 };
    drawText(s, r, fmt, col, DWRITE_TEXT_ALIGNMENT_CENTER);
}

static void fillRect(const D2D1_RECT_F& r, const D2D1_COLOR_F& c) {
    g.brush->SetColor(c);
    g.rt->FillRectangle(r, g.brush);
}

static void fillRound(const D2D1_RECT_F& r, float rad, const D2D1_COLOR_F& c) {
    g.brush->SetColor(c);
    g.rt->FillRoundedRectangle(D2D1::RoundedRect(r, rad, rad), g.brush);
}

static void strokeRound(const D2D1_RECT_F& r, float rad, const D2D1_COLOR_F& c, float w = 1.0f) {
    g.brush->SetColor(c);
    D2D1_RECT_F h = D2D1::RectF(r.left + w * 0.5f, r.top + w * 0.5f, r.right - w * 0.5f, r.bottom - w * 0.5f);
    g.rt->DrawRoundedRectangle(D2D1::RoundedRect(h, rad, rad), g.brush, w);
}

static void drawCard(const D2D1_RECT_F& r, float rad = 8, float alpha = 0.97f) {
    D2D1_COLOR_F bg = T.cardBg; bg.a = alpha;
    fillRound(r, rad, bg);
    strokeRound(r, rad, ink(0.08f));
}

static void drawShadow(const D2D1_RECT_F& r, float rad) {
    for (int i = 1; i <= 4; ++i) {
        float g2 = 2.0f * i;
        D2D1_RECT_F s = D2D1::RectF(r.left - g2 * 0.5f, r.top - g2 * 0.2f + 2, r.right + g2 * 0.5f, r.bottom + g2);
        fillRound(s, rad + g2, D2D1::ColorF(0, 0, 0, 0.07f));
    }
}

// Windows 11 style indeterminate progress ring.
static void paintSpinner(D2D1_POINT_2F c, float r, float width, const D2D1_COLOR_F& col) {
    const float pi = 3.14159265f;
    double t = GetTickCount64() / 1000.0;
    float rot = (float)std::fmod(t * 420.0, 360.0);
    float sweep = 40.0f + 230.0f * (float)(0.5 - 0.5 * std::cos(t * 2.6));
    float a0 = rot * pi / 180.0f, a1 = (rot + sweep) * pi / 180.0f;
    ID2D1PathGeometry* pg = nullptr;
    if (FAILED(g.d2d->CreatePathGeometry(&pg))) return;
    ID2D1GeometrySink* sink = nullptr;
    if (SUCCEEDED(pg->Open(&sink))) {
        int steps = std::max(8, (int)(sweep / 6.0f));
        sink->BeginFigure(D2D1::Point2F(c.x + r * std::cos(a0), c.y + r * std::sin(a0)), D2D1_FIGURE_BEGIN_HOLLOW);
        for (int i = 1; i <= steps; ++i) {
            float a = a0 + (a1 - a0) * (float)i / (float)steps;
            sink->AddLine(D2D1::Point2F(c.x + r * std::cos(a), c.y + r * std::sin(a)));
        }
        sink->EndFigure(D2D1_FIGURE_END_OPEN);
        sink->Close();
        sink->Release();
        g.brush->SetColor(col);
        g.rt->DrawGeometry(pg, g.brush, width, g.roundCap);
    }
    pg->Release();
}

// ---------------------------------------------------------------------------
// Toasts, log
// ---------------------------------------------------------------------------
static void writeLogFile(const std::wstring& line);
static void showToast(const std::wstring& s, bool error = false) {
    if (error) writeLogFile(L"--- " + s);
    g.toast = s;
    g.toastError = error;
    if (g.hwnd) SetTimer(g.hwnd, TIMER_TOAST, error ? 6000 : 3500, nullptr);
    redraw();
}

static std::wstring redact(std::string s) {
    auto rep = [&](const std::string& what) {
        if (what.size() < 3) return;
        size_t p = 0;
        while ((p = s.find(what, p)) != std::string::npos) { s.replace(p, what.size(), "\xE2\x80\xA2\xE2\x80\xA2\xE2\x80\xA2"); p += 3; }
    };
    for (auto& r : g.redactList) rep(r);
    return plat::fromUtf8(s);
}

// --- log file (%APPDATA%\NineRay\logs\NineRay-YYYY-MM-DD.log, lines already masked) ---
static std::wstring logsDir() {
    std::wstring d = plat::join(plat::dataDir(), L"logs");
    plat::ensureDir(d);
    return d;
}

static void closeLogFile() {
    if (g.logFile != INVALID_HANDLE_VALUE) CloseHandle(g.logFile);
    g.logFile = INVALID_HANDLE_VALUE;
    g.logFileDay = -1;
}

static void openLogFile() {
    if (!g.logToFile) return;
    SYSTEMTIME st;
    GetLocalTime(&st);
    if (g.logFile != INVALID_HANDLE_VALUE && g.logFileDay == st.wDay) return;
    closeLogFile();
    wchar_t name[64];
    swprintf_s(name, L"NineRay-%04u-%02u-%02u.log", st.wYear, st.wMonth, st.wDay);
    g.logFile = CreateFileW(plat::join(logsDir(), name).c_str(), FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE,
                            nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (g.logFile != INVALID_HANDLE_VALUE) g.logFileDay = st.wDay;
}

static void writeLogFile(const std::wstring& line) {
    if (!g.logToFile) return;
    openLogFile();   // also rolls over at midnight
    if (g.logFile == INVALID_HANDLE_VALUE) return;
    SYSTEMTIME st;
    GetLocalTime(&st);
    char ts[32];
    snprintf(ts, sizeof(ts), "%02u:%02u:%02u.%03u  ", st.wHour, st.wMinute, st.wSecond, st.wMilliseconds);
    std::string out = ts + plat::toUtf8(line) + "\r\n";
    DWORD wr = 0;
    WriteFile(g.logFile, out.data(), (DWORD)out.size(), &wr, nullptr);
}

// Old logs and reports: keep two weeks.
static void pruneLogs() {
    WIN32_FIND_DATAW fd;
    std::wstring dir = logsDir();
    HANDLE h = FindFirstFileW(plat::join(dir, L"*.*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    FILETIME now;
    GetSystemTimeAsFileTime(&now);
    uint64_t cut = (((uint64_t)now.dwHighDateTime << 32) | now.dwLowDateTime) - 14ULL * 24 * 3600 * 10000000ULL;
    do {
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        uint64_t t = ((uint64_t)fd.ftLastWriteTime.dwHighDateTime << 32) | fd.ftLastWriteTime.dwLowDateTime;
        if (t < cut) DeleteFileW(plat::join(dir, fd.cFileName).c_str());
    } while (FindNextFileW(h, &fd));
    FindClose(h);
}

static void addLog(const std::wstring& line) {
    writeLogFile(line);
    g.log.push_back(line);
    while (g.log.size() > kLogMax) g.log.pop_front();
    if (g.logScroll > 0) g.logScroll += 1;   // keep the view still while reading history
    if (g.logOn) redraw();
}

// ---------------------------------------------------------------------------
// Routing lists (built-in presets + the user's own files)
// ---------------------------------------------------------------------------
// Selection key: "b:<base>" for a preset, "u:<name>" for %APPDATA%\NineRay\routing\<name>.txt
static std::wstring routingDir() {
    std::wstring d = plat::join(plat::dataDir(), L"routing");
    plat::ensureDir(d);
    return d;
}
static std::wstring listPath(const std::wstring& name) { return plat::join(routingDir(), name + L".txt"); }

static void scanLists() {
    g.userLists.clear();
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(plat::join(routingDir(), L"*.txt").c_str(), &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
            std::wstring n = fd.cFileName;
            g.userLists.push_back(n.substr(0, n.size() - 4));
        } while (FindNextFileW(h, &fd));
        FindClose(h);
    }
    std::sort(g.userLists.begin(), g.userLists.end(), [](const std::wstring& a, const std::wstring& b) {
        return CompareStringEx(LOCALE_NAME_USER_DEFAULT, NORM_IGNORECASE | SORT_DIGITSASNUMBERS,
                               a.c_str(), -1, b.c_str(), -1, nullptr, nullptr, 0) == CSTR_LESS_THAN;
    });
}

static int builtinSel() {   // preset base, or -1 for a user list
    if (g.route.size() == 3 && g.route[0] == 'b' && g.route[1] == ':' && g.route[2] >= '0' && g.route[2] <= '2')
        return g.route[2] - '0';
    return -1;
}
static std::wstring userSel() { return builtinSel() < 0 && g.route.size() > 2 ? plat::fromUtf8(g.route.substr(2)) : L""; }

static const wchar_t* baseName(int b) {
    switch (b) {
        case rules::BASE_EXCEPT_RU: return tr(N_EXRU);
        case rules::BASE_ALL:       return tr(N_ALL);
        case rules::BASE_DIRECT:    return tr(N_DIRECT);
        default:                    return tr(N_BLOCKED);
    }
}

static std::wstring routeDisplayName() {
    int b = builtinSel();
    return b >= 0 ? std::wstring(baseName(b)) : userSel();
}

// Loads the selected list. Missing user file -> falls back to the first preset.
static rules::List loadList(bool report) {
    rules::List L;
    int b = builtinSel();
    if (b >= 0) { L.base = b; g.listMtime = 0; return L; }
    std::wstring p = listPath(userSel());
    std::string text;
    if (!plat::readFile(p, text)) {
        g.route = "b:0";
        regSetStr(L"Route", g.route);
        L.base = rules::BASE_BLOCKED;
        g.listMtime = 0;
        return L;
    }
    rules::parse(text, L, rules::BASE_BLOCKED);
    g.listMtime = plat::fileTime(p);
    g.listBase = L.base;
    g.listRules = (int)L.rules.size();
    if (report && !L.badLines.empty()) {
        std::wstring lines;
        for (size_t i = 0; i < L.badLines.size() && i < 6; ++i) {
            if (i) lines += L", ";
            lines += std::to_wstring(L.badLines[i]);
        }
        if (L.badLines.size() > 6) lines += L"\u2026";
        showToast(trf(F_RULES_BAD, lines.c_str()), true);
    }
    return L;
}

static std::string templateFor(int base) {
    std::string t = plat::toUtf8(tr(ROUTING_TEMPLATE));
    size_t p = t.find("{base}");
    if (p != std::string::npos) t.replace(p, 6, rules::baseKey(base));
    std::string crlf = "\xEF\xBB\xBF";   // Notepad-friendly: BOM + CRLF
    for (char c : t) { if (c == '\n') crlf += '\r'; crlf += c; }
    return crlf;
}

static std::wstring sanitizeListName(std::wstring s) {
    std::wstring o;
    for (wchar_t c : s) if (c >= 32 && !wcschr(L"\\/:*?\"<>|", c)) o += c;
    while (!o.empty() && (o.back() == L' ' || o.back() == L'.')) o.pop_back();
    while (!o.empty() && o.front() == L' ') o.erase(o.begin());
    if (o.size() > 48) o.resize(48);
    return o;
}

static std::wstring uniqueListName(const std::wstring& base) {
    std::wstring n = sanitizeListName(base);
    if (n.empty()) n = tr(S_NEW_LIST);
    if (!plat::fileExists(listPath(n))) return n;
    for (int i = 2; i < 1000; ++i) {
        std::wstring c = n + L" " + std::to_wstring(i);
        if (!plat::fileExists(listPath(c))) return c;
    }
    return n + L" " + std::to_wstring(GetTickCount() % 100000);
}

// ---------------------------------------------------------------------------
// Layout
// ---------------------------------------------------------------------------
static float s_bh = 32;

static Button& pushButton(D2D1_RECT_F r, ButtonId id, Group grp = GRP_BAR) {
    Button b;
    b.rect = r; b.id = id; b.group = grp;
    g.buttons.push_back(b);
    return g.buttons.back();
}

static float iconW() { return s_bh + 8; }

static Button& addIconR(float& xr, float y, ButtonId id, wchar_t icon, const wchar_t* tip,
                        bool active = false, bool enabled = true, Group grp = GRP_BAR) {
    xr -= iconW();
    Button& b = pushButton(D2D1::RectF(xr, y, xr + iconW(), y + s_bh), id, grp);
    b.icon = icon; b.tip = tip; b.active = active; b.enabled = enabled;
    xr -= 2;
    return b;
}

static void addItem(std::vector<Item>& v, ItemKind k, D2D1_RECT_F r, const std::wstring& t = L"",
                    IDWriteTextFormat* f = nullptr, D2D1_COLOR_F col = D2D1::ColorF(0, 0.0f),
                    DWRITE_TEXT_ALIGNMENT align = DWRITE_TEXT_ALIGNMENT_LEADING) {
    Item it;
    it.kind = k; it.r = r; it.text = t; it.f = f; it.col = col; it.align = align;
    v.push_back(it);
}

static const wchar_t kGlyphTest = 0xE916;   // Stopwatch

static Button& addPill(float xRight, float y, ButtonId id, wchar_t icon, const std::wstring& text,
                       const std::wstring& tip, Group grp = GRP_MAIN) {
    float w = measureText(g.fSmall, text) + (icon ? 44.0f : 24.0f);
    Button& b = pushButton(D2D1::RectF(xRight - w, y, xRight, y + 28), id, grp);
    b.pill = true; b.icon = icon; b.text = text; b.tip = tip;
    return b;
}

static bool isBusy() { return g.conn == CS_PREPARING || g.conn == CS_CONNECTING || g.conn == CS_RECONNECTING || g.conn == CS_STOPPING; }

// ---------------------------------------------------------------------------
// Settings page (Windows 11 "Settings"/Photos style: sections of cards)
// ---------------------------------------------------------------------------
enum SetId {
    SET_CONNECT_START = 0, SET_AUTOSTART, SET_CLOSE_TRAY, SET_AUTOUPD,
    SET_DNS_REMOTE, SET_DNS_DIRECT, SET_FAKEIP, SET_IPV6, SET_LEAK, SET_ADS,
    SET_FRAGMENT, SET_MUX, SET_HY2_UP, SET_HY2_DOWN, SET_HY2_HOP,
    SET_TUN_STACK, SET_TUN_MTU, SET_LANG, SET_THEME, SET_LOGFILE, SET_LOGLEVEL, SET_PREFER_HY2, SET_COUNT
};
enum SetAction { SA_REPORT = 1, SA_LOGDIR, SA_CHECKUPD };

static const int kHy2Up[] = { 0, 10, 20, 50, 100, 200, 500 };
static const int kHy2Down[] = { 0, 50, 100, 200, 300, 500, 1000 };
static const int kHop[] = { 10, 30, 60, 120 };
static const int kMtu[] = { 0, 1280, 1400, 1500, 9000 };
template <class T, size_t N> static int countOf(const T (&)[N]) { return (int)N; }


static int getSetting(int id) {
    switch (id) {
        case SET_CONNECT_START: return g.connectOnStart;
        case SET_PREFER_HY2:    return g.preferHy2;
        case SET_AUTOSTART:     return g.autostart;
        case SET_CLOSE_TRAY:    return g.closeToTray;
        case SET_AUTOUPD:       return g.autoUpdate;
        case SET_DNS_REMOTE:    return g.dnsRemote;
        case SET_DNS_DIRECT:    return g.dnsDirect;
        case SET_FAKEIP:        return g.fakeip;
        case SET_IPV6:          return g.ipv6;
        case SET_LEAK:          return g.leakProtect;
        case SET_ADS:           return g.blockAds;
        case SET_FRAGMENT:      return g.fragment;
        case SET_MUX:           return g.mux;
        case SET_HY2_UP:        return g.hy2Up;
        case SET_HY2_DOWN:      return g.hy2Down;
        case SET_HY2_HOP:       return g.hy2Hop;
        case SET_TUN_STACK:     return g.stack;
        case SET_TUN_MTU:       return g.mtuIdx;
        case SET_LANG:          return g.lang;
        case SET_THEME:         return g.themeMode;
        case SET_LOGFILE:       return g.logToFile;
        case SET_LOGLEVEL:      return g.logLevel;
    }
    return 0;
}

static std::vector<std::wstring> choices(int id) {
    std::vector<std::wstring> c;
    switch (id) {
        case SET_DNS_REMOTE: c = { L"Cloudflare", L"Google", L"Quad9", L"AdGuard" }; break;
        case SET_DNS_DIRECT: c = { tr(DNS_YANDEX), L"Cloudflare (DoH)", L"Google (DoH)", L"AdGuard (DoH)" }; break;
        case SET_FRAGMENT:   c = { tr(C_FRAG_OFF), tr(C_FRAG_SERVER), tr(C_FRAG_ALL) }; break;
        case SET_HY2_UP:     for (int v : kHy2Up) c.push_back(v ? trf(F_MBPS, v) : std::wstring(tr(C_AUTO))); break;
        case SET_HY2_DOWN:   for (int v : kHy2Down) c.push_back(v ? trf(F_MBPS, v) : std::wstring(tr(C_AUTO))); break;
        case SET_HY2_HOP:    for (int v : kHop) c.push_back(trf(F_SECONDS, v)); break;
        case SET_TUN_STACK:  c = { L"mixed", L"system", L"gvisor" }; break;
        case SET_TUN_MTU:    for (int v : kMtu) c.push_back(v ? std::to_wstring(v) : std::wstring(tr(C_AUTO))); break;
        case SET_LANG:       c = { L"English", L"\u0420\u0443\u0441\u0441\u043A\u0438\u0439" }; break;
        case SET_THEME:      c = { tr(L_THEME_SYSTEM), tr(L_THEME_LIGHT), tr(L_THEME_DARK) }; break;
        case SET_LOGLEVEL:   c = { tr(C_LOG_WARN), tr(C_LOG_INFO), tr(C_LOG_DEBUG) }; break;
    }
    return c;
}

static void reconnect();
static void openLogFile();
static void closeLogFile();
static void updateTray();
static void drawButton(const Button& b);
static void drawItems(const std::vector<Item>& items);

static void setSetting(int id, int v) {
    if (getSetting(id) == v) return;
    bool net = false;   // affects the core config: reconnect
    switch (id) {
        case SET_CONNECT_START: g.connectOnStart = v != 0; regSet(L"ConnectOnStart", v); break;
        case SET_PREFER_HY2:    g.preferHy2 = v != 0; regSet(L"PreferHy2", v); break;
        case SET_AUTOSTART: {
            std::wstring err;
            HCURSOR old = SetCursor(LoadCursor(nullptr, IDC_WAIT));
            bool ok = plat::setAutostart(v != 0, err);
            SetCursor(old);
            if (ok) { g.autostart = v != 0; regSet(L"Autostart", v); }
            else showToast(trf(F_AUTOSTART_ERR, err.c_str()), true);
            break;
        }
        case SET_CLOSE_TRAY: g.closeToTray = v != 0; regSet(L"CloseToTray", v); break;
        case SET_AUTOUPD:    g.autoUpdate = v != 0; regSet(L"AutoUpdate", v); break;
        case SET_DNS_REMOTE: g.dnsRemote = v; regSet(L"DnsRemote", v); net = true; break;
        case SET_DNS_DIRECT: g.dnsDirect = v; regSet(L"DnsDirect", v); net = true; break;
        case SET_FAKEIP:     g.fakeip = v != 0; regSet(L"FakeIP", v); net = true; break;
        case SET_IPV6:       g.ipv6 = v != 0; regSet(L"IPv6", v); net = true; break;
        case SET_LEAK:       g.leakProtect = v != 0; regSet(L"LeakProtect", v); net = true; break;
        case SET_ADS:        g.blockAds = v != 0; regSet(L"BlockAds", v); net = true; break;
        case SET_FRAGMENT:   g.fragment = v; regSet(L"Fragment", v); net = true; break;
        case SET_MUX:        g.mux = v != 0; regSet(L"Mux", v); net = true; break;
        case SET_HY2_UP:     g.hy2Up = v; regSet(L"Hy2Up", v); net = true; break;
        case SET_HY2_DOWN:   g.hy2Down = v; regSet(L"Hy2Down", v); net = true; break;
        case SET_HY2_HOP:    g.hy2Hop = v; regSet(L"Hy2Hop", v); net = true; break;
        case SET_TUN_STACK:  g.stack = v; regSet(L"TunStack", v); net = true; break;
        case SET_TUN_MTU:    g.mtuIdx = v; regSet(L"TunMtu", v); net = true; break;
        case SET_LANG:       g.lang = v ? LANG_RU : LANG_EN; regSet(L"Language", (DWORD)g.lang); updateTray(); break;
        case SET_THEME:      g.themeMode = v; regSet(L"Theme", (DWORD)v); applyTheme(); break;
        case SET_LOGFILE:
            g.logToFile = v != 0; regSet(L"LogToFile", v);
            if (g.logToFile) openLogFile(); else closeLogFile();
            break;
        case SET_LOGLEVEL:   g.logLevel = v; regSet(L"LogLevel", v); net = true; break;
    }
    if (net) {
        g.busySetting = id;   // a spinner by this row while the core restarts
        reconnect();
    }
    redraw();
}

// --- subscriptions: display helpers ---------------------------------------------
static std::wstring unixToText(int64_t t, bool withTime) {
    FILETIME ft;
    ULONGLONG v = (ULONGLONG)(t + 11644473600LL) * 10000000ULL;
    ft.dwLowDateTime = (DWORD)v;
    ft.dwHighDateTime = (DWORD)(v >> 32);
    SYSTEMTIME st, lt;
    if (!FileTimeToSystemTime(&ft, &st) || !SystemTimeToTzSpecificLocalTime(nullptr, &st, &lt)) return L"";
    wchar_t d[64] = {}, tm[32] = {};
    GetDateFormatEx(LOCALE_NAME_USER_DEFAULT, DATE_SHORTDATE, &lt, nullptr, d, 64, nullptr);
    if (!withTime) return d;
    GetTimeFormatEx(LOCALE_NAME_USER_DEFAULT, TIME_NOSECONDS, &lt, nullptr, tm, 32);
    return std::wstring(d) + L" " + tm;
}

static void layoutSettingsPage() {
    g.pageRows.clear();
    g.pageItems.clear();
    g.pageList.clear();
    const float W = g.W;
    g.pageRect = D2D1::RectF(0, g.rowH, W, g.H);
    const float colW = std::min(W - 48.0f, 900.0f);
    const float x0 = (W - colW) / 2, x1 = x0 + colW;
    float y = g.rowH + 4 - g.pageScroll;

    addItem(g.pageItems, SI_TEXT, D2D1::RectF(x0, y, x1, y + 44), tr(S_PAGE_TITLE), g.fPage, T.textPri);
    y += 60;
    auto section = [&](int title) {
        y += 8;
        addItem(g.pageItems, SI_TEXT, D2D1::RectF(x0 + 2, y, x1, y + 24), tr(title), g.fStrong, T.textPri);
        y += 32;
    };
    auto card = [&](wchar_t icon, const std::wstring& title, const std::wstring& desc) -> D2D1_RECT_F {
        D2D1_RECT_F r = D2D1::RectF(x0, y, x1, y + 68);
        g.pageRows.push_back({ r, icon, title, desc });
        y += 72;
        return r;
    };
    auto toggle = [&](int id, wchar_t icon, int title, int desc) {
        D2D1_RECT_F r = card(icon, tr(title), tr(desc));
        float cy = (r.top + r.bottom) / 2;
        Button& b = pushButton(D2D1::RectF(r.right - 140, cy - 16, r.right - 10, cy + 16), BID_SET_TOGGLE, GRP_PAGE);
        b.index = id; b.active = getSetting(id) != 0;
    };
    auto combo = [&](int id, wchar_t icon, int title, int desc) {
        D2D1_RECT_F r = card(icon, tr(title), tr(desc));
        float cy = (r.top + r.bottom) / 2;
        std::vector<std::wstring> c = choices(id);
        float w = 0;
        for (auto& s : c) w = std::max(w, measureText(g.fText, s));
        w = std::min(320.0f, std::max(150.0f, w + 56));
        Button& b = pushButton(D2D1::RectF(r.right - 16 - w, cy - 16, r.right - 16, cy + 16), BID_SET_COMBO, GRP_PAGE);
        int v = getSetting(id);
        b.index = id; b.text = (v >= 0 && v < (int)c.size()) ? c[v] : L"";
        b.active = g.menu == MENU_SETTING && g.menuSetting == id;
    };
    auto action = [&](int act, wchar_t icon, const std::wstring& title, const std::wstring& desc, const std::wstring& label) {
        D2D1_RECT_F r = card(icon, title, desc);
        float cy = (r.top + r.bottom) / 2;
        float w = measureText(g.fText, label) + 36;
        Button& b = pushButton(D2D1::RectF(r.right - 16 - w, cy - 16, r.right - 16, cy + 16), BID_SET_ACTION, GRP_PAGE);
        b.index = act; b.text = label; b.filled = true;
        b.enabled = !(act == SA_CHECKUPD && core::updating());
    };

    section(SEC_CONNECTION);
    toggle(SET_CONNECT_START, 0xE768, S_CONNECT_START, D_CONNECT_START);
    toggle(SET_AUTOSTART, 0xE770, S_AUTOSTART, D_AUTOSTART);
    toggle(SET_CLOSE_TRAY, 0xE73F, S_CLOSE_TRAY, D_CLOSE_TRAY);
    toggle(SET_AUTOUPD, 0xE895, S_AUTO_UPDATE, D_AUTO_UPDATE);
    toggle(SET_PREFER_HY2, 0xE945, S_PREFER_HY2, D_PREFER_HY2);
    card(0xE968, tr(S_LOCAL_PROXY), trf(F_LOCAL_PROXY2, kSocksPort, kSocksPort + 1));

    section(SEC_DNS);
    combo(SET_DNS_REMOTE, 0xE774, S_DNS_REMOTE, D_DNS_REMOTE);
    combo(SET_DNS_DIRECT, 0xE968, S_DNS_DIRECT, D_DNS_DIRECT);
    toggle(SET_FAKEIP, 0xE71C, S_FAKEIP, D_FAKEIP);
    toggle(SET_IPV6, 0xE839, S_IPV6, D_IPV6);
    toggle(SET_LEAK, 0xEA18, S_LEAK, D_LEAK);
    toggle(SET_ADS, 0xE711, S_ADS, D_ADS);

    section(SEC_BYPASS);
    combo(SET_FRAGMENT, 0xE8C6, S_FRAGMENT, D_FRAGMENT);
    toggle(SET_MUX, 0xE8B1, S_MUX, D_MUX);
    combo(SET_HY2_UP, 0xE898, S_HY2_UP, D_HY2_UP);
    combo(SET_HY2_DOWN, 0xE896, S_HY2_DOWN, D_HY2_DOWN);
    combo(SET_HY2_HOP, 0xE8EE, S_HY2_HOP, D_HY2_HOP);

    section(SEC_TUN);
    combo(SET_TUN_STACK, 0xE713, S_TUN_STACK, D_TUN_STACK);
    combo(SET_TUN_MTU, 0xE9D9, S_TUN_MTU, D_TUN_MTU);

    section(SEC_APP);
    combo(SET_LANG, 0xE8D2, S_LANGUAGE, D_LANGUAGE);
    combo(SET_THEME, 0xE790, S_THEME, D_THEME);

    section(SEC_LOG);
    toggle(SET_LOGFILE, 0xE8A5, S_LOG_FILE, D_LOG_FILE);
    combo(SET_LOGLEVEL, 0xE9D9, S_LOG_LEVEL, D_LOG_LEVEL);
    action(SA_REPORT, 0xE7BA, tr(S_REPORT), tr(D_REPORT), tr(L_SAVE));
    action(SA_LOGDIR, 0xE838, tr(S_LOG_DIR), L"", tr(L_OPEN));

    section(SEC_ABOUT);
    {
        std::wstring d = L"Xray " + (g.xrayVer.empty() ? std::wstring(tr(S_NOT_INSTALLED)) : plat::fromUtf8(g.xrayVer)) +
                         L"   \u00B7   sing-box " + (g.sbVer.empty() ? std::wstring(tr(S_NOT_INSTALLED)) : plat::fromUtf8(g.sbVer));
        if (!g.rulesDate.empty()) d += L"   \u00B7   " + trf(F_RULES_INFO, g.rulesDate.c_str());
        action(SA_CHECKUPD, 0xE946, trf(F_ABOUT_TITLE, NINERAY_VERSION), d, tr(L_CHECK_UPD));
    }
    y += 24;
    g.pageContentH = y + g.pageScroll - g.rowH;
}

// --- rules editor page -------------------------------------------------------------
struct Cat { const wchar_t* name; int nameId; const char* lines; };
static const Cat kCats[] = {
    { L"YouTube", 0, "geosite:youtube" },        { L"Telegram", 0, "geosite:telegram\ngeoip:telegram" },
    { L"Discord", 0, "geosite:discord" },        { L"Instagram", 0, "geosite:instagram" },
    { L"Facebook", 0, "geosite:facebook" },      { L"X (Twitter)", 0, "geosite:twitter" },
    { L"TikTok", 0, "geosite:tiktok" },          { L"WhatsApp", 0, "geosite:whatsapp" },
    { L"ChatGPT (OpenAI)", 0, "geosite:openai" }, { L"Claude (Anthropic)", 0, "geosite:anthropic" },
    { L"Google", 0, "geosite:google" },          { L"Netflix", 0, "geosite:netflix" },
    { L"Spotify", 0, "geosite:spotify" },        { nullptr, C_CAT_RU, "geosite:category-ru" },
    { nullptr, C_CAT_ADS, "geosite:category-ads-all" },
};
static const int kSecTitle[rules::ACT_COUNT] = { SEC_R_PROXY, SEC_R_DIRECT, SEC_R_BLOCK };
enum { ROW_APPS = 3, ROW_OTHER = 4, ROW_MUL = 100000 };   // BID_RULE_DEL index = kind * ROW_MUL + i

static std::wstring fieldText(int id) {
    return (g.editTarget == EDIT_FIELD && g.editIndex == id) ? g.editBuf : g.fieldBuf[id];
}

static std::wstring lowerW(std::wstring s) {
    if (!s.empty()) CharLowerBuffW(&s[0], (DWORD)s.size());
    return s;
}

static bool appInDoc(const std::wstring& name) {
    std::wstring n = lowerW(name);
    for (auto& a : g.doc.apps) if (lowerW(plat::fromUtf8(a)) == n) return true;
    return false;
}

// Shared page frame: column, title. Returns the content column and the next y.
static void pageBegin(float& x0, float& x1, float& y) {
    g.pageRows.clear();
    g.pageItems.clear();
    g.pageList.clear();
    g.pageRect = D2D1::RectF(0, g.rowH, g.W, g.H);
    const float colW = std::min(g.W - 48.0f, 900.0f);
    x0 = (g.W - colW) / 2;
    x1 = x0 + colW;
    y = g.rowH + 4 - g.pageScroll;
}

static void pageNote(float x0, float x1, float& y, const std::wstring& t, bool warn, float h = 22) {
    ListRow n;
    n.r = D2D1::RectF(x0 + 2, y, x1, y + h);
    n.text = t; n.note = true; n.bad = warn;
    g.pageList.push_back(n);
    y += h + 6;
}

static const float kRulesBarH = 60;

static void layoutRulesPage() {
    float x0, x1, y;
    pageBegin(x0, x1, y);
    g.pageRect.bottom = g.H - kRulesBarH;   // Save / Cancel bar below the page
    {
        float by = g.H - kRulesBarH + 13, bx = x1;
        float w = std::max(110.0f, measureText(g.fText, tr(L_SAVE)) + 40);
        Button& s = pushButton(D2D1::RectF(bx - w, by, bx, by + 34), BID_RULES_SAVE);
        s.text = tr(L_SAVE); s.filled = true; s.accentFill = true; s.enabled = g.docDirty;
        bx -= w + 8;
        w = std::max(110.0f, measureText(g.fText, tr(L_CANCEL)) + 40);
        Button& c = pushButton(D2D1::RectF(bx - w, by, bx, by + 34), BID_RULES_CANCEL);
        c.text = tr(L_CANCEL); c.filled = true;
    }
    addItem(g.pageItems, SI_TEXT, D2D1::RectF(x0, y, x1, y + 44), trf(F_RULES_TITLE, g.docName.c_str()), g.fPage, T.textPri);
    y += 46;
    pageNote(x0, x1, y, tr(R_SUB), false, 20);
    y += 4;

    auto section = [&](const std::wstring& t) {
        y += 8;
        addItem(g.pageItems, SI_TEXT, D2D1::RectF(x0 + 2, y, x1, y + 24), t, g.fStrong, T.textPri);
        y += 32;
    };
    auto card = [&](wchar_t icon, const std::wstring& title, const std::wstring& desc) -> D2D1_RECT_F {
        D2D1_RECT_F r = D2D1::RectF(x0, y, x1, y + 68);
        g.pageRows.push_back({ r, icon, title, desc });
        y += 72;
        return r;
    };
    auto combo = [&](int which, wchar_t icon, const std::wstring& title, const std::wstring& desc,
                     const std::vector<std::wstring>& c, int v) {
        D2D1_RECT_F r = card(icon, title, desc);
        float cy = (r.top + r.bottom) / 2, w = 0;
        for (auto& s : c) w = std::max(w, measureText(g.fText, s));
        w = std::min(320.0f, std::max(150.0f, w + 56));
        Button& b = pushButton(D2D1::RectF(r.right - 16 - w, cy - 16, r.right - 16, cy + 16), BID_RULE_COMBO, GRP_PAGE);
        b.index = which; b.text = (v >= 0 && v < (int)c.size()) ? c[v] : L"";
        b.active = g.menu == MENU_RULE && g.menuSetting == which;
    };
    auto row = [&](const std::wstring& text, wchar_t icon, bool mono, bool bad, int code) {
        ListRow lr;
        lr.r = D2D1::RectF(x0, y, x1, y + 40);
        lr.text = text; lr.icon = icon; lr.mono = mono; lr.bad = bad;
        g.pageList.push_back(lr);
        Button& d = pushButton(D2D1::RectF(x1 - 44, y + 4, x1 - 8, y + 36), BID_RULE_DEL, GRP_PAGE);
        d.index = code; d.icon = glyph::Delete; d.dim = true; d.tip = tr(T_REMOVE);
        y += 44;
    };
    auto field = [&](int fid, int placeholder, bool withCat) {
        float right = x1;
        if (withCat) {
            std::wstring t = std::wstring(tr(L_CATEGORY)) + L"  \u25BE";
            float w = measureText(g.fText, t) + 32;
            Button& c = pushButton(D2D1::RectF(right - w, y, right, y + 34), BID_RULE_CAT, GRP_PAGE);
            c.index = fid - FLD_PROXY; c.text = t; c.filled = true;
            right -= w + 8;
        }
        float aw = measureText(g.fText, tr(L_ADD)) + 36;
        Button& a = pushButton(D2D1::RectF(right - aw, y, right, y + 34), BID_RULE_ADD, GRP_PAGE);
        a.index = fid; a.text = tr(L_ADD); a.filled = true;
        right -= aw + 8;
        Button& f = pushButton(D2D1::RectF(x0, y, right, y + 34), BID_FIELD, GRP_PAGE);
        f.index = fid; f.text = tr(placeholder);
        y += 42;
    };

    section(tr(SEC_R_GENERAL));
    {
        std::vector<std::wstring> c;
        for (int i = 0; i < rules::BASE_COUNT; ++i) c.push_back(baseName(i));
        combo(0, 0xE81E, tr(S_R_BASE), tr(D_R_BASE), c, g.doc.base);
    }

    section(tr(SEC_R_APPS));
    {
        int md = g.doc.appMode;
        int d = md == rules::APPS_EXCEPT ? D_APPS_EXCEPT : md == rules::APPS_ONLY ? D_APPS_ONLY : D_APPS_ALL;
        combo(1, 0xECAA, tr(S_R_APPMODE), tr(d), { tr(C_APPS_ALL), tr(C_APPS_EXCEPT), tr(C_APPS_ONLY) }, md);
        if (md != rules::APPS_ALL) {
            if (!g.tun) pageNote(x0, x1, y, tr(W_APPS_TUN), true);
            if (g.doc.apps.empty())
                pageNote(x0, x1, y, md == rules::APPS_ONLY ? tr(W_APPS_EMPTY) : tr(S_APPS_EMPTY), md == rules::APPS_ONLY);
            for (size_t i = 0; i < g.doc.apps.size(); ++i)
                row(plat::fromUtf8(g.doc.apps[i]), 0xECAA, false, false, ROW_APPS * ROW_MUL + (int)i);
            field(FLD_APP, P_APP, false);
            float bx = x0;
            for (int k = 0; k < 2; ++k) {
                std::wstring t = tr(k == 0 ? L_RUNNING : L_BROWSE);
                float w = measureText(g.fText, t) + 36;
                Button& b = pushButton(D2D1::RectF(bx, y, bx + w, y + 34), k == 0 ? BID_APPS_RUNNING : BID_APPS_BROWSE, GRP_PAGE);
                b.text = t; b.filled = true;
                bx += w + 8;
            }
            y += 42;
        }
    }

    for (int s = 0; s < rules::ACT_COUNT; ++s) {
        const auto& lines = g.doc.lines[s];
        std::wstring t = tr(kSecTitle[s]);
        if (!lines.empty()) t += L"  " + std::to_wstring(lines.size());
        section(t);
        if (lines.empty()) pageNote(x0, x1, y, tr(S_RULES_EMPTY), false);
        for (size_t i = 0; i < lines.size(); ++i)
            row(plat::fromUtf8(lines[i]), 0, true, !rules::validRule(lines[i]), s * ROW_MUL + (int)i);
        field(FLD_PROXY + s, P_RULE, true);
        if (s == 0) pageNote(x0, x1, y, tr(H_RULE), false, 36);
    }
    if (!g.doc.other.empty()) {
        section(tr(S_R_OTHER));
        for (size_t i = 0; i < g.doc.other.size(); ++i)
            row(plat::fromUtf8(g.doc.other[i]), 0, true, false, ROW_OTHER * ROW_MUL + (int)i);
    }

    section(tr(SEC_R_MORE));
    {
        D2D1_RECT_F r = card(0xE70F, tr(S_R_TEXT), tr(D_R_TEXT));
        float cy = (r.top + r.bottom) / 2, w = measureText(g.fText, tr(L_OPEN)) + 36;
        Button& b = pushButton(D2D1::RectF(r.right - 16 - w, cy - 16, r.right - 16, cy + 16), BID_RULES_TEXT, GRP_PAGE);
        b.text = tr(L_OPEN); b.filled = true;
    }
    y += 24;
    g.pageContentH = y + g.pageScroll - g.rowH + kRulesBarH;
}

static void layoutPickerPage() {
    float x0, x1, y;
    pageBegin(x0, x1, y);
    addItem(g.pageItems, SI_TEXT, D2D1::RectF(x0, y, x1, y + 44), tr(S_PICK_TITLE), g.fPage, T.textPri);
    y += 46;
    pageNote(x0, x1, y, tr(D_PICK), false, 36);
    y += 4;
    float rw = measureText(g.fText, tr(L_REFRESH)) + 36;
    Button& rf = pushButton(D2D1::RectF(x1 - rw, y, x1, y + 34), BID_PICK_REFRESH, GRP_PAGE);
    rf.text = tr(L_REFRESH); rf.filled = true; rf.tip = L"F5";
    Button& f = pushButton(D2D1::RectF(x0, y, x1 - rw - 8, y + 34), BID_FIELD, GRP_PAGE);
    f.index = FLD_FILTER; f.text = tr(P_FILTER);
    y += 46;
    std::wstring flt = lowerW(fieldText(FLD_FILTER));
    while (!flt.empty() && flt.back() == L' ') flt.pop_back();
    int shown = 0;
    for (size_t i = 0; i < g.procs.size(); ++i) {
        const ProcInfo& p = g.procs[i];
        if (!flt.empty() && lowerW(p.name).find(flt) == std::wstring::npos && lowerW(p.desc).find(flt) == std::wstring::npos)
            continue;
        Button& b = pushButton(D2D1::RectF(x0, y, x1, y + 52), BID_PROC, GRP_PAGE);
        b.index = (int)i; b.active = appInDoc(p.name); b.tip = p.path;
        y += 56;
        ++shown;
    }
    if (!shown) pageNote(x0, x1, y, tr(S_PICK_EMPTY), false);
    y += 24;
    g.pageContentH = y + g.pageScroll - g.rowH;
}

static void layoutPage() {
    void (*fn)() = g.appsOpen ? layoutPickerPage : g.rulesOpen ? layoutRulesPage : layoutSettingsPage;
    fn();
    float maxScroll = std::max(0.0f, g.pageContentH - (g.H - g.rowH));
    float s = std::max(0.0f, std::min(g.pageScroll, maxScroll));
    if (s != g.pageScroll) {
        g.pageScroll = s;
        g.buttons.erase(std::remove_if(g.buttons.begin(), g.buttons.end(),
                        [](const Button& b) { return b.group == GRP_PAGE; }), g.buttons.end());
        fn();
    }
}

static void drawToggle(const D2D1_RECT_F& r, bool on, bool hot, bool pressed, bool showLabel) {
    float cy = (r.top + r.bottom) / 2;
    D2D1_RECT_F tr_ = D2D1::RectF(r.right - 6 - 40, cy - 10, r.right - 6, cy + 10);
    if (on) {
        D2D1_COLOR_F a = g.accent;
        if (hot) a = D2D1::ColorF(std::min(1.0f, a.r + 0.05f), std::min(1.0f, a.g + 0.05f), std::min(1.0f, a.b + 0.05f));
        fillRound(tr_, 10, a);
    } else {
        fillRound(tr_, 10, ink(hot ? 0.06f : 0.03f));
        strokeRound(tr_, 10, ink(0.6f));
    }
    float kr = pressed ? 7.0f : hot ? 6.0f : 5.0f;
    float kx = on ? tr_.right - 10 : tr_.left + 10;
    g.brush->SetColor(on ? T.onAccent : ink(0.8f));
    g.rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(kx, cy), kr, kr), g.brush);
    if (showLabel)
        drawText(on ? tr(L_ON2) : tr(L_OFF2), D2D1::RectF(r.left, r.top, tr_.left - 12, r.bottom), g.fText, T.textPri,
                 DWRITE_TEXT_ALIGNMENT_TRAILING);
}

static void drawComboBox(const D2D1_RECT_F& c, const std::wstring& text, bool hot, bool pressed, bool open) {
    fillRound(c, 4, ink(pressed ? 0.03f : (hot || open) ? 0.0837f : 0.0605f));
    strokeRound(c, 4, ink(0.07f));
    drawText(text, D2D1::RectF(c.left + 12, c.top, c.right - 34, c.bottom), g.fTrim, T.textPri);
    drawGlyph(glyph::ChevronDown, D2D1::RectF(c.right - 30, c.top, c.right - 8, c.bottom), g.fIconSm, T.textSec);
}

static void paintEditField(const D2D1_RECT_F& r);

static void paintField(const Button& b) {
    if (g.editTarget == EDIT_FIELD && g.editIndex == b.index) { paintEditField(b.rect); return; }
    bool hot = b.key() == g.hotKey;
    const D2D1_RECT_F& r = b.rect;
    fillRound(r, 4, T.dark ? D2D1::ColorF(1, 1, 1, hot ? 0.08f : 0.06f) : D2D1::ColorF(1, 1, 1, hot ? 0.85f : 0.7f));
    strokeRound(r, 4, ink(0.10f));
    fillRect(D2D1::RectF(r.left + 1, r.bottom - 1, r.right - 1, r.bottom), ink(0.45f));
    const std::wstring& t = g.fieldBuf[b.index];
    drawText(t.empty() ? b.text : t, D2D1::RectF(r.left + 10, r.top, r.right - 10, r.bottom), g.fTrim, t.empty() ? T.textTer : T.textPri);
}

static void paintProcRow(const Button& b) {
    if (b.index < 0 || b.index >= (int)g.procs.size()) return;
    ProcInfo& p = g.procs[b.index];
    bool hot = b.key() == g.hotKey, pressed = hot && b.key() == g.pressedKey;
    const D2D1_RECT_F& r = b.rect;
    fillRound(r, 6, ink(pressed ? 0.03f : hot ? 0.075f : 0.05f));
    strokeRound(r, 6, b.active ? D2D1::ColorF(g.accent.r, g.accent.g, g.accent.b, 0.55f) : ink(0.07f));
    float cy = (r.top + r.bottom) / 2;
    if (!p.bmp && p.px.size() == 32 * 32)
        g.rt->CreateBitmap(D2D1::SizeU(32, 32), p.px.data(), 32 * 4,
                           D2D1::BitmapProperties(D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED)), &p.bmp);
    if (p.bmp) g.rt->DrawBitmap(p.bmp, D2D1::RectF(r.left + 14, cy - 12, r.left + 38, cy + 12), 1.0f, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
    else drawGlyph(0xECAA, D2D1::RectF(r.left + 10, r.top, r.left + 42, r.bottom), g.fIcon, T.textSec);
    std::wstring title = p.desc.empty() ? p.name : p.desc;
    std::wstring sub = p.desc.empty() ? p.path : p.name + L"   \u00B7   " + p.path;
    drawText(title, D2D1::RectF(r.left + 52, r.top + 7, r.right - 52, r.top + 28), g.fTrim, T.textPri);
    drawText(sub, D2D1::RectF(r.left + 52, r.top + 28, r.right - 52, r.top + 46), g.fSmallTrim, T.textTer);
    if (b.active) drawGlyph(glyph::Check, D2D1::RectF(r.right - 46, r.top, r.right - 12, r.bottom), g.fIcon, g.accent);
}


static void paintPage() {
    g.rt->PushAxisAlignedClip(g.pageRect, D2D1_ANTIALIAS_MODE_ALIASED);
    drawItems(g.pageItems);
    for (auto& lr : g.pageList) {
        if (lr.r.bottom < g.pageRect.top || lr.r.top > g.pageRect.bottom) continue;
        if (lr.note) { drawText(lr.text, lr.r, g.fSmallWrap, lr.bad ? T.error : T.textSec); continue; }
        fillRound(lr.r, 6, T.dark ? D2D1::ColorF(1, 1, 1, 0.045f) : D2D1::ColorF(1, 1, 1, 0.70f));
        strokeRound(lr.r, 6, ink(0.07f));
        float tx = lr.r.left + 14;
        if (lr.icon) {
            drawGlyph(lr.icon, D2D1::RectF(lr.r.left + 6, lr.r.top, lr.r.left + 40, lr.r.bottom), g.fIconSm, T.textSec);
            tx = lr.r.left + 44;
        }
        drawText(lr.text, D2D1::RectF(tx, lr.r.top, lr.r.right - 52, lr.r.bottom), lr.mono ? g.fMono : g.fTrim,
                 lr.bad ? T.error : T.textPri);
    }
    for (auto& row : g.pageRows) {
        if (row.r.bottom < g.pageRect.top || row.r.top > g.pageRect.bottom) continue;
        fillRound(row.r, 6, T.dark ? D2D1::ColorF(1, 1, 1, 0.045f) : D2D1::ColorF(1, 1, 1, 0.70f));
        strokeRound(row.r, 6, ink(0.07f));
        drawGlyph(row.icon, D2D1::RectF(row.r.left + 12, row.r.top, row.r.left + 52, row.r.bottom), g.fIcon, T.textPri);
        float tx = row.r.left + 64, tr_ = row.r.right - 180;
        for (auto& b : g.buttons)
            if (b.group == GRP_PAGE && b.rect.top >= row.r.top && b.rect.bottom <= row.r.bottom) tr_ = std::min(tr_, b.rect.left - 16);
        if (row.desc.empty()) {
            drawText(row.title, D2D1::RectF(tx, row.r.top, tr_, row.r.bottom), g.fTrim, T.textPri);
        } else {
            drawText(row.title, D2D1::RectF(tx, row.r.top + 13, tr_, row.r.top + 34), g.fTrim, T.textPri);
            drawText(row.desc, D2D1::RectF(tx, row.r.top + 34, tr_, row.r.top + 54), g.fSmallTrim, T.textSec);
        }
    }
    for (auto& b : g.buttons) {
        if (b.group != GRP_PAGE) continue;
        bool hot = b.key() == g.hotKey && b.enabled;
        bool pressed = hot && b.key() == g.pressedKey;
        if (g.busySetting >= 0 && isBusy() && (b.id == BID_SET_TOGGLE || b.id == BID_SET_COMBO) && b.index == g.busySetting)
            paintSpinner(D2D1::Point2F(b.rect.left - 18, (b.rect.top + b.rect.bottom) / 2), 8, 2.0f, g.accent);
        if (b.id == BID_SET_TOGGLE) drawToggle(b.rect, b.active, hot, pressed, true);
        else if (b.id == BID_SET_COMBO || b.id == BID_RULE_COMBO) drawComboBox(b.rect, b.text, hot, pressed, b.active);
        else if (b.id == BID_FIELD) paintField(b);
        else if (b.id == BID_PROC) paintProcRow(b);
        else drawButton(b);
    }
    g.rt->PopAxisAlignedClip();
    if (g.rulesOpen && !g.appsOpen) {   // Save / Cancel bar
        fillRect(D2D1::RectF(0, g.pageRect.bottom, g.W, g.pageRect.bottom + 1), ink(0.08f));
        for (auto& b : g.buttons) if (b.id == BID_RULES_SAVE || b.id == BID_RULES_CANCEL) drawButton(b);
        if (g.docDirty)
            for (auto& b : g.buttons)
                if (b.id == BID_RULES_CANCEL)
                    drawText(tr(M_UNSAVED), D2D1::RectF(24, b.rect.top, b.rect.left - 16, b.rect.bottom), g.fSmallTrim, T.textSec);
    }

    float viewH = g.pageRect.bottom - g.pageRect.top;
    if (g.pageContentH > viewH + 1) {
        float thumbH = std::max(32.0f, viewH * viewH / g.pageContentH);
        float ty = g.pageRect.top + (viewH - thumbH) * (g.pageScroll / (g.pageContentH - viewH));
        fillRound(D2D1::RectF(g.W - 7, ty, g.W - 4, ty + thumbH), 1.5f, ink(0.35f));
    }
}

static void layoutMenu() {
    if (g.menu == MENU_NONE || g.menuItems.empty()) { g.menuRect = D2D1::RectF(0, 0, 0, 0); return; }
    const float itemH = g.menu == MENU_CAT ? 30.0f : 34.0f, sepH = 9, pad = 4;
    float tw = 0;
    for (auto& it : g.menuItems) if (!it.sep) tw = std::max(tw, measureText(g.fText, it.text));
    const D2D1_RECT_F& a = g.menuAnchor;
    bool anchorWide = g.menu == MENU_ROUTES || g.menu == MENU_SETTING || g.menu == MENU_RULE;
    float w = std::max(std::max(200.0f, anchorWide ? a.right - a.left : 0.0f), std::min(tw + 64, 440.0f));
    float h = pad * 2;
    for (auto& it : g.menuItems) h += it.sep ? sepH : itemH;
    float left = g.menu == MENU_ROUTES ? a.left : a.right - w;   // settings combos/actions: right-aligned
    float top = a.bottom + 4;
    if (top + h > g.H - 4 && a.top - 4 - h >= 4) top = a.top - 4 - h;   // no room below: open upwards
    left = std::max(8.0f, std::min(left, g.W - w - 8));
    top = std::max(4.0f, std::min(top, g.H - h - 4));
    g.menuRect = D2D1::RectF(left, top, left + w, top + h);
    float y = top + pad;
    for (size_t i = 0; i < g.menuItems.size(); ++i) {
        auto& it = g.menuItems[i];
        if (it.sep) { y += sepH; continue; }
        Button& b = pushButton(D2D1::RectF(left + pad, y, left + w - pad, y + itemH), BID_MENU_ITEM, GRP_MENU);
        b.index = (int)i; b.text = it.text; b.active = it.check; b.enabled = it.enabled;
        y += itemH;
    }
}

// The server list: servers added by hand first ("Saved"), then one group per subscription.
// Without subscriptions there are no group headers at all.
static std::vector<ListEntry> listEntries() {
    std::vector<ListEntry> e;
    auto subOf = [](const Profile& p) -> int {
        if (p.sub.empty()) return -1;
        for (size_t s = 0; s < g.subs.size(); ++s) if (g.subs[s].id == p.sub) return (int)s;
        return -1;
    };
    std::vector<int> manual;
    for (size_t i = 0; i < g.profiles.size(); ++i) if (subOf(g.profiles[i]) < 0) manual.push_back((int)i);
    if (!g.subs.empty() && !manual.empty()) e.push_back({ true, -1, -1 });
    for (int i : manual) e.push_back({ false, -1, i });
    for (size_t s = 0; s < g.subs.size(); ++s) {
        e.push_back({ true, (int)s, -1 });
        if (g.subs[s].collapsed) continue;
        for (size_t i = 0; i < g.profiles.size(); ++i)
            if (g.profiles[i].sub == g.subs[s].id) e.push_back({ false, (int)s, (int)i });
    }
    return e;
}

static int subServerCount(const Sub& s) {
    int n = 0;
    for (auto& p : g.profiles) if (p.sub == s.id) ++n;
    return n;
}

static void layout() {
    g.buttons.clear(); g.segs.clear();
    RECT rc; GetClientRect(g.hwnd, &rc);
    g.W = toDip(rc.right - rc.left);
    g.H = toDip(rc.bottom - rc.top);
    const float W = g.W, H = g.H;
    g.rowH = g.customFrame ? 48.0f : 40.0f;
    g.barH = pageOpen() ? ((g.rulesOpen && !g.appsOpen) ? kRulesBarH : 0.0f) : 44.0f;
    s_bh = 32;

    // --- caption buttons ---------------------------------------------------------
    float capW = 0;
    if (g.customFrame) {
        const float cw = 46;
        capW = cw * 3;
        g.capRect[2] = D2D1::RectF(W - cw, 0, W, g.rowH);
        g.capRect[1] = D2D1::RectF(W - cw * 2, 0, W - cw, g.rowH);
        g.capRect[0] = D2D1::RectF(W - cw * 3, 0, W - cw * 2, g.rowH);
    }

    // --- top bar -------------------------------------------------------------------
    float y = (g.rowH - s_bh) / 2;
    float xr = W - capW - 8;
    if (pageOpen()) {
        Button& back = pushButton(D2D1::RectF(6, y, 6 + iconW(), y + s_bh), BID_BACK);
        back.icon = glyph::Back; back.tip = tr(T_BACK);
        layoutPage();
        layoutMenu();
        return;
    }
    addIconR(xr, y, BID_SETTINGS, glyph::Gear, tr(T_SETTINGS), false);

    // --- content column -------------------------------------------------------------
    const float colW = std::min(W - 32.0f, 560.0f);
    const float x0 = (W - colW) / 2, x1 = x0 + colW;
    float top = g.rowH + 6;
    float bottom = H - g.barH - 8;

    // connection card
    const float cardH = 196;
    g.card = D2D1::RectF(x0, top, x1, top + cardH);
    float cx = (x0 + x1) / 2;
    g.powerR = 42;
    g.powerC = D2D1::Point2F(cx, top + 72);
    {
        Button& p = pushButton(D2D1::RectF(cx - g.powerR, g.powerC.y - g.powerR, cx + g.powerR, g.powerC.y + g.powerR),
                               BID_POWER, GRP_MAIN);
        bool on = g.conn == CS_ON || g.conn == CS_CONNECTING || g.conn == CS_RECONNECTING || g.conn == CS_PREPARING;
        p.tip = on ? tr(T_POWER_OFF) : tr(T_POWER_ON);
        p.enabled = g.conn != CS_STOPPING;
        // TUN switch in the card's corner (off = system proxy mode)
        Button& t = pushButton(D2D1::RectF(x1 - 96, top + 8, x1 - 8, top + 40), BID_TUN, GRP_MAIN);
        t.active = g.tun;
        t.tip = g.tun ? std::wstring(tr(T_TUN_ON)) : trf(T_TUN_OFF, kSocksPort + 1);
    }
    y = top + cardH + 18;

    // routing: dropdown with the presets and the user's lists, plus an actions button
    g.routeLabelY = y;
    y += 30;
    {
        const float ch = 36;
        g.routeCombo = D2D1::RectF(x0, y, x1 - 44, y + ch);
        Button& c = pushButton(g.routeCombo, BID_ROUTE, GRP_MAIN);
        int b = builtinSel();
        if (b == 0) c.tip = tr(T_MODE_BLOCKED);
        else if (b == 1) c.tip = tr(T_MODE_EXRU);
        else if (b == 2) c.tip = tr(T_MODE_ALL);
        else c.tip = trf(F_ROUTE_TIP, baseName(g.listBase), g.listRules);
        if (g.editTarget == EDIT_ROUTE && g.editIndex >= 0) c.tip.clear();
        Button& m = pushButton(D2D1::RectF(x1 - 38, y, x1, y + ch), BID_ROUTE_MORE, GRP_MAIN);
        m.icon = glyph::More; m.tip = tr(T_ROUTE_MORE); m.active = g.menu == MENU_ROUTE_ACT;
        y += ch + 20;
    }

    // servers / log header
    if (g.logOn) {
        addPill(x1, y - 3, BID_LOG_CLOSE, glyph::Cancel, tr(L_CLOSE), tr(T_LOG));
    } else {
        Button& paste = addPill(x1, y - 3, BID_PASTE, glyph::Paste, tr(L_PASTE), tr(T_PASTE));
        float px = paste.rect.left - 6;
        if (!g.profiles.empty()) {
            Button& t = addPill(px, y - 3, BID_TEST_ALL, kGlyphTest, tr(L_TEST), tr(T_TEST));
            t.active = g.menu == MENU_TEST_ALL;
        }
    }
    y += 30;
    g.listRect = D2D1::RectF(x0, y, x1, std::max(y + 40, bottom));

    // server rows, grouped
    g.listHeaders.clear();
    if (!g.logOn) {
        const float rowHt = 58, headHt = 36, gap = 4;
        std::vector<ListEntry> entries = listEntries();
        g.listContentH = 0;
        for (auto& e : entries) g.listContentH += (e.header ? headHt : rowHt) + gap;
        float viewH = g.listRect.bottom - g.listRect.top;
        g.listScroll = std::max(0.0f, std::min(g.listScroll, std::max(0.0f, g.listContentH - viewH)));
        float ry = g.listRect.top - g.listScroll;
        for (auto& e : entries) {
            float h = e.header ? headHt : rowHt;
            float top = ry;
            ry += h + gap;
            if (top + h < g.listRect.top || top > g.listRect.bottom) continue;
            if (e.header) {
                D2D1_RECT_F r = D2D1::RectF(x0, top, x1, top + h);
                g.listHeaders.push_back({ r, e.sub });
                if (e.sub < 0) continue;   // "Saved": just a caption
                Button& hb = pushButton(r, BID_GROUP, GRP_LIST);
                hb.index = e.sub; hb.tip = tr(T_GROUP_TOGGLE);
                if (g.editTarget == EDIT_SUB && g.editIndex == e.sub) { hb.tip.clear(); continue; }
                float bx = x1 - 6, by = top + (h - 30) / 2;
                if (g.confirmSub == e.sub) {
                    float w = measureText(g.fSmall, tr(L_SUB_DELETE_Q)) + 28;
                    Button& d = pushButton(D2D1::RectF(bx - w, by + 1, bx, by + 29), BID_SUB_DEL, GRP_LIST);
                    d.index = e.sub; d.text = tr(L_SUB_DELETE_Q); d.danger = true; d.tip = tr(T_SUB_DELETE);
                    bx -= w + 4;
                } else {
                    Button& d = pushButton(D2D1::RectF(bx - 34, by, bx, by + 30), BID_SUB_DEL, GRP_LIST);
                    d.index = e.sub; d.icon = glyph::Delete; d.dim = true; d.tip = tr(T_SUB_DELETE);
                    bx -= 36;
                }
                Button& rn = pushButton(D2D1::RectF(bx - 34, by, bx, by + 30), BID_SUB_RENAME, GRP_LIST);
                rn.index = e.sub; rn.icon = glyph::Rename; rn.dim = true; rn.tip = tr(T_SUB_RENAME);
                bx -= 36;
                Button& u = pushButton(D2D1::RectF(bx - 34, by, bx, by + 30), BID_SUB_REFRESH, GRP_LIST);
                u.index = e.sub; u.icon = glyph::Sync; u.dim = true; u.tip = tr(T_SUB_REFRESH);
                u.enabled = !g.subs[e.sub].busy;
                continue;
            }
            const int i = e.prof;
            Button& row = pushButton(D2D1::RectF(x0, top, x1, top + rowHt), BID_PROFILE, GRP_LIST);
            row.index = i; row.active = i == g.activeProfile; row.tip = L"";
            if (g.editTarget == EDIT_PROFILE && i == g.editIndex) continue;
            float bx = x1 - 10, by = top + (rowHt - 32) / 2;
            if (g.confirmDel == i) {
                float w = measureText(g.fSmall, tr(L_DELETE_Q)) + 28;
                Button& d = pushButton(D2D1::RectF(bx - w, by + 2, bx, by + 30), BID_DELETE, GRP_LIST);
                d.index = i; d.text = tr(L_DELETE_Q); d.danger = true; d.tip = tr(T_DELETE);
                bx -= w + 4;
            } else {
                Button& d = pushButton(D2D1::RectF(bx - 36, by, bx, by + 32), BID_DELETE, GRP_LIST);
                d.index = i; d.icon = glyph::Delete; d.dim = true; d.tip = tr(T_DELETE);
                bx -= 38;
            }
            Button& rn = pushButton(D2D1::RectF(bx - 36, by, bx, by + 32), BID_RENAME, GRP_LIST);
            rn.index = i; rn.icon = glyph::Rename; rn.dim = true; rn.tip = tr(T_RENAME);
            bx -= 38;
            Button& t = pushButton(D2D1::RectF(bx - 36, by, bx, by + 32), BID_TEST, GRP_LIST);
            t.index = i; t.icon = kGlyphTest; t.dim = true; t.tip = tr(T_TEST_ONE);
            t.active = g.menu == MENU_TEST && g.menuSetting == i;
        }
    }

    // --- bottom bar -------------------------------------------------------------------
    float by = H - g.barH + (g.barH - s_bh) / 2;
    float br = W - 10;
    Button& up = addIconR(br, by, BID_UPDATE, glyph::Sync, tr(T_UPDATE), false, !core::updating());
    (void)up;
    addIconR(br, by, BID_LOG, glyph::Log, tr(T_LOG), g.logOn);
    g.infoText = D2D1::RectF(16, H - g.barH, std::max(16.0f, br - 12), H);

    // --- settings flyout (last: on top for hit testing) ---------------------------------
    layoutMenu();
}

// ---------------------------------------------------------------------------
// Painting
// ---------------------------------------------------------------------------
static void drawButton(const Button& b) {
    bool hot = (b.key() == g.hotKey) && b.enabled;
    bool pressed = (b.key() == g.pressedKey) && hot;
    const float rad = 4;

    if (b.danger) {
        D2D1_COLOR_F c = T.danger;
        c.a = pressed ? 0.8f : hot ? 0.92f : 1.0f;
        fillRound(b.rect, 4, c);
        drawText(b.text, b.rect, g.fSmall, D2D1::ColorF(0xFFFFFF), DWRITE_TEXT_ALIGNMENT_CENTER);
        return;
    }
    if (b.pill) {
        fillRound(b.rect, 14, ink(pressed ? 0.03f : hot ? 0.08f : 0.045f));
        strokeRound(b.rect, 14, ink(0.07f));
        D2D1_COLOR_F col = hot ? T.textPri : T.textSec;
        if (b.icon) {
            drawGlyph(b.icon, D2D1::RectF(b.rect.left + 8, b.rect.top, b.rect.left + 30, b.rect.bottom), g.fIconSm, col);
            drawText(b.text, D2D1::RectF(b.rect.left + 32, b.rect.top, b.rect.right - 10, b.rect.bottom), g.fSmall, col);
        } else {
            drawText(b.text, b.rect, g.fSmall, col, DWRITE_TEXT_ALIGNMENT_CENTER);
        }
        return;
    }
    if (b.filled && b.accentFill && b.enabled) {
        D2D1_COLOR_F a = g.accent;
        if (hot) a = D2D1::ColorF(std::min(1.0f, a.r + 0.06f), std::min(1.0f, a.g + 0.06f), std::min(1.0f, a.b + 0.06f));
        if (pressed) a.a = 0.85f;
        fillRound(b.rect, rad, a);
        drawText(b.text, b.rect, g.fText, T.onAccent, DWRITE_TEXT_ALIGNMENT_CENTER);
        return;
    }
    if (b.filled) {
        fillRound(b.rect, rad, ink(pressed ? 0.03f : hot ? 0.0837f : 0.0605f));
        strokeRound(b.rect, rad, ink(0.07f));
        drawText(b.text, b.rect, g.fText, b.enabled ? T.textPri : T.textDis, DWRITE_TEXT_ALIGNMENT_CENTER);
        return;
    }
    if (b.seg) {
        if (b.active)      fillRound(b.rect, rad, ink(0.0837f));
        else if (pressed)  fillRound(b.rect, rad, ink(0.03f));
        else if (hot)      fillRound(b.rect, rad, ink(0.0605f));
    } else {
        if (pressed)       fillRound(b.rect, rad, ink(0.0419f));
        else if (hot)      fillRound(b.rect, rad, ink(0.0605f));
        else if (b.active) fillRound(b.rect, rad, ink(0.0605f));
    }

    D2D1_COLOR_F col = T.textPri;
    if (!b.enabled) col = T.textDis;
    else if (b.active && !b.seg) col = g.accent;
    else if (b.seg && !b.active) col = T.textSec;
    else if (b.dim) col = hot ? T.textPri : T.textTer;
    if (pressed && b.enabled) col.a *= 0.8f;

    if (b.icon) drawGlyph(b.icon, b.rect, g.fIcon, col);
    else drawText(b.text, b.rect, g.fText, col, DWRITE_TEXT_ALIGNMENT_CENTER);

    if (b.seg && b.active) {
        float cx = (b.rect.left + b.rect.right) * 0.5f;
        fillRound(D2D1::RectF(cx - 8, b.rect.bottom - 3.5f, cx + 8, b.rect.bottom - 0.5f), 1.5f, g.accent);
    }
}


static void drawItems(const std::vector<Item>& items) {
    for (auto& it : items) {
        if (it.kind == SI_TEXT) drawText(it.text, it.r, it.f, it.col, it.align);
        else fillRect(it.r, ink(0.08f));
    }
}

static void paintCaptionButtons() {
    if (!g.customFrame) return;
    bool zoomed = IsZoomed(g.hwnd) != FALSE;
    const wchar_t glyphs[3] = { glyph::Min, zoomed ? glyph::Restore : glyph::Max, glyph::Close };
    const int codes[3] = { HTMINBUTTON, HTMAXBUTTON, HTCLOSE };
    for (int i = 0; i < 3; ++i) {
        bool hot = g.capHot == codes[i];
        bool pressed = hot && g.capPressed == codes[i];
        D2D1_COLOR_F fg = g.active ? T.textPri : T.textTer;
        if (i == 2 && (hot || pressed)) {
            D2D1_COLOR_F red = T.closeRed;
            if (pressed) red.a = 0.9f;
            fillRect(g.capRect[i], red);
            fg = D2D1::ColorF(0xFFFFFF);
        } else if (pressed) {
            fillRect(g.capRect[i], ink(0.0419f));
        } else if (hot) {
            fillRect(g.capRect[i], ink(0.0605f));
        }
        drawGlyph(glyphs[i], g.capRect[i], g.fIconSm, fg);
    }
}

static void paintTopBar() {
    for (auto& b : g.buttons) if (b.group == GRP_BAR && b.rect.bottom <= g.rowH + 1) drawButton(b);
    // app mark + title, left-aligned like Windows 11 apps
    D2D1_COLOR_F c = g.active ? T.textPri : T.textTer;
    float cy = g.rowH / 2;
    bool on = g.conn == CS_ON;
    float ox = pageOpen() ? 46.0f : 0.0f;   // room for the back button
    g.brush->SetColor(on ? g.accent : ink(0.35f));
    g.rt->FillEllipse(D2D1::Ellipse(D2D1::Point2F(22 + ox, cy), 5, 5), g.brush);
    drawText(L"NineRay", D2D1::RectF(36 + ox, 0, 200 + ox, g.rowH), g.fStrong, c);
    paintCaptionButtons();
}

static std::wstring uptimeString() {
    ULONGLONG s = (GetTickCount64() - g.connectedAt) / 1000;
    wchar_t b[32];
    swprintf_s(b, L"%02u:%02u:%02u", (unsigned)(s / 3600), (unsigned)(s / 60 % 60), (unsigned)(s % 60));
    return b;
}

static const Profile* activeProf() {
    return (g.activeProfile >= 0 && g.activeProfile < (int)g.profiles.size()) ? &g.profiles[g.activeProfile] : nullptr;
}

static void paintCard() {
    drawCard(g.card, 8, 0.6f);
    for (auto& b : g.buttons) {   // TUN switch
        if (b.id != BID_TUN) continue;
        bool hot = b.key() == g.hotKey, pressed = hot && b.key() == g.pressedKey;
        drawText(tr(S_TUN), D2D1::RectF(b.rect.left, b.rect.top, b.rect.right - 54, b.rect.bottom), g.fStrong,
                 b.active ? T.textPri : T.textTer, DWRITE_TEXT_ALIGNMENT_TRAILING);
        drawToggle(D2D1::RectF(b.rect.right - 52, b.rect.top, b.rect.right, b.rect.bottom), b.active, hot, pressed, false);
    }
    const Button* pb = nullptr;
    for (auto& b : g.buttons) if (b.id == BID_POWER) pb = &b;
    bool hot = pb && pb->key() == g.hotKey && pb->enabled;
    bool pressed = hot && pb->key() == g.pressedKey;
    D2D1_POINT_2F c = g.powerC;
    float r = g.powerR;
    bool on = g.conn == CS_ON;
    bool busy = isBusy();

    D2D1_ELLIPSE e = D2D1::Ellipse(c, r, r);
    if (on) {
        D2D1_COLOR_F a = g.accent;
        if (hot) a = D2D1::ColorF(std::min(1.0f, a.r + 0.06f), std::min(1.0f, a.g + 0.06f), std::min(1.0f, a.b + 0.06f));
        if (pressed) a.a = 0.85f;
        // soft halo
        g.brush->SetColor(D2D1::ColorF(g.accent.r, g.accent.g, g.accent.b, 0.16f));
        g.rt->FillEllipse(D2D1::Ellipse(c, r + 9, r + 9), g.brush);
        g.brush->SetColor(a);
        g.rt->FillEllipse(e, g.brush);
    } else {
        g.brush->SetColor(ink(pressed ? 0.04f : hot ? 0.09f : 0.06f));
        g.rt->FillEllipse(e, g.brush);
        g.brush->SetColor(ink(0.12f));
        g.rt->DrawEllipse(D2D1::Ellipse(c, r - 0.5f, r - 0.5f), g.brush, 1.0f);
    }
    D2D1_COLOR_F gc = on ? T.onAccent : (busy ? g.accent : (hot ? T.textPri : T.textSec));
    if (g.conn == CS_STOPPING) gc = T.textTer;
    drawGlyph(glyph::Power, D2D1::RectF(c.x - r, c.y - r, c.x + r, c.y + r), g.fBigIcon, gc);
    if (busy) paintSpinner(c, r + 6, 3.0f, g.accent);

    // status
    int st = S_OFF;
    switch (g.conn) {
        case CS_PREPARING:    st = S_PREPARING; break;
        case CS_CONNECTING:   st = S_CONNECTING; break;
        case CS_RECONNECTING: st = S_RECONNECTING; break;
        case CS_ON:           st = S_ON; break;
        case CS_STOPPING:     st = S_STOPPING; break;
        default:              st = g.lastError.empty() ? S_OFF : S_FAILED; break;
    }
    float ty = c.y + r + 16;
    const bool noTraffic = g.conn == CS_ON && g.checkFail;
    drawText(noTraffic ? tr(S_NO_TRAFFIC) : tr(st), D2D1::RectF(g.card.left + 16, ty, g.card.right - 16, ty + 26), g.fHead,
             ((g.conn == CS_OFF && !g.lastError.empty()) || noTraffic) ? T.error : T.textPri, DWRITE_TEXT_ALIGNMENT_CENTER);
    ty += 28;
    std::wstring sub;
    D2D1_COLOR_F subCol = T.textSec;
    const Profile* p = activeProf();
    if (noTraffic) {
        sub = (p ? p->name + L"   \u00B7   " : L"") + trf(F_CHECK_FAIL, g.checkErr.c_str());
        subCol = T.textTer;
    } else if (g.conn == CS_ON) {
        sub = (p ? p->name + L"   \u00B7   " : L"") + uptimeString();
        if (g.checkMs > 0) sub += L"   \u00B7   " + trf(F_RES_MS, g.checkMs);
        if (!g.tun) sub += L"   \u00B7   " + std::wstring(tr(S_MODE_PROXY));
        if (g.haveCounters)
            sub += L"   \u00B7   \u2193 " + rateString(g.rateIn) + L"   \u2191 " + rateString(g.rateOut);
    } else if (g.conn == CS_OFF && !g.lastError.empty()) {
        sub = g.lastError;
        subCol = T.textTer;
    } else if (g.conn == CS_PREPARING && g.updStage) {
        sub = p ? p->name : L"";
    } else {
        sub = p ? p->name : tr(S_NO_PROFILE);
    }
    drawText(sub, D2D1::RectF(g.card.left + 16, ty, g.card.right - 16, ty + 20), g.fTrim, subCol, DWRITE_TEXT_ALIGNMENT_CENTER);
}

static void paintEditField(const D2D1_RECT_F& r);

static void paintRouting() {
    drawText(tr(S_ROUTING), D2D1::RectF(g.card.left + 2, g.routeLabelY, g.card.right, g.routeLabelY + 24), g.fStrong, T.textPri);
    {
        const Button* lead = nullptr;
        for (auto& b : g.buttons)
            if ((b.id == BID_PASTE || b.id == BID_LOG_CLOSE || b.id == BID_TEST_ALL) && (!lead || b.rect.left < lead->rect.left))
                lead = &b;
        if (lead) {
            std::wstring t = g.logOn ? std::wstring(tr(S_LOG)) : std::wstring(tr(S_SERVERS));
            if (!g.logOn && !g.profiles.empty()) t += L"  " + std::to_wstring(g.profiles.size());
            drawText(t, D2D1::RectF(g.card.left + 2, lead->rect.top, lead->rect.left - 8, lead->rect.bottom), g.fStrong, T.textPri);
        }
    }
    // routing combo (Win11-style dropdown)
    const D2D1_RECT_F& c = g.routeCombo;
    if (g.editTarget == EDIT_ROUTE && g.editIndex >= 0) {
        paintEditField(c);
    } else {
        int key = (int)BID_ROUTE * 4096;
        bool hot = g.hotKey == key, pressed = hot && g.pressedKey == key, open = g.menu == MENU_ROUTES;
        fillRound(c, 4, ink(pressed ? 0.03f : (hot || open) ? 0.0837f : 0.0605f));
        strokeRound(c, 4, ink(0.07f));
        int b = builtinSel();
        float tx = c.left + 12;
        if (b < 0) {   // user list mark
            drawGlyph(glyph::Edit, D2D1::RectF(c.left + 6, c.top, c.left + 30, c.bottom), g.fIconSm, g.accent);
            tx = c.left + 32;
        }
        drawText(routeDisplayName(), D2D1::RectF(tx, c.top, c.right - 34, c.bottom), g.fTrim, T.textPri);
        drawGlyph(glyph::ChevronDown, D2D1::RectF(c.right - 30, c.top, c.right - 8, c.bottom), g.fIconSm, T.textSec);
    }
    for (auto& b : g.buttons) {
        if (b.group != GRP_MAIN || b.id == BID_POWER || b.id == BID_ROUTE || b.id == BID_TUN || b.id == BID_NONE) continue;
        if (b.id == BID_ROUTE_MORE) {   // filled square button next to the combo
            bool hot = b.key() == g.hotKey, pressed = hot && b.key() == g.pressedKey;
            fillRound(b.rect, 4, ink(pressed ? 0.03f : (hot || b.active) ? 0.0837f : 0.0605f));
            strokeRound(b.rect, 4, ink(0.07f));
            drawGlyph(b.icon, b.rect, g.fIcon, T.textPri);
            continue;
        }
        drawButton(b);
    }
}

static void paintEditField(const D2D1_RECT_F& r) {
    fillRound(r, 4, T.dark ? D2D1::ColorF(0x1F1F1F) : D2D1::ColorF(0xFFFFFF));
    strokeRound(r, 4, ink(0.10f));
    fillRect(D2D1::RectF(r.left + 1, r.bottom - 2, r.right - 1, r.bottom), g.accent);
    float tx = r.left + 10;
    float tw = measureText(g.fText, g.editBuf);
    float maxW = r.right - r.left - 22;
    float shift = std::max(0.0f, tw - maxW);
    g.rt->PushAxisAlignedClip(D2D1::RectF(r.left + 4, r.top, r.right - 4, r.bottom), D2D1_ANTIALIAS_MODE_ALIASED);
    if (g.editAll && !g.editBuf.empty())
        fillRect(D2D1::RectF(tx - shift - 1, r.top + 7, tx - shift + tw + 1, r.bottom - 7), g.accent);
    drawText(g.editBuf, D2D1::RectF(tx - shift, r.top, tx - shift + tw + 40, r.bottom), g.fText,
             g.editAll ? T.onAccent : T.textPri);
    if (!g.editAll) fillRect(D2D1::RectF(tx - shift + tw + 1, r.top + 8, tx - shift + tw + 2, r.bottom - 8), T.textPri);
    g.rt->PopAxisAlignedClip();
}

static void paintList() {
    const D2D1_RECT_F& L = g.listRect;
    if (g.profiles.empty() && g.subs.empty()) {
        float cy = (L.top + std::min(L.bottom, L.top + 200)) / 2;
        drawGlyph(glyph::Globe, D2D1::RectF(L.left, cy - 64, L.right, cy - 14), g.fBigIcon, T.textTer);
        drawText(tr(S_EMPTY), D2D1::RectF(L.left, cy - 8, L.right, cy + 16), g.fText, T.textSec, DWRITE_TEXT_ALIGNMENT_CENTER);
        drawText(tr(S_EMPTY_HINT), D2D1::RectF(L.left, cy + 16, L.right, cy + 38), g.fSmall, T.textTer, DWRITE_TEXT_ALIGNMENT_CENTER);
        return;
    }
    g.rt->PushAxisAlignedClip(D2D1::RectF(L.left - 2, L.top, L.right + 2, L.bottom), D2D1_ANTIALIAS_MODE_ALIASED);
    // group headers
    for (auto& h : g.listHeaders) {
        const D2D1_RECT_F& r = h.r;
        float x = r.left + 4;
        if (h.sub < 0) {
            int n = 0;
            for (auto& p : g.profiles) if (p.sub.empty() || [&] { for (auto& s : g.subs) if (s.id == p.sub) return false; return true; }()) ++n;
            std::wstring t = std::wstring(tr(S_SAVED)) + L"  " + std::to_wstring(n);
            drawText(t, D2D1::RectF(x, r.top, r.right, r.bottom), g.fStrong, T.textSec);
            continue;
        }
        const Sub& s = g.subs[h.sub];
        int key = (int)BID_GROUP * 4096 + h.sub;
        bool hot = g.hotKey == key;
        if (hot) fillRound(r, 6, ink(0.04f));
        drawGlyph(s.collapsed ? (wchar_t)0xE76C : glyph::ChevronDown, D2D1::RectF(x, r.top, x + 22, r.bottom), g.fIconSm, T.textSec);
        x += 26;
        float right = r.right - 8;
        for (auto& o : g.buttons)
            if ((o.id == BID_SUB_DEL || o.id == BID_SUB_RENAME || o.id == BID_SUB_REFRESH) && o.index == h.sub)
                right = std::min(right, o.rect.left - 8);
        if (g.editTarget == EDIT_SUB && g.editIndex == h.sub) {
            paintEditField(D2D1::RectF(x - 4, r.top + 2, r.right - 6, r.bottom - 2));
            continue;
        }
        float tw = std::min(measureText(g.fStrong, s.title) + 2, std::max(40.0f, (right - x) * 0.6f));
        drawText(s.title, D2D1::RectF(x, r.top, x + tw, r.bottom), g.fStrong, T.textPri);
        std::wstring info = std::to_wstring(subServerCount(s));
        D2D1_COLOR_F ic = T.textTer;
        if (s.busy) info += L"   \u00B7   " + std::wstring(tr(S_SUB_UPDATING));
        else if (!s.error.empty()) { info += L"   \u00B7   " + trf(F_SUB_ERROR, s.error.c_str()); ic = T.error; }
        else if (s.last) info += L"   \u00B7   " + trf(F_SUB_UPDATED_AT, unixToText(s.last, true).c_str());
        if (s.expire > 0) info += L"   \u00B7   " + trf(F_SUB_UNTIL, unixToText(s.expire, false).c_str());
        drawText(info, D2D1::RectF(x + tw + 10, r.top + 1, right, r.bottom), g.fSmallTrim, ic);
    }
    for (auto& b : g.buttons) {
        if (b.id != BID_PROFILE) continue;
        const Profile& p = g.profiles[b.index];
        bool hot = b.key() == g.hotKey;
        bool pressed = hot && b.key() == g.pressedKey;
        const D2D1_RECT_F& r = b.rect;
        fillRound(r, 6, ink(pressed ? 0.03f : hot ? 0.075f : 0.05f));
        strokeRound(r, 6, b.active ? D2D1::ColorF(g.accent.r, g.accent.g, g.accent.b, 0.55f) : ink(0.07f));
        float cy = (r.top + r.bottom) / 2;
        // radio mark
        D2D1_POINT_2F rc = D2D1::Point2F(r.left + 24, cy);
        if (b.active) {
            g.brush->SetColor(g.accent);
            g.rt->FillEllipse(D2D1::Ellipse(rc, 9, 9), g.brush);
            g.brush->SetColor(T.onAccent);
            g.rt->FillEllipse(D2D1::Ellipse(rc, 3.5f, 3.5f), g.brush);
        } else {
            g.brush->SetColor(ink(0.5f));
            g.rt->DrawEllipse(D2D1::Ellipse(rc, 8.5f, 8.5f), g.brush, 1.0f);
        }
        float tl = r.left + 46;
        float tr_ = r.right - 96;
        for (auto& o : g.buttons)
            if ((o.id == BID_RENAME || o.id == BID_DELETE || o.id == BID_TEST) && o.index == b.index) tr_ = std::min(tr_, o.rect.left - 8);
        if (g.editTarget == EDIT_PROFILE && b.index == g.editIndex) {
            paintEditField(D2D1::RectF(tl - 6, cy - 16, r.right - 12, cy + 16));
            continue;
        }
        // check results, right-aligned before the buttons: delay on top, speed below
        auto tit = g.tests.find(p.link);
        if (tit != g.tests.end()) {
            const TestRes& t = tit->second;
            std::wstring top, bot;
            D2D1_COLOR_F tc = T.textSec, bc = T.textSec;
            const std::wstring wait = L"\u2026";
            if (t.running == 1 + tester::PING || (t.queued && t.ms < 0 && !t.pingFail)) top = wait;
            else if (t.pingFail) { top = tr(S_RES_FAIL); tc = T.error; }
            else if (t.ms >= 0) {
                top = trf(F_RES_MS, t.ms);
                tc = t.ms < 300 ? D2D1::ColorF(0x2E9E4F) : t.ms < 800 ? D2D1::ColorF(0xC88A04) : T.error;
            }
            if (t.running == 1 + tester::SPEED) bot = wait;
            else if (t.speedFail) { bot = tr(S_RES_FAIL); bc = T.error; }
            else if (t.mbps >= 0) {
                wchar_t v[32];
                swprintf_s(v, t.mbps >= 10 ? L"%.0f" : L"%.1f", t.mbps);
                bot = trf(F_RES_MBPS, v);
            }
            if (!top.empty() || !bot.empty()) {
                float w = std::max(measureText(g.fSmall, top), measureText(g.fSmall, bot)) + 4;
                D2D1_RECT_F rr = D2D1::RectF(tr_ - w, r.top, tr_, r.bottom);
                if (!top.empty()) drawText(top, D2D1::RectF(rr.left, r.top + 9, rr.right, r.top + 29), g.fSmall, tc, DWRITE_TEXT_ALIGNMENT_TRAILING);
                if (!bot.empty()) drawText(bot, D2D1::RectF(rr.left, r.top + 29, rr.right, r.top + 49), g.fSmall, bc, DWRITE_TEXT_ALIGNMENT_TRAILING);
                tr_ = rr.left - 10;
            }
        }
        drawText(p.name, D2D1::RectF(tl, r.top + 8, tr_, r.top + 30), g.fTrim, T.textPri);
        std::wstring sum = p.summary;
        if (!p.sub.empty())
            for (auto& s : g.subs) if (s.id == p.sub) { sum += L"   \u00B7   " + s.title; break; }
        drawText(sum, D2D1::RectF(tl, r.top + 30, tr_, r.top + 49), g.fTrim, p.valid ? T.textTer : T.error);
    }
    for (auto& b : g.buttons)
        if (b.id == BID_RENAME || b.id == BID_DELETE || b.id == BID_TEST || b.id == BID_SUB_DEL ||
            b.id == BID_SUB_RENAME || b.id == BID_SUB_REFRESH)
            drawButton(b);
    g.rt->PopAxisAlignedClip();

    float viewH = L.bottom - L.top;
    if (g.listContentH > viewH + 1) {
        float thumbH = std::max(24.0f, viewH * viewH / g.listContentH);
        float ty = L.top + (viewH - thumbH) * (g.listScroll / (g.listContentH - viewH));
        fillRound(D2D1::RectF(L.right + 5, ty, L.right + 8, ty + thumbH), 1.5f, ink(0.35f));
    }
}

static void paintLog() {
    const D2D1_RECT_F& L = g.listRect;
    drawCard(L, 8, 0.5f);
    D2D1_RECT_F in = D2D1::RectF(L.left + 12, L.top + 8, L.right - 12, L.bottom - 8);
    if (g.log.empty()) {
        drawText(tr(S_LOG_EMPTY), in, g.fSmall, T.textTer, DWRITE_TEXT_ALIGNMENT_CENTER);
        return;
    }
    const float lh = 17;
    int visible = std::max(1, (int)((in.bottom - in.top) / lh));
    float maxScroll = (float)std::max(0, (int)g.log.size() - visible);
    g.logScroll = std::max(0.0f, std::min(g.logScroll, maxScroll));
    int last = (int)g.log.size() - 1 - (int)g.logScroll;
    g.rt->PushAxisAlignedClip(in, D2D1_ANTIALIAS_MODE_ALIASED);
    float y = in.bottom - lh;
    for (int i = last; i >= 0 && y > in.top - lh; --i, y -= lh) {
        const std::wstring& s = g.log[i];
        bool err = s.find(L"[Error]") != std::wstring::npos || s.find(L"failed") != std::wstring::npos;
        bool ours = s.compare(0, 3, L"---") == 0;
        drawText(s, D2D1::RectF(in.left, y, in.right, y + lh), g.fMono, err ? T.error : ours ? g.accent : T.textSec);
    }
    g.rt->PopAxisAlignedClip();
}

static std::wstring infoString() {
    switch (g.updStage) {
        case core::ST_CHECK:   return tr(U_CHECK);
        case core::ST_XRAY:    return g.updPct >= 0 ? trf(F_U_CORE, g.updPct) : std::wstring(tr(U_CORE));
        case core::ST_SINGBOX: return g.updPct >= 0 ? trf(F_U_SINGBOX, g.updPct) : std::wstring(tr(U_SINGBOX));
        case core::ST_WINTUN:  return g.updPct >= 0 ? trf(F_U_WINTUN, g.updPct) : std::wstring(tr(U_WINTUN));
        case core::ST_RULES:   return g.updPct >= 0 ? trf(F_U_RULES, g.updPct) : std::wstring(tr(U_RULES));
        case core::ST_SRS:     return tr(U_SRS);
        case core::ST_APP:     return g.updPct >= 0 ? trf(F_U_APP, g.updPct) : std::wstring(tr(U_APP));
        default: break;
    }
    if (g.xrayVer.empty() && g.sbVer.empty()) return tr(S_NO_CORE);
    std::wstring s;
    const wchar_t* dot = L"   \u00B7   ";
    if (!g.xrayVer.empty()) s += trf(F_CORE_INFO, g.xrayVer.c_str());
    if (!g.sbVer.empty()) s += (s.empty() ? L"" : dot) + std::wstring(L"sing-box ") + plat::fromUtf8(g.sbVer);
    if (!g.rulesDate.empty()) s += dot + trf(F_RULES_INFO, g.rulesDate.c_str());
    return s;
}

static void paintBottomBar() {
    for (auto& b : g.buttons) {
        if (b.group != GRP_BAR || b.rect.top < g.H - g.barH - 1) continue;
        if (b.id == BID_UPDATE && core::updating()) {
            D2D1_POINT_2F c = D2D1::Point2F((b.rect.left + b.rect.right) / 2, (b.rect.top + b.rect.bottom) / 2);
            paintSpinner(c, 8, 2.0f, g.accent);
            continue;
        }
        drawButton(b);
    }
    drawText(infoString(), g.infoText, g.fTrim, T.textTer);
}


static void paintMenu() {
    if (g.menu == MENU_NONE || !hasRect(g.menuRect)) return;
    drawShadow(g.menuRect, 8);
    drawCard(g.menuRect, 8, 0.99f);
    float y = g.menuRect.top + 4;
    for (auto& it : g.menuItems) {
        if (it.sep) {
            fillRect(D2D1::RectF(g.menuRect.left + 8, y + 4, g.menuRect.right - 8, y + 5), ink(0.08f));
            y += 9;
        } else {
            y += 34;
        }
    }
    for (auto& b : g.buttons) {
        if (b.group != GRP_MENU) continue;
        const MenuItem& it = g.menuItems[b.index];
        bool hot = b.key() == g.hotKey && it.enabled;
        bool pressed = hot && b.key() == g.pressedKey;
        if (it.danger) fillRound(b.rect, 4, D2D1::ColorF(T.danger.r, T.danger.g, T.danger.b, hot ? 0.9f : 0.8f));
        else if (hot) fillRound(b.rect, 4, ink(pressed ? 0.04f : 0.0605f));
        float tx = b.rect.left + 12;
        if (g.menu == MENU_ROUTES || g.menu == MENU_SETTING || g.menu == MENU_RULE) {
            if (it.check) {
                fillRound(D2D1::RectF(b.rect.left + 2, b.rect.top + 10, b.rect.left + 5, b.rect.bottom - 10), 1.5f, g.accent);
                drawGlyph(glyph::Check, D2D1::RectF(b.rect.left + 8, b.rect.top, b.rect.left + 30, b.rect.bottom), g.fIconSm, T.textPri);
            }
            tx = b.rect.left + 34;
        }
        D2D1_COLOR_F col = it.danger ? D2D1::ColorF(0xFFFFFF) : it.enabled ? T.textPri : T.textDis;
        drawText(it.text, D2D1::RectF(tx, b.rect.top, b.rect.right - 10, b.rect.bottom), g.fTrim, col);
    }
}

static void paintToast() {
    if (g.toast.empty()) return;
    float w = std::min(measureText(g.fSmall, g.toast) + 36, g.W - 24);
    float cx = g.W / 2;
    float y1 = g.H - g.barH - 10, y0 = y1 - 36;
    D2D1_RECT_F r = D2D1::RectF(cx - w / 2, y0, cx + w / 2, y1);
    drawShadow(r, 8);
    drawCard(r, 8, 0.99f);
    if (g.toastError) fillRound(D2D1::RectF(r.left + 6, r.top + 10, r.left + 9, r.bottom - 10), 1.5f, T.error);
    drawText(g.toast, D2D1::RectF(r.left + 16, r.top, r.right - 14, r.bottom), g.fTrim, T.textPri, DWRITE_TEXT_ALIGNMENT_CENTER);
}

static const Button* findButton(int key) {
    for (auto& b : g.buttons) if (b.key() == key) return &b;
    return nullptr;
}

static void paintTooltip() {
    if (!g.showTip || !g.hotKey || g.pressedKey) return;
    const Button* b = findButton(g.hotKey);
    if (!b || b->tip.empty()) return;
    if (g.menu != MENU_NONE) return;
    std::vector<std::wstring> lines;
    size_t start = 0;
    while (true) {
        size_t p = b->tip.find(L'\n', start);
        lines.push_back(b->tip.substr(start, p == std::wstring::npos ? std::wstring::npos : p - start));
        if (p == std::wstring::npos) break;
        start = p + 1;
    }
    float w = 0;
    for (auto& l : lines) w = std::max(w, measureText(g.fSmall, l));
    w = std::min(w + 20, g.W - 8);
    float lh = 18, h = lh * lines.size() + 10;
    float cx = (b->rect.left + b->rect.right) * 0.5f;
    float x = std::max(4.0f, std::min(cx - w * 0.5f, g.W - w - 4));
    bool above = b->rect.top > g.H * 0.5f;
    float y = above ? b->rect.top - 8 - h : b->rect.bottom + 8;
    D2D1_RECT_F r = D2D1::RectF(x, y, x + w, y + h);
    drawCard(r, 6, 0.98f);
    float ty = y + 5;
    for (auto& l : lines) {
        drawText(l, D2D1::RectF(x + 10, ty, r.right - 10, ty + lh), g.fTrim, T.textPri);
        ty += lh;
    }
}

static void paint() {
    if (!createDeviceResources()) return;
    layout();
    g.rt->BeginDraw();
    g.rt->SetTransform(D2D1::Matrix3x2F::Identity());
    g.rt->Clear(g.customFrame ? D2D1::ColorF(0, 0, 0, 0) : T.solidBg);

    if (!g.customFrame) {
        fillRect(D2D1::RectF(0, g.rowH - 1, g.W, g.rowH), ink(0.06f));
    }
    if (pageOpen()) {
        paintPage();
        paintTopBar();
    } else {
        fillRect(D2D1::RectF(0, g.H - g.barH, g.W, g.H - g.barH + 1), ink(0.05f));
        paintCard();
        paintRouting();
        if (g.logOn) paintLog(); else paintList();
        paintTopBar();
        paintBottomBar();
    }
    paintToast();
    paintMenu();
    paintTooltip();

    HRESULT hr = g.rt->EndDraw();
    if (hr == (HRESULT)D2DERR_RECREATE_TARGET) discardDeviceResources();
}

// ---------------------------------------------------------------------------
// Tray
// ---------------------------------------------------------------------------
static void updateTray() {
    if (!g.trayAdded) return;
    const Profile* p = activeProf();
    std::wstring tip = g.conn == CS_ON ? trf(F_TIP_ON, p ? p->name.c_str() : L"") : std::wstring(tr(TIP_OFF));
    wcsncpy_s(g.nid.szTip, tip.c_str(), _TRUNCATE);
    g.nid.hIcon = g.conn == CS_ON ? g.iconOn : g.iconOff;
    g.nid.uFlags = NIF_ICON | NIF_TIP | NIF_SHOWTIP;
    Shell_NotifyIconW(NIM_MODIFY, &g.nid);
}

static void addTray() {
    g.nid = {};
    g.nid.cbSize = sizeof(g.nid);
    g.nid.hWnd = g.hwnd;
    g.nid.uID = 1;
    g.nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP | NIF_SHOWTIP;
    g.nid.uCallbackMessage = WM_APP_TRAY;
    g.nid.hIcon = g.iconOff;
    wcsncpy_s(g.nid.szTip, L"NineRay", _TRUNCATE);
    g.trayAdded = Shell_NotifyIconW(NIM_ADD, &g.nid) != FALSE;
    g.nid.uVersion = NOTIFYICON_VERSION_4;
    Shell_NotifyIconW(NIM_SETVERSION, &g.nid);
    updateTray();
}

static void removeTray() {
    if (g.trayAdded) Shell_NotifyIconW(NIM_DELETE, &g.nid);
    g.trayAdded = false;
}

static void trayBalloon(const std::wstring& text) {
    if (!g.trayAdded) return;
    NOTIFYICONDATAW n = g.nid;
    n.uFlags = NIF_INFO;
    wcsncpy_s(n.szInfo, text.c_str(), _TRUNCATE);
    wcsncpy_s(n.szInfoTitle, L"NineRay", _TRUNCATE);
    n.dwInfoFlags = NIIF_USER | NIIF_LARGE_ICON;
    n.hBalloonIcon = g.iconOn;
    Shell_NotifyIconW(NIM_MODIFY, &n);
}

static void showMain() {
    if (!IsWindowVisible(g.hwnd)) ShowWindow(g.hwnd, SW_SHOW);
    if (IsIconic(g.hwnd)) ShowWindow(g.hwnd, SW_RESTORE);
    SetForegroundWindow(g.hwnd);
    redraw();
}

// ---------------------------------------------------------------------------
// Connection
// ---------------------------------------------------------------------------
static void setConn(int s) {
    g.conn = s;
    if (!isBusy()) g.busySetting = -1;
    if (isBusy() || core::updating()) SetTimer(g.hwnd, TIMER_SPIN, 16, nullptr);
    updateTray();
    redraw();
}

static std::wstring dateOf(const std::wstring& path) {
    uint64_t t = plat::fileTime(path);
    if (!t) return L"";
    FILETIME ft = { (DWORD)t, (DWORD)(t >> 32) }, lt;
    SYSTEMTIME st;
    if (!FileTimeToLocalFileTime(&ft, &lt) || !FileTimeToSystemTime(&lt, &st)) return L"";
    wchar_t b[32];
    swprintf_s(b, L"%02u.%02u.%04u", st.wDay, st.wMonth, st.wYear);
    return b;
}

static void refreshCoreInfo() {
    g.xrayVer = core::installedVersion(core::ENG_XRAY);
    g.sbVer = core::installedVersion(core::ENG_SINGBOX);
    g.rulesDate = dateOf(plat::join(core::dir(), L"rf-geosite.dat"));
    if (g.rulesDate.empty()) g.rulesDate = dateOf(plat::join(core::srsDir(), L"geosite-ru-blocked.srs"));
}

static int engineOf(const Profile* p) {
    return p && p->kind == links::K_HY2 ? core::ENG_SINGBOX : core::ENG_XRAY;
}

static void runUpdate(core::UpdateJob j) {
    j.hwnd = g.hwnd;
    j.xrayTag = g.xrayVer;
    j.sbTag = g.sbVer;
    j.etagSite = regGetStr(L"EtagSite");
    j.etagIp = regGetStr(L"EtagIp");
    j.appVersion = NINERAY_VERSION;
    if (core::startUpdate(j)) {
        g.updStage = core::ST_CHECK;
        g.updPct = -1;
        SetTimer(g.hwnd, TIMER_SPIN, 16, nullptr);
        redraw();
    }
}

// Everything that's installed (plus NineRay itself).
static void updateAll(bool manual) {
    core::UpdateJob j;
    j.manual = manual;
    j.xray = !g.xrayVer.empty() || plat::fileExists(core::exePathOf(core::ENG_XRAY));
    j.dat = j.xray;
    j.singbox = !g.sbVer.empty() || plat::fileExists(core::exePathOf(core::ENG_SINGBOX));
    j.srsRefresh = j.singbox;
    j.app = true;
    if (manual && !j.xray && !j.singbox) {   // nothing installed yet: get what the active server needs
        if (engineOf(activeProf()) == core::ENG_SINGBOX) j.singbox = true; else j.xray = j.dat = true;
    }
    runUpdate(j);
}

static bool coreReady(int engine, std::vector<std::string>& srs) {
    srs.clear();
    if (engine == core::ENG_SINGBOX) {
        rules::List L = loadList(false);
        srs = sconf::neededRuleSets(L, g.blockAds);
    }
    return core::missing(engine, srs) == 0;
}

// Starts the core for the active server. Returns false on an immediate error.
static netopts::Opts netOpts() {
    netopts::Opts o;
    o.tun = g.tun;
    o.ipv6 = g.ipv6;
    o.leakProtect = g.leakProtect;
    o.blockAds = g.blockAds;
    o.fakeip = g.fakeip;
    o.mux = g.mux;
    o.fragment = g.fragment;
    o.mtu = kMtu[std::max(0, std::min(g.mtuIdx, countOf(kMtu) - 1))];
    o.stack = g.stack;
    o.dnsRemote = g.dnsRemote;
    o.dnsDirect = g.dnsDirect;
    o.hy2Up = kHy2Up[std::max(0, std::min(g.hy2Up, countOf(kHy2Up) - 1))];
    o.hy2Down = kHy2Down[std::max(0, std::min(g.hy2Down, countOf(kHy2Down) - 1))];
    o.hy2Hop = kHop[std::max(0, std::min(g.hy2Hop, countOf(kHop) - 1))];
    o.logLevel = g.logLevel;
    o.socksPort = kSocksPort;
    return o;
}

// The core config for a server. 'secrets' lists what must never reach a log.
static bool buildConfig(const Profile* p, int& engine, std::string& cfg, std::vector<std::string>& secrets, std::string& perr) {
    engine = engineOf(p);
    rules::List L = loadList(false);
    netopts::Opts n = netOpts();
    secrets.clear();
    if (p->kind == links::K_VLESS) {
        links::Vless v;
        if (!links::parse(p->link, v, perr)) return false;
        xconf::Options o;
        o.net = n;
        o.outbound = links::outboundJson(v, n.ipv6 ? "UseIP" : "UseIPv4",
                                         n.fragment >= netopts::FRAG_SERVER ? "frag" : nullptr, n.mux);
        o.serverHost = v.host;
        o.list = L;
        cfg = xconf::build(o);
        secrets = { v.uuid, v.host, v.pbk, v.sid };
        return true;
    }
    if (p->kind == links::K_HY2) {
        links::Hy2 h;
        if (!links::parseHy2(p->link, h, perr)) return false;
        sconf::Options o;
        o.net = n;
        o.outbound = links::hy2OutboundJson(h, n.hy2Up, n.hy2Down, n.hy2Hop);
        o.serverHost = h.host;
        o.srsDir = plat::toUtf8(core::srsDir());
        o.list = L;
        cfg = sconf::build(o);
        secrets = { h.password, h.obfsPassword, h.host };
        return true;
    }
    perr = "unsupported link";
    return false;
}

// Both cores create the adapter "NineRay". Wintun removes it a moment after the old
// core exits; starting the next core before that makes it fail with "already exists".
// Both cores create the adapter "NineRay"; Wintun removes it a moment after the old core
// exits, and a new core started before that fails with "already exists".
static bool tunPresent() {
    NET_LUID luid;
    return ConvertInterfaceAliasToLuid(L"NineRay", &luid) == NO_ERROR;
}

static DWORD WINAPI tunWaitThread(LPVOID) {
    ULONGLONG until = GetTickCount64() + 5000;
    bool waited = false;
    while (tunPresent() && GetTickCount64() < until) { waited = true; Sleep(100); }
    if (waited) Sleep(200);
    PostMessageW(g.hwnd, WM_STOP_DONE, 1, 0);
    return 0;
}

#ifndef NR_NO_TUNCHECK
// Another VPN's tunnel adapter that is up (v2rayN, Hiddify, WireGuard, OpenVPN...). Two
// tunnels at once fight over routes and DNS; it's the user's call, so warn, don't refuse.
static std::wstring otherTunAdapter() {
    ULONG size = 32 * 1024;
    std::vector<BYTE> buf;
    ULONG rc = ERROR_BUFFER_OVERFLOW;
    for (int i = 0; i < 3 && rc == ERROR_BUFFER_OVERFLOW; ++i) {
        buf.resize(size);
        rc = GetAdaptersAddresses(AF_UNSPEC, GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_SKIP_DNS_SERVER,
                                  nullptr, (IP_ADAPTER_ADDRESSES*)buf.data(), &size);
    }
    if (rc != NO_ERROR) return L"";
    for (auto* a = (IP_ADAPTER_ADDRESSES*)buf.data(); a; a = a->Next) {
        if (a->OperStatus != IfOperStatusUp || !a->FriendlyName) continue;
        std::wstring name = a->FriendlyName, desc = a->Description ? a->Description : L"";
        if (_wcsicmp(name.c_str(), L"NineRay") == 0) continue;
        std::wstring d = lowerW(desc);
        bool tunnel = a->IfType == IF_TYPE_PROP_VIRTUAL || d.find(L"wintun") != std::wstring::npos ||
                      d.find(L"tap-windows") != std::wstring::npos || d.find(L"wireguard") != std::wstring::npos;
        if (!tunnel || d.find(L"hyper-v") != std::wstring::npos) continue;
        return name;
    }
    return L"";
}

#else
static std::wstring otherTunAdapter() { return L""; }
#endif

static void proceedStart();

// Starting is asked for here; it happens in startCoreNow() once the previous core is gone
// and its adapter removed, both waited for on worker threads.
static bool startCore() {
    g.startPending = true;
    g.tunWaited = false;
    setConn(g.conn == CS_RECONNECTING ? CS_RECONNECTING : CS_CONNECTING);
    proceedStart();
    return true;
}

static bool startCoreNow() {
    const Profile* p = activeProf();
    if (!p) { g.wantOn = false; setConn(CS_OFF); showToast(tr(M_NEED_PROFILE)); return false; }
    std::string perr, cfg;
    int engine = 0;
    bool ok = buildConfig(p, engine, cfg, g.redactList, perr);
    if (!ok) {
        g.wantOn = false;
        g.lastError = std::wstring(tr(S_INVALID)) + L": " + plat::fromUtf8(perr);
        setConn(CS_OFF);
        return false;
    }

    g.lastErrLine.clear();
    g.fatal = false;
    g.switchToFile = false;
    std::wstring other = otherTunAdapter();
    if (!other.empty()) {
        addLog(trf(F_LOG_OTHER_VPN, other.c_str()));
        if (g.conn != CS_RECONNECTING) showToast(trf(F_OTHER_VPN, other.c_str()), true);
    }
    addLog(trf(F_LOG_START, engine == core::ENG_SINGBOX ? L"sing-box" : L"Xray", p->summary.c_str()));
    std::wstring err;
    ok = g.runner.start(g.hwnd, engine, cfg, err, engine == core::ENG_SINGBOX && g.sbViaFile);
    SecureZeroMemory(&cfg[0], cfg.size());
    if (!ok) {
        g.wantOn = false;
        g.lastError = err;
        addLog(L"--- " + err);
        setConn(CS_OFF);
        return false;
    }
    g.haveCounters = false;
    g.rateIn = g.rateOut = 0;
    setConn(g.conn == CS_RECONNECTING ? CS_RECONNECTING : CS_CONNECTING);
    SetTimer(g.hwnd, TIMER_CONNECT, 4000, nullptr);
    return true;
}

// Gets whatever the active server's core still needs, then starts it.
static void launch() {
    const Profile* p = activeProf();
    if (!p) { g.wantOn = false; setConn(CS_OFF); showToast(tr(M_NEED_PROFILE)); return; }
    int engine = engineOf(p);
    std::vector<std::string> srs;
    if (coreReady(engine, srs)) {
        if (g.conn != CS_RECONNECTING) g.conn = CS_CONNECTING;
        startCore();
        return;
    }
    setConn(CS_PREPARING);
    if (core::updating()) return;   // a running update ends in onUpdateDone -> launch() again
    int miss = core::missing(engine, srs);
    core::UpdateJob j;
    j.connectAfter = true;
    if (engine == core::ENG_SINGBOX) {
        j.singbox = (miss & (core::MISS_CORE | core::MISS_WINTUN)) != 0;
        j.srsNeed = srs;
    } else {
        j.xray = (miss & (core::MISS_CORE | core::MISS_WINTUN)) != 0;
        j.dat = (miss & core::MISS_RULES) != 0;
    }
    if (miss & core::MISS_WINTUN) { if (engine == core::ENG_SINGBOX) j.singbox = true; else j.xray = true; }
    runUpdate(j);
}

static void connect() {
    if (!activeProf()) { showToast(tr(M_NEED_PROFILE)); return; }
    if (!g.elevated) { g.lastError = tr(M_NOT_ADMIN); showToast(tr(M_NOT_ADMIN), true); redraw(); return; }
    KillTimer(g.hwnd, TIMER_RETRY);   // a pending retry must not start a second launch
    g.wantOn = true;
    g.retries = 0;
    g.lastError.clear();
    g.conn = CS_CONNECTING;
    launch();
}

// Stops the running core without blocking the window (see startCore()).
static void stopRunner() {
    if (g.runner.stopAsync(g.hwnd, WM_STOP_DONE)) ++g.stopsPending;
}

static void proceedStart() {
    if (!g.startPending || g.stopsPending > 0 || g.tunWaits > 0) return;
    if (!g.tunWaited && tunPresent()) {
        g.tunWaited = true;
        HANDLE th = CreateThread(nullptr, 0, tunWaitThread, nullptr, 0, nullptr);
        if (th) { CloseHandle(th); ++g.tunWaits; return; }
    }
    if (g.tunWaited && tunPresent()) addLog(tr(LOG_TUN_BUSY));
    g.startPending = false;
    if (!g.wantOn) return;
    startCoreNow();
}

static void onStopDone(WPARAM what) {
    if (what == 0) { if (g.stopsPending > 0) --g.stopsPending; }
    else if (g.tunWaits > 0) --g.tunWaits;
    proceedStart();
}

static void stopCore() {
    KillTimer(g.hwnd, TIMER_CONNECT);
    KillTimer(g.hwnd, TIMER_CHECK);
    g.checkMs = -1;
    g.checkFail = false;
    ++g.connSerial;
    KillTimer(g.hwnd, TIMER_STATS);
    if (g.sysProxy || plat::systemProxyPending(kProxyBackup)) {   // put the user's proxy settings back
        plat::systemProxyRestore(kProxyBackup);
        g.sysProxy = false;
    }
    g.startPending = false;
    if (g.runner.running()) addLog(tr(LOG_STOP));
    stopRunner();
}

static void disconnect() {
    g.wantOn = false;
    KillTimer(g.hwnd, TIMER_RETRY);
    stopCore();
    g.lastError.clear();
    setConn(CS_OFF);
}

static void reconnect() {
    if (!(g.conn == CS_ON || g.conn == CS_CONNECTING || g.conn == CS_RECONNECTING)) return;
    KillTimer(g.hwnd, TIMER_RETRY);
    stopCore();
    g.retries = 0;
    g.conn = CS_CONNECTING;
    launch();
}

static void onConnected() {
    KillTimer(g.hwnd, TIMER_CONNECT);
    g.runner.forgetFile();   // the core has read its config by now
    g.retries = 0;
    g.lastError.clear();
    g.connectedAt = GetTickCount64();
    g.haveCounters = false;
    g.statTick = 0;
    SetTimer(g.hwnd, TIMER_STATS, 1000, nullptr);
    if (!g.tun) g.sysProxy = plat::systemProxyEnable(kSocksPort + 1, kProxyBackup);
    g.checkMs = -1;
    g.checkFail = false;
    SetTimer(g.hwnd, TIMER_CHECK, 1500, nullptr);   // then: is traffic really going through?
    setConn(CS_ON);
}

// The core went away (or failed to start) while we wanted it running.
static void onCoreFailed(const std::wstring& why) {
    KillTimer(g.hwnd, TIMER_CONNECT);
    KillTimer(g.hwnd, TIMER_STATS);
    stopRunner();
    if (g.switchToFile && g.wantOn) {   // this sing-box can't read stdin: use a temp file once
        g.switchToFile = false;
        g.sbViaFile = true;
        regSet(L"SingboxConfigFile", 1);
        g.conn = CS_CONNECTING;
        launch();
        return;
    }
    g.lastError = g.lastErrLine.empty() ? why : g.lastErrLine;
    if (g.wantOn && !g.fatal && g.retries < 5) {
        ++g.retries;
        setConn(CS_RECONNECTING);
        SetTimer(g.hwnd, TIMER_RETRY, 1500u * g.retries, nullptr);
    } else {
        g.wantOn = false;
        if (g.sysProxy || plat::systemProxyPending(kProxyBackup)) { plat::systemProxyRestore(kProxyBackup); g.sysProxy = false; }
        setConn(CS_OFF);
        if (!IsWindowVisible(g.hwnd)) trayBalloon(std::wstring(tr(S_FAILED)) + L": " + g.lastError);
    }
}

static void readCounters() {
    NET_LUID luid;
    if (ConvertInterfaceAliasToLuid(xconf::kTunName, &luid) != NO_ERROR) { g.haveCounters = false; return; }
    MIB_IF_ROW2 row = {};
    row.InterfaceLuid = luid;
    if (GetIfEntry2(&row) != NO_ERROR) { g.haveCounters = false; return; }
    uint64_t in = row.InOctets, out = row.OutOctets;
    if (g.haveCounters) {
        double a = 0.5;   // light smoothing
        g.rateIn  = g.rateIn * (1 - a) + (double)(in >= g.prevIn ? in - g.prevIn : 0) * a;
        g.rateOut = g.rateOut * (1 - a) + (double)(out >= g.prevOut ? out - g.prevOut : 0) * a;
    }
    g.prevIn = in; g.prevOut = out;
    g.haveCounters = true;
}

// ---------------------------------------------------------------------------
// Actions
// ---------------------------------------------------------------------------
static void setActive(int i) {
    if (i < 0 || i >= (int)g.profiles.size() || i == g.activeProfile) return;
    g.activeProfile = i;
    saveProfiles();
    reconnect();
    updateTray();
    redraw();
}

// --- subscriptions -----------------------------------------------------------------
struct SubJob { std::string id; std::wstring url; bool manual; HWND hwnd; };
struct SubResult { std::string id; bool ok; int status; std::wstring error; std::string body, headers; bool manual; };

static DWORD WINAPI subThread(LPVOID param) {
    SubJob* j = (SubJob*)param;
    plat::HttpResult r;
    bool ok = plat::httpGet(j->url, r);
    SubResult* res = new SubResult{ j->id, ok && r.status == 200, r.status, r.error, std::move(r.body), std::move(r.headers), j->manual };
    if (!PostMessageW(j->hwnd, WM_SUB_DONE, 0, (LPARAM)res)) delete res;
    SecureZeroMemory(&j->url[0], j->url.size() * sizeof(wchar_t));
    delete j;
    return 0;
}

static Sub* findSub(const std::string& id) {
    for (auto& s : g.subs) if (s.id == id) return &s;
    return nullptr;
}

static void fetchSub(Sub& s, bool manual) {
    if (s.busy) return;
    s.busy = true;
    SubJob* j = new SubJob{ s.id, plat::fromUtf8(s.url), manual, g.hwnd };
    HANDLE th = CreateThread(nullptr, 0, subThread, j, 0, nullptr);
    if (th) CloseHandle(th);
    else { delete j; s.busy = false; }
    redraw();
}

static void refreshSubs(bool force) {
    int64_t now = _time64(nullptr);
    for (auto& s : g.subs)
        if (force || s.last <= 0 || now - s.last >= (int64_t)s.hours * 3600 || !s.error.empty()) fetchSub(s, force);
}

// Value of a response header (case-insensitive name), trimmed.
static std::string headerValue(const std::string& headers, const char* name) {
    size_t n = strlen(name), pos = 0;
    while (pos < headers.size()) {
        size_t e = headers.find('\n', pos);
        if (e == std::string::npos) e = headers.size();
        std::string line = headers.substr(pos, e - pos);
        pos = e + 1;
        size_t c = line.find(':');
        if (c != n || _strnicmp(line.c_str(), name, n) != 0) continue;
        std::string v = line.substr(c + 1);
        size_t a = v.find_first_not_of(" \t\r"), b = v.find_last_not_of(" \t\r");
        return a == std::string::npos ? "" : v.substr(a, b - a + 1);
    }
    return "";
}

// The subscription's servers are replaced by 'found'. A server keeps its name (and stays
// the active one) when its link is unchanged or, failing that, when its #name is the same.
static bool mergeSub(Sub& s, const std::vector<std::string>& found, bool deferChange) {
    const Profile* ap = activeProf();
    const bool hadActive = ap != nullptr;
    const std::string aSub = ap ? ap->sub : "", aLink = ap ? ap->link : "";
    const bool activeHere = hadActive && aSub == s.id;

    std::vector<Profile> old, rest;
    int insertAt = -1;
    for (auto& p : g.profiles) {
        if (p.sub == s.id) { if (insertAt < 0) insertAt = (int)rest.size(); old.push_back(p); }
        else rest.push_back(p);
    }
    if (insertAt < 0) insertAt = (int)rest.size();
    std::vector<bool> used(old.size(), false);
    std::vector<Profile> fresh;
    std::string newActiveLink;
    for (auto& l : found) {
        Profile p;
        p.link = l;
        p.sub = s.id;
        deriveProfile(p);
        if (!p.valid) continue;
        bool dup = false;
        for (auto& f : fresh) if (f.link == l) dup = true;
        if (dup) continue;
        int m = -1;
        for (size_t i = 0; i < old.size() && m < 0; ++i) if (!used[i] && old[i].link == l) m = (int)i;
        if (!p.fragment.empty())
            for (size_t i = 0; i < old.size() && m < 0; ++i) if (!used[i] && old[i].fragment == p.fragment) m = (int)i;
        if (m >= 0) {
            used[m] = true;
            p.name = old[m].name;
            if (activeHere && old[m].link == aLink) newActiveLink = l;
        } else {
            p.name = cleanName(plat::fromUtf8(p.fragment));
            if (p.name.empty()) p.name = trf(F_DEFAULT_NAME, (int)(rest.size() + fresh.size() + 1));
        }
        fresh.push_back(p);
    }
    for (auto& o : old) if (!o.link.empty()) SecureZeroMemory(&o.link[0], o.link.size());
    rest.insert(rest.begin() + insertAt, fresh.begin(), fresh.end());
    g.profiles.swap(rest);
    for (auto& o : rest) if (!o.link.empty()) SecureZeroMemory(&o.link[0], o.link.size());

    int idx = -1;
    bool changed = false;
    if (hadActive) {
        const std::string want = activeHere ? newActiveLink : aLink;
        for (size_t i = 0; i < g.profiles.size() && idx < 0 && !want.empty(); ++i)
            if (g.profiles[i].sub == aSub && g.profiles[i].link == want) idx = (int)i;
        if (activeHere) {
            changed = newActiveLink != aLink;   // its settings changed, or it is gone
            for (size_t i = 0; i < g.profiles.size() && idx < 0; ++i) if (g.profiles[i].sub == s.id) idx = (int)i;
        }
        if (idx < 0 && !g.profiles.empty()) { idx = 0; changed = true; }
    } else if (!g.profiles.empty()) {
        idx = 0;
    }
    g.activeProfile = idx;
    g.confirmDel = -1;
    if (g.editTarget == EDIT_PROFILE) g.editIndex = -1;
    saveProfiles();
    updateTray();
    if (changed && !deferChange) {
        if (g.activeProfile < 0) { if (g.conn != CS_OFF) disconnect(); }
        else reconnect();
    }
    return changed;
}

static void startAutoPick(const std::vector<std::string>& linksToCheck, bool manual, bool needReconnect);

static void onSubDone(SubResult* r) {
    std::unique_ptr<SubResult> guard(r);
    Sub* s = findSub(r->id);
    if (!s) return;   // deleted while loading
    s->busy = false;
    std::wstring err;
    std::vector<std::string> found;
    if (!r->ok) {
        err = r->status ? trf(F_HTTP_STATUS, r->status) : (r->error.empty() ? std::wstring(L"?") : r->error);
    } else {
        std::string t = headerValue(r->headers, "profile-title");
        if (_strnicmp(t.c_str(), "base64:", 7) == 0) {
            std::string dec;
            t = links::base64Decode(t.substr(7), dec) ? dec : "";
        }
        if (!t.empty() && !s->named) { std::wstring w = cleanName(plat::fromUtf8(t)); if (!w.empty()) s->title = w; }
        int h = atoi(headerValue(r->headers, "profile-update-interval").c_str());
        if (h >= 1 && h <= 24 * 7) s->hours = h;
        std::string ui = headerValue(r->headers, "subscription-userinfo");   // upload=..; download=..; total=..; expire=..
        if (!ui.empty()) {
            auto num = [&](const char* k) -> uint64_t {
                size_t p = ui.find(k);
                return p == std::string::npos ? 0 : _strtoui64(ui.c_str() + p + strlen(k), nullptr, 10);
            };
            s->used = num("upload=") + num("download=");
            s->total = num("total=");
            s->expire = (int64_t)num("expire=");
        }
        found = links::extract(r->body);
        found.erase(std::remove_if(found.begin(), found.end(),
                    [](const std::string& l) { return links::kindOf(l) == links::K_NONE; }), found.end());
        if (found.empty()) err = tr(M_SUB_EMPTY);   // never wipe the servers on an empty answer
    }
    if (!r->body.empty()) SecureZeroMemory(&r->body[0], r->body.size());
    if (!err.empty()) {
        s->error = err;
        addLog(trf(F_LOG_SUB, s->title.c_str(), err.c_str()));
        if (r->manual) showToast(trf(F_SUB_FAILED, s->title.c_str(), err.c_str()), true);
        saveProfiles();
        redraw();
        return;
    }
    s->error.clear();
    const bool firstTime = s->last <= 0;
    s->last = _time64(nullptr);
    std::wstring title = s->title;
    const bool hadActive = activeProf() != nullptr;
    // new subscription, or the server in use is gone / changed: choose by checking them
    const bool changed = mergeSub(*s, found, true);
    if (firstTime || changed || !hadActive) {
        std::vector<std::string> mine;
        for (auto& p : g.profiles) if (p.sub == s->id) mine.push_back(p.link);
        startAutoPick(mine, false, changed);
    }
    for (auto& l : found) if (!l.empty()) SecureZeroMemory(&l[0], l.size());
    addLog(trf(F_LOG_SUB, title.c_str(), trf(F_SUB_SERVERS, (int)found.size()).c_str()));
    if (r->manual) showToast(trf(F_SUB_DONE, title.c_str(), (int)found.size()));
    redraw();
}

static bool isSubUrl(const std::string& t) {
    if (t.size() < 10 || t.size() > 2000) return false;
    if (_strnicmp(t.c_str(), "https://", 8) != 0 && _strnicmp(t.c_str(), "http://", 7) != 0) return false;
    for (char c : t) if ((unsigned char)c <= ' ') return false;
    return true;
}

static void addSubscription(const std::string& url) {
    for (auto& s : g.subs)
        if (s.url == url) { showToast(tr(M_SUB_EXISTS)); fetchSub(s, true); return; }
    Sub s;
    char id[24];
    snprintf(id, sizeof(id), "%08x%04x", (unsigned)(GetTickCount64() ^ (uintptr_t)&s), (unsigned)(g.subs.size() * 7919 + GetCurrentProcessId()) & 0xFFFF);
    s.id = id;
    s.url = url;
    size_t a = url.find("://") + 3, b = url.find_first_of("/?#:", a);
    s.title = plat::fromUtf8(url.substr(a, b == std::string::npos ? std::string::npos : b - a));   // until the server names it
    g.subs.push_back(s);
    saveProfiles();
    showToast(trf(F_SUB_ADDED, s.title.c_str()));
    fetchSub(g.subs.back(), true);
}

static void deleteSub(int i) {
    if (i < 0 || i >= (int)g.subs.size()) return;
    std::string id = g.subs[i].id;
    const Profile* ap = activeProf();
    const bool activeHere = ap && ap->sub == id;
    const std::string aSub = ap ? ap->sub : "", aLink = ap ? ap->link : "";
    std::vector<Profile> keep;
    for (auto& p : g.profiles) {
        if (p.sub == id) { if (!p.link.empty()) SecureZeroMemory(&p.link[0], p.link.size()); }
        else keep.push_back(p);
    }
    g.profiles.swap(keep);
    SecureZeroMemory(&g.subs[i].url[0], g.subs[i].url.size());
    g.subs.erase(g.subs.begin() + i);
    g.confirmSub = -1;
    g.confirmDel = -1;
    if (g.editTarget == EDIT_PROFILE) g.editIndex = -1;
    g.activeProfile = g.profiles.empty() ? -1 : 0;
    if (!activeHere)
        for (size_t k = 0; k < g.profiles.size(); ++k)
            if (g.profiles[k].sub == aSub && g.profiles[k].link == aLink) { g.activeProfile = (int)k; break; }
    saveProfiles();
    updateTray();
    if (activeHere) {
        if (g.activeProfile < 0) { if (g.conn != CS_OFF) disconnect(); }
        else reconnect();
    }
    redraw();
}

// --- server checks ------------------------------------------------------------------
struct TestJob { std::string link; int kind; int engine; std::string outbound; HWND hwnd; };
struct TestDone { std::string link; int kind; tester::Result r; };

static DWORD WINAPI testThread(LPVOID param) {
    TestJob* j = (TestJob*)param;
    TestDone* d = new TestDone{ j->link, j->kind, tester::run(j->engine, j->outbound, j->kind) };
    if (!PostMessageW(j->hwnd, WM_TEST_DONE, 0, (LPARAM)d)) delete d;
    if (!j->outbound.empty()) SecureZeroMemory(&j->outbound[0], j->outbound.size());
    delete j;
    return 0;
}

// The server's outbound alone, for a private test core.
static bool testOutbound(const Profile& p, int& engine, std::string& ob) {
    netopts::Opts n = netOpts();
    std::string err;
    if (p.kind == links::K_VLESS) {
        links::Vless v;
        if (!links::parse(p.link, v, err)) return false;
        engine = core::ENG_XRAY;
        ob = links::outboundJson(v, "UseIPv4", nullptr, false);
        return true;
    }
    if (p.kind == links::K_HY2) {
        links::Hy2 h;
        if (!links::parseHy2(p.link, h, err)) return false;
        engine = core::ENG_SINGBOX;
        ob = links::hy2OutboundJson(h, n.hy2Up, n.hy2Down, n.hy2Hop);
        return true;
    }
    return false;
}

static const Profile* profileByLink(const std::string& link) {
    for (auto& p : g.profiles) if (p.link == link) return &p;
    return nullptr;
}

// Delays run three at a time; a speed test runs alone (it would skew everything else).
static void pumpTests() {
    while (!g.testQueue.empty()) {
        auto job = g.testQueue.front();
        int limit = job.second == tester::SPEED ? 1 : 3;
        if (g.testsRunning >= limit) break;
        g.testQueue.pop_front();
        auto it = g.tests.find(job.first);
        if (it == g.tests.end()) continue;
        TestRes& t = it->second;
        t.queued = false;
        const Profile* p = profileByLink(job.first);
        int engine = 0;
        std::string ob;
        if (!p || !testOutbound(*p, engine, ob)) {
            (job.second == tester::SPEED ? t.speedFail : t.pingFail) = true;
            continue;
        }
        TestJob* j = new TestJob{ job.first, job.second, engine, ob, g.hwnd };
        SecureZeroMemory(&ob[0], ob.size());
        HANDLE th = CreateThread(nullptr, 0, testThread, j, 0, nullptr);
        if (!th) { delete j; (job.second == tester::SPEED ? t.speedFail : t.pingFail) = true; continue; }
        CloseHandle(th);
        t.running = 1 + job.second;
        ++g.testsRunning;
    }
    redraw();
}

static void queueTest(const Profile& p, int kind) {
    if (!p.valid) return;
    TestRes& t = g.tests[p.link];
    if (t.queued || t.running == 1 + kind) return;
    for (auto& q : g.testQueue) if (q.first == p.link && q.second == kind) return;
    if (kind == tester::SPEED) { t.mbps = -1; t.speedFail = false; }
    else { t.ms = -1; t.pingFail = false; }
    t.queued = true;
    g.testQueue.push_back({ p.link, kind });
}

static void testAll(int kind) {
    for (auto& e : listEntries()) if (!e.header) queueTest(g.profiles[e.prof], kind);
    // folded groups too: "all" means all
    for (auto& p : g.profiles) queueTest(p, kind);
    pumpTests();
}

static void stopTests() {
    g.pick.on = false;
    g.pick.reconnect = false;
    g.testQueue.clear();
    for (auto& kv : g.tests) kv.second.queued = false;
    redraw();
}

static void clearTests() {
    stopTests();
    for (auto it = g.tests.begin(); it != g.tests.end();) {
        if (it->second.running) { it->second.ms = -1; it->second.mbps = -1; it->second.pingFail = it->second.speedFail = false; ++it; }
        else it = g.tests.erase(it);
    }
    redraw();
}

// --- automatic server choice: check the delay of the given servers, then take a working
// Hysteria2 one if preferred (else any), the fastest; among close results the one that
// comes first in the list (so the order in the subscription decides ties).
static std::vector<int> fullOrder() {
    std::vector<int> o;
    for (size_t i = 0; i < g.profiles.size(); ++i) {
        bool known = false;
        for (auto& s : g.subs) if (s.id == g.profiles[i].sub) known = true;
        if (!known) o.push_back((int)i);
    }
    for (auto& s : g.subs)
        for (size_t i = 0; i < g.profiles.size(); ++i) if (g.profiles[i].sub == s.id) o.push_back((int)i);
    return o;
}

static void finishPick() {
    g.pick.on = false;
    const bool needReconnect = g.pick.reconnect;
    g.pick.reconnect = false;
    std::vector<int> cand;
    for (int i : fullOrder()) {
        const Profile& p = g.profiles[i];
        if (std::find(g.pick.links.begin(), g.pick.links.end(), p.link) == g.pick.links.end()) continue;
        auto it = g.tests.find(p.link);
        if (it != g.tests.end() && it->second.ms >= 0 && !it->second.pingFail) cand.push_back(i);
    }
    if (cand.empty()) {
        showToast(tr(M_PICK_NONE), true);
        if (needReconnect) reconnect();
        return;
    }
    if (g.preferHy2) {
        std::vector<int> hy;
        for (int i : cand) if (g.profiles[i].kind == links::K_HY2) hy.push_back(i);
        if (!hy.empty()) cand.swap(hy);
    }
    int best = INT_MAX;
    for (int i : cand) best = std::min(best, g.tests[g.profiles[i].link].ms);
    int choice = cand[0];
    for (int i : cand)
        if (g.tests[g.profiles[i].link].ms <= best * 13 / 10 + 30) { choice = i; break; }
    const bool same = choice == g.activeProfile;
    if (!same) {
        g.activeProfile = choice;
        saveProfiles();
        updateTray();
        reconnect();
    } else if (needReconnect) {
        reconnect();
    }
    if (!same || g.pick.manual) showToast(trf(F_PICK_DONE, g.profiles[choice].name.c_str()));
    redraw();
}

static void pickCheckDone() {
    if (!g.pick.on) return;
    for (auto& l : g.pick.links) {
        auto it = g.tests.find(l);
        if (it != g.tests.end() && (it->second.queued || it->second.running == 1 + tester::PING)) return;
    }
    finishPick();
}

static void startAutoPick(const std::vector<std::string>& linksToCheck, bool manual, bool needReconnect) {
    if (linksToCheck.empty()) { if (needReconnect) reconnect(); return; }
    g.pick.on = true;
    g.pick.manual = manual;
    g.pick.reconnect = g.pick.reconnect || needReconnect;
    g.pick.links = linksToCheck;
    for (auto& l : linksToCheck)
        if (const Profile* p = profileByLink(l)) queueTest(*p, tester::PING);
    showToast(tr(S_PICKING));
    pumpTests();
    pickCheckDone();
}

static void onTestDone(TestDone* d) {
    std::unique_ptr<TestDone> guard(d);
    if (g.testsRunning > 0) --g.testsRunning;
    auto it = g.tests.find(d->link);
    if (it != g.tests.end()) {
        TestRes& t = it->second;
        t.running = 0;
        if (d->kind == tester::SPEED) { t.speedFail = !d->r.ok; if (d->r.ok) t.mbps = d->r.mbps; }
        else { t.pingFail = !d->r.ok; if (d->r.ok) t.ms = d->r.ms; }
        const Profile* p = profileByLink(d->link);
        if (!d->r.ok && p) addLog(trf(F_LOG_TEST, p->name.c_str(), d->r.error.c_str()));
    }
    pumpTests();
    pickCheckDone();
}

// --- traffic check: a request through the running core's "check" inbound, which always
// goes through the server. Right after connecting, then every 2 minutes (20 s while failing).
static DWORD WINAPI checkThread(LPVOID param) {
    unsigned serial = (unsigned)(uintptr_t)param;   // compared on the UI thread
    tester::Result* r = new tester::Result(tester::viaPort(kSocksPort + 2));
    if (!PostMessageW(g.hwnd, WM_CHECK_DONE, serial, (LPARAM)r)) delete r;
    return 0;
}

static void startCheck() {
    if (g.checkBusy || g.conn != CS_ON) return;
    g.checkBusy = true;
    HANDLE th = CreateThread(nullptr, 0, checkThread, (LPVOID)(uintptr_t)g.connSerial, 0, nullptr);
    if (th) CloseHandle(th);
    else g.checkBusy = false;
}

static void onCheckDone(unsigned serial, tester::Result* r) {
    std::unique_ptr<tester::Result> guard(r);
    g.checkBusy = false;
    if (g.conn != CS_ON || serial != g.connSerial) return;
    if (r->ok) {
        if (g.checkFail || g.checkMs < 0) addLog(trf(F_LOG_CHECK, (std::wstring(tr(S_CHECK_OK)) + L", " + trf(F_RES_MS, r->ms)).c_str()));
        g.checkFail = false;
        g.checkMs = r->ms;
        SetTimer(g.hwnd, TIMER_CHECK, 120 * 1000, nullptr);
    } else {
        if (!g.checkFail) addLog(trf(F_LOG_CHECK, r->error.c_str()));
        g.checkFail = true;
        g.checkErr = r->error;
        g.checkMs = -1;
        SetTimer(g.hwnd, TIMER_CHECK, 20 * 1000, nullptr);
    }
    redraw();
}

static void importClipboard() {
    std::wstring clip = plat::clipboardText(g.hwnd);
    std::string ctext = plat::toUtf8(clip);
    std::vector<std::string> found = links::extract(ctext);
    if (!clip.empty()) SecureZeroMemory(&clip[0], clip.size() * sizeof(wchar_t));
    if (found.empty()) {
        size_t a = ctext.find_first_not_of(" \t\r\n"), b = ctext.find_last_not_of(" \t\r\n");
        std::string t = a == std::string::npos ? "" : ctext.substr(a, b - a + 1);
        if (!ctext.empty()) SecureZeroMemory(&ctext[0], ctext.size());
        if (isSubUrl(t)) { addSubscription(t); SecureZeroMemory(&t[0], t.size()); return; }
        showToast(tr(M_NO_LINKS), true);
        return;
    }
    if (!ctext.empty()) SecureZeroMemory(&ctext[0], ctext.size());
    int added = 0, skipped = 0;
    for (auto& l : found) {
        bool dup = false;
        for (auto& p : g.profiles) if (p.link == l) dup = true;
        if (dup) { ++skipped; continue; }
        Profile p;
        p.link = l;
        deriveProfile(p);
        if (!p.valid) { ++skipped; continue; }
        p.name = cleanName(plat::fromUtf8(p.fragment));
        if (p.name.empty()) p.name = trf(F_DEFAULT_NAME, (int)g.profiles.size() + 1);
        g.profiles.push_back(p);
        ++added;
    }
    if (added) {
        if (g.activeProfile < 0) g.activeProfile = (int)g.profiles.size() - added;
        saveProfiles();
        g.listScroll = 1e9f;   // show the new rows (clamped in layout)
        showToast(skipped ? trf(F_ADDED_SKIP, added, skipped) : trf(F_ADDED, added));
    } else {
        showToast(tr(M_ALREADY), true);
    }
    // the plain links aren't needed in this process any longer
    for (auto& l : found) if (!l.empty()) SecureZeroMemory(&l[0], l.size());
    redraw();
}

static void deleteProfile(int i) {
    if (i < 0 || i >= (int)g.profiles.size()) return;
    bool wasActive = i == g.activeProfile;
    if (!g.profiles[i].link.empty()) SecureZeroMemory(&g.profiles[i].link[0], g.profiles[i].link.size());
    g.profiles.erase(g.profiles.begin() + i);
    g.confirmDel = -1;
    if (g.editTarget == EDIT_PROFILE && g.editIndex == i) g.editIndex = -1;
    if (g.profiles.empty()) {
        g.activeProfile = -1;
        if (wasActive && g.conn != CS_OFF) disconnect();
    } else if (wasActive) {
        g.activeProfile = std::min(i, (int)g.profiles.size() - 1);
        reconnect();
    } else if (i < g.activeProfile) {
        --g.activeProfile;
    }
    saveProfiles();
    updateTray();
    redraw();
}

static void startRename(int i) {
    if (i < 0 || i >= (int)g.profiles.size()) return;
    g.editTarget = EDIT_PROFILE;
    g.editIndex = i;
    g.editBuf = g.profiles[i].name;
    g.editAll = true;
    g.confirmDel = -1;
    redraw();
}

static void selectRoute(const std::string& key, bool apply = true) {
    if (key == g.route) return;
    g.route = key;
    regSetStr(L"Route", key);
    loadList(true);
    if (apply) reconnect();
    redraw();
}

static void startRouteRename() {
    if (builtinSel() >= 0) return;
    g.editTarget = EDIT_ROUTE;
    g.editIndex = 0;
    g.editBuf = userSel();
    g.editAll = true;
    redraw();
}

static void endRename(bool apply) {
    if (g.editIndex < 0) return;
    if (g.editTarget == EDIT_FIELD) {   // fields keep their text; Enter / "Add" submits
        if (g.editIndex < FLD_COUNT) g.fieldBuf[g.editIndex] = g.editBuf;
        g.editIndex = -1;
        redraw();
        return;
    }
    if (g.editTarget == EDIT_SUB) {
        int i = g.editIndex;
        g.editIndex = -1;
        if (apply && i >= 0 && i < (int)g.subs.size()) {
            std::wstring n = cleanName(g.editBuf);
            if (!n.empty() && n != g.subs[i].title) {
                g.subs[i].title = n;
                g.subs[i].named = true;
                saveProfiles();
                updateTray();
            }
        }
        redraw();
        return;
    }
    if (g.editTarget == EDIT_ROUTE) {
        std::wstring oldName = userSel();
        std::wstring n = sanitizeListName(g.editBuf);
        g.editIndex = -1;
        if (apply && !n.empty() && n != oldName && !oldName.empty()) {
            if (_wcsicmp(n.c_str(), oldName.c_str()) != 0 && plat::fileExists(listPath(n))) {
                showToast(tr(M_LIST_EXISTS), true);
            } else if (MoveFileExW(listPath(oldName).c_str(), listPath(n).c_str(), 0)) {
                g.route = "u:" + plat::toUtf8(n);
                regSetStr(L"Route", g.route);
                scanLists();
            }
        }
        redraw();
        return;
    }
    if (apply && g.editIndex < (int)g.profiles.size()) {
        std::wstring n = cleanName(g.editBuf);
        if (!n.empty() && n != g.profiles[g.editIndex].name) {
            g.profiles[g.editIndex].name = n;
            saveProfiles();
            updateTray();
        }
    }
    g.editIndex = -1;
    redraw();
}

// New list (empty, or a copy of the selected one), selected and renamed in place.
static void newList(bool duplicate) {
    std::string content;
    std::wstring name;
    int b = builtinSel();
    if (duplicate && b < 0) {
        plat::readFile(listPath(userSel()), content);
        name = uniqueListName(userSel());
    } else {
        content = templateFor(duplicate && b >= 0 ? b : rules::BASE_BLOCKED);
        name = uniqueListName(duplicate && b >= 0 ? std::wstring(baseName(b)) : std::wstring(tr(S_NEW_LIST)));
    }
    if (!plat::writeFile(listPath(name), content)) return;
    scanLists();
    selectRoute("u:" + plat::toUtf8(name), false);
    reconnect();
    startRouteRename();
}

static void editList() {
    if (builtinSel() >= 0) return;
    plat::openInEditor(listPath(userSel()));
    showToast(tr(M_RULES_TIP));
}

static void deleteList() {
    if (builtinSel() >= 0) return;
    DeleteFileW(listPath(userSel()).c_str());
    scanLists();
    selectRoute("b:0");
}

static void loadDoc();
static void checkListChanged() {
    if (g.rulesOpen) {   // edited in Notepad meanwhile: take it, unless there are unsaved edits here
        uint64_t t = plat::fileTime(listPath(g.docName));
        if (t && t != g.docMtime && !g.docDirty) {
            loadDoc();
            loadList(true);
            if (g.conn == CS_ON || g.conn == CS_CONNECTING || g.conn == CS_RECONNECTING) {
                reconnect();
                showToast(tr(M_RULES_APPLYING));
            }
            redraw();
        }
        return;
    }
    if (builtinSel() >= 0) return;
    uint64_t t = plat::fileTime(listPath(userSel()));
    if (t == g.listMtime) return;
    loadList(true);
    if (g.conn == CS_ON || g.conn == CS_CONNECTING) {
        reconnect();
        if (g.toast.empty() || !g.toastError) showToast(tr(M_LIST_APPLIED));
    }
}

static void closeMenu();

// --- rules editor ---------------------------------------------------------------
// The format help from the file template (its comment lines), kept on top of saved lists.
static std::string listHeader() {
    std::string t = plat::toUtf8(tr(ROUTING_TEMPLATE)), out;
    size_t pos = 0;
    while (pos < t.size()) {
        size_t e = t.find('\n', pos);
        if (e == std::string::npos) e = t.size();
        std::string l = t.substr(pos, e - pos);
        if (!l.empty() && l[0] == '#') out += l + "\n";
        pos = e + 1;
    }
    return out;
}

// Edits stay in memory until "Save".
static void saveDoc() {
    g.docDirty = true;
    redraw();
}

static bool writeDocFile() {
    std::wstring p = listPath(g.docName);
    if (!plat::writeFile(p, rules::writeDoc(g.doc, listHeader()))) { showToast(p, true); return false; }
    g.docMtime = plat::fileTime(p);
    return true;
}

static bool addApp(const std::string& raw, bool quiet) {
    std::string a = rules::appName(raw);
    if (a.empty()) { if (!quiet) showToast(tr(M_APP_BAD), true); return false; }
    if (appInDoc(plat::fromUtf8(a))) { if (!quiet) showToast(tr(M_RULE_DUP), true); return false; }
    g.doc.apps.push_back(a);
    saveDoc();
    return true;
}

static void toggleApp(const std::wstring& name) {
    std::wstring n = lowerW(name);
    for (size_t i = 0; i < g.doc.apps.size(); ++i) {
        if (lowerW(plat::fromUtf8(g.doc.apps[i])) == n) {
            g.doc.apps.erase(g.doc.apps.begin() + i);
            saveDoc();
            return;
        }
    }
    addApp(plat::toUtf8(name), false);
}

static std::string trimA(const std::string& s) {
    size_t a = 0, b = s.size();
    while (a < b && isspace((unsigned char)s[a])) ++a;
    while (b > a && isspace((unsigned char)s[b - 1])) --b;
    return s.substr(a, b - a);
}

static bool addRuleLine(int sec, const std::string& raw, bool quiet) {
    if (sec < 0 || sec >= rules::ACT_COUNT) return false;
    std::string l = trimA(raw);
    if (l.empty() || l[0] == '#') return false;
    if (!rules::validRule(l)) { if (!quiet) showToast(trf(F_RULE_BAD, plat::fromUtf8(l).c_str()), true); return false; }
    for (auto& x : g.doc.lines[sec]) if (x == l) { if (!quiet) showToast(tr(M_RULE_DUP), true); return false; }
    g.doc.lines[sec].push_back(l);
    saveDoc();
    return true;
}

static void submitField(int id) {
    bool editing = g.editTarget == EDIT_FIELD && g.editIndex == id;
    std::string t = trimA(plat::toUtf8(editing ? g.editBuf : g.fieldBuf[id]));
    if (t.empty()) return;
    bool ok = false;
    if (id == FLD_APP) ok = addApp(t, false);
    else if (id >= FLD_PROXY && id <= FLD_BLOCK) ok = addRuleLine(id - FLD_PROXY, t, false);
    if (ok) {
        g.fieldBuf[id].clear();
        if (editing) g.editBuf.clear();
    }
    redraw();
}

// Several lines pasted into a rules field: each one becomes a rule.
static void pasteRules(int sec, const std::wstring& text) {
    int added = 0, skipped = 0;
    size_t p = 0;
    std::string all = plat::toUtf8(text);
    while (p <= all.size()) {
        size_t e = all.find('\n', p);
        if (e == std::string::npos) e = all.size();
        std::string l = trimA(all.substr(p, e - p));
        p = e + 1;
        if (l.empty() || l[0] == '#') continue;
        if (addRuleLine(sec, l, true)) ++added; else ++skipped;
    }
    showToast(trf(F_ADDED_SKIP, added, skipped), added == 0);
}

static void deleteRow(int code) {
    int kind = code / ROW_MUL, i = code % ROW_MUL;
    std::vector<std::string>* v = kind < rules::ACT_COUNT ? &g.doc.lines[kind]
                                : kind == ROW_APPS ? &g.doc.apps : kind == ROW_OTHER ? &g.doc.other : nullptr;
    if (!v || i < 0 || i >= (int)v->size()) return;
    v->erase(v->begin() + i);
    saveDoc();
}

static void startField(int id) {
    if (g.editIndex >= 0) endRename(true);
    g.editTarget = EDIT_FIELD;
    g.editIndex = id;
    g.editBuf = g.fieldBuf[id];
    g.editAll = false;
    redraw();
}

static void releaseProcs() {
    for (auto& p : g.procs) SafeRelease(p.bmp);
    g.procs.clear();
}

static void loadDoc() {
    std::wstring p = listPath(g.docName);
    std::string text;
    plat::readFile(p, text);
    rules::parseDoc(text, g.doc);
    g.docMtime = plat::fileTime(p);
}

static void openRules() {
    closeMenu();
    endRename(true);
    int b = builtinSel();
    if (b >= 0) {   // presets aren't files: edit a copy (same behaviour, so no reconnect)
        rules::Doc d;
        d.base = b;
        std::wstring name = uniqueListName(baseName(b));
        if (!plat::writeFile(listPath(name), rules::writeDoc(d, listHeader()))) return;
        scanLists();
        selectRoute("u:" + plat::toUtf8(name), false);
        showToast(trf(F_PRESET_COPY, name.c_str()));
    }
    g.docName = userSel();
    loadDoc();
    g.docDirty = false;
    g.pageScroll = 0;
    for (auto& f : g.fieldBuf) f.clear();
    g.rulesOpen = true;
    g.appsOpen = false;
    g.settingsOpen = false;
    g.pageScroll = 0;
    g.showTip = false;
    redraw();
}

static void leaveRules() {
    endRename(true);
    closeMenu();
    g.rulesOpen = g.appsOpen = false;
    g.docDirty = false;
    releaseProcs();
    redraw();
}

static void saveRules() {
    endRename(true);
    if (g.docDirty && !writeDocFile()) return;
    bool changed = g.docDirty;
    leaveRules();
    if (!changed) return;
    loadList(true);
    if (g.conn == CS_ON || g.conn == CS_CONNECTING || g.conn == CS_RECONNECTING) {
        reconnect();
        showToast(tr(M_RULES_APPLYING));
    } else {
        showToast(tr(M_RULES_SAVED));
    }
}

static void cancelRules() { leaveRules(); }

// Back / Esc: nothing changed -> leave; otherwise ask for Save or Cancel.
static void closeRules() {
    if (!g.rulesOpen) return;
    if (g.docDirty) { showToast(tr(M_UNSAVED), true); return; }
    leaveRules();
}

#ifndef NR_NO_PICKER
// --- running-apps picker ------------------------------------------------------------
// HICON -> premultiplied BGRA: drawn on black and on white, alpha from the difference
// (works for old icons without an alpha channel too).
static std::vector<uint32_t> iconPixels(HICON ic, int sz) {
    std::vector<uint32_t> out;
    BITMAPINFO bi = {};
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = sz;
    bi.bmiHeader.biHeight = -sz;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    HDC dc = CreateCompatibleDC(nullptr);
    void *pb = nullptr, *pw = nullptr;
    HBITMAP hb = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &pb, nullptr, 0);
    HBITMAP hw = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &pw, nullptr, 0);
    if (dc && hb && hw && pb && pw) {
        memset(pb, 0x00, (size_t)sz * sz * 4);
        memset(pw, 0xFF, (size_t)sz * sz * 4);
        HGDIOBJ old = SelectObject(dc, hb);
        DrawIconEx(dc, 0, 0, ic, sz, sz, 0, nullptr, DI_NORMAL);
        SelectObject(dc, hw);
        DrawIconEx(dc, 0, 0, ic, sz, sz, 0, nullptr, DI_NORMAL);
        SelectObject(dc, old);
        GdiFlush();
        const uint32_t* b = (const uint32_t*)pb;
        const uint32_t* w = (const uint32_t*)pw;
        out.resize((size_t)sz * sz);
        for (size_t i = 0; i < out.size(); ++i) {
            int gb = (b[i] >> 8) & 0xFF, gw = (w[i] >> 8) & 0xFF;
            int a = 255 - (gw - gb);
            a = a < 0 ? 0 : a > 255 ? 255 : a;
            uint32_t c = b[i] & 0xFFFFFF;   // on black = already premultiplied
            out[i] = ((uint32_t)a << 24) | c;
        }
    }
    if (hb) DeleteObject(hb);
    if (hw) DeleteObject(hw);
    if (dc) DeleteDC(dc);
    return out;
}

static std::wstring fileDescription(const std::wstring& path) {
    DWORD h = 0, sz = GetFileVersionInfoSizeW(path.c_str(), &h);
    if (!sz) return L"";
    std::vector<BYTE> buf(sz);
    if (!GetFileVersionInfoW(path.c_str(), 0, sz, buf.data())) return L"";
    struct LangCp { WORD lang, cp; };
    LangCp* lc = nullptr;
    UINT n = 0;
    std::wstring key = L"\\StringFileInfo\\040904b0\\FileDescription";
    if (VerQueryValueW(buf.data(), L"\\VarFileInfo\\Translation", (void**)&lc, &n) && lc && n >= sizeof(LangCp)) {
        wchar_t k[64];
        swprintf_s(k, L"\\StringFileInfo\\%04x%04x\\FileDescription", lc[0].lang, lc[0].cp);
        key = k;
    }
    wchar_t* v = nullptr;
    UINT len = 0;
    if (!VerQueryValueW(buf.data(), key.c_str(), (void**)&v, &len) || !v || len <= 1) return L"";
    std::wstring d(v);
    while (!d.empty() && (d.back() == L' ' || d.back() == L'.')) d.pop_back();
    return d.size() > 80 ? d.substr(0, 80) : d;
}

static BOOL CALLBACK collectWindowPids(HWND h, LPARAM lp) {
    if (!IsWindowVisible(h) || GetWindow(h, GW_OWNER) || GetWindowTextLengthW(h) == 0) return TRUE;
    DWORD pid = 0;
    GetWindowThreadProcessId(h, &pid);
    ((std::vector<DWORD>*)lp)->push_back(pid);
    return TRUE;
}

// Programs with a window on screen (that's what people mean by "running apps");
// anything else can be picked as a file.
static void scanProcs() {
    HCURSOR old = SetCursor(LoadCursor(nullptr, IDC_WAIT));
    releaseProcs();
    std::vector<DWORD> pids;
    EnumWindows(collectWindowPids, (LPARAM)&pids);
    std::sort(pids.begin(), pids.end());
    pids.erase(std::unique(pids.begin(), pids.end()), pids.end());
    wchar_t wd[MAX_PATH] = {};
    GetWindowsDirectoryW(wd, MAX_PATH);
    std::wstring winDir = lowerW(std::wstring(wd) + L"\\");
    std::wstring self = lowerW(plat::exePath());
    std::vector<std::wstring> seen;
    for (DWORD pid : pids) {
        if (pid == GetCurrentProcessId()) continue;
        HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
        if (!h) continue;
        wchar_t path[MAX_PATH * 2];
        DWORD len = MAX_PATH * 2;
        bool got = QueryFullProcessImageNameW(h, 0, path, &len) != FALSE;
        CloseHandle(h);
        if (!got) continue;
        std::wstring lp = lowerW(path);
        if (lp == self || std::find(seen.begin(), seen.end(), lp) != seen.end()) continue;
        if (lp.compare(0, winDir.size(), winDir) == 0) continue;   // Explorer, system dialogs
        seen.push_back(lp);
        ProcInfo p;
        p.path = path;
        size_t slash = p.path.find_last_of(L'\\');
        p.name = slash == std::wstring::npos ? p.path : p.path.substr(slash + 1);
        p.window = true;
        p.desc = fileDescription(p.path);
        SHFILEINFOW sfi = {};
        if (SHGetFileInfoW(path, 0, &sfi, sizeof(sfi), SHGFI_ICON | SHGFI_LARGEICON) && sfi.hIcon) {
            p.px = iconPixels(sfi.hIcon, 32);
            DestroyIcon(sfi.hIcon);
        }
        g.procs.push_back(std::move(p));
    }
    std::stable_sort(g.procs.begin(), g.procs.end(), [](const ProcInfo& a, const ProcInfo& b) {
        const std::wstring& x = a.desc.empty() ? a.name : a.desc;
        const std::wstring& y = b.desc.empty() ? b.name : b.desc;
        return CompareStringEx(LOCALE_NAME_USER_DEFAULT, NORM_IGNORECASE, x.c_str(), -1, y.c_str(), -1,
                               nullptr, nullptr, 0) == CSTR_LESS_THAN;
    });
    SetCursor(old);
    redraw();
}

#else
static void scanProcs() { releaseProcs(); redraw(); }   // test build: no window/program scan
#endif

static void openPicker() {
    endRename(true);
    closeMenu();
    g.rulesScroll = g.pageScroll;
    g.pageScroll = 0;
    g.fieldBuf[FLD_FILTER].clear();
    scanProcs();
    g.appsOpen = true;
    startField(FLD_FILTER);   // type to search right away
}

static void closePicker() {
    endRename(true);
    closeMenu();
    g.appsOpen = false;
    releaseProcs();
    g.pageScroll = g.rulesScroll;
    redraw();
}

#ifndef NR_NO_BROWSE
static void browseApp() {
    endRename(true);
    wchar_t file[MAX_PATH * 2] = L"";
    std::wstring filter = std::wstring(tr(L_PROGRAMS)) + L" (*.exe)";
    filter.push_back(L'\0');
    filter += L"*.exe";
    filter.push_back(L'\0');
    filter.push_back(L'\0');
    OPENFILENAMEW ofn = {};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = g.hwnd;
    ofn.lpstrFilter = filter.c_str();
    ofn.lpstrFile = file;
    ofn.nMaxFile = MAX_PATH * 2;
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY | OFN_NOCHANGEDIR | OFN_DONTADDTORECENT;
    if (GetOpenFileNameW(&ofn)) addApp(plat::toUtf8(file), false);
}

#else
static void browseApp() {}
#endif

// --- dropdown menus -------------------------------------------------------------
enum { RA_NEW = 1, RA_DUP, RA_RENAME, RA_EDIT, RA_DELETE, RA_FOLDER, RA_TEXT };

static void openMenu(int kind, const D2D1_RECT_F& anchor) {
    g.menu = kind;
    g.menuAnchor = anchor;
    g.menuConfirm = false;
    g.menuItems.clear();
    g.showTip = false;
    auto item = [&](const std::wstring& t, int v, bool check = false, bool enabled = true) {
        MenuItem m; m.text = t; m.value = v; m.check = check; m.enabled = enabled;
        g.menuItems.push_back(m);
    };
    auto sep = [&]() { MenuItem m; m.sep = true; g.menuItems.push_back(m); };
    if (kind == MENU_ROUTES) {
        scanLists();
        int b = builtinSel();
        for (int i = 0; i < 3; ++i) item(baseName(i), i, b == i);
        if (!g.userLists.empty()) sep();
        std::wstring cur = userSel();
        for (size_t i = 0; i < g.userLists.size(); ++i) item(g.userLists[i], 100 + (int)i, b < 0 && g.userLists[i] == cur);
    } else if (kind == MENU_SETTING) {
        std::vector<std::wstring> c = choices(g.menuSetting);
        int cur = getSetting(g.menuSetting);
        for (size_t i = 0; i < c.size(); ++i) item(c[i], (int)i, (int)i == cur);
    } else if (kind == MENU_RULE) {
        if (g.menuSetting == 0) for (int i = 0; i < rules::BASE_COUNT; ++i) item(baseName(i), i, i == g.doc.base);
        else {
            const int ids[] = { C_APPS_ALL, C_APPS_EXCEPT, C_APPS_ONLY };
            for (int i = 0; i < 3; ++i) item(tr(ids[i]), i, i == g.doc.appMode);
        }
    } else if (kind == MENU_TEST) {
        item(tr(MT_PING), tester::PING);
        item(tr(MT_SPEED), tester::SPEED);
    } else if (kind == MENU_TEST_ALL) {
        bool busy = !g.testQueue.empty() || g.testsRunning > 0;
        item(tr(MT_PING_ALL), tester::PING);
        item(tr(MT_SPEED_ALL), tester::SPEED);
        item(tr(MT_PICK_BEST), 12, false, !g.pick.on);
        sep();
        item(tr(MT_STOP), 10, false, !g.testQueue.empty());
        item(tr(MT_CLEAR), 11, false, !g.tests.empty() || busy);
    } else if (kind == MENU_CAT) {
        for (int i = 0; i < countOf(kCats); ++i) item(kCats[i].name ? kCats[i].name : tr(kCats[i].nameId), i);
    } else {
        bool user = builtinSel() < 0;
        item(tr(MA_NEW), RA_NEW);
        item(tr(MA_DUP), RA_DUP);
        sep();
        item(tr(MA_EDIT), RA_EDIT);
        item(tr(MA_TEXT), RA_TEXT, false, user);
        item(tr(MA_RENAME), RA_RENAME, false, user);
        item(tr(MA_DELETE), RA_DELETE, false, user);
        sep();
        item(tr(MA_FOLDER), RA_FOLDER);
    }
    redraw();
}

static void closeMenu() {
    if (g.menu == MENU_NONE) return;
    g.menu = MENU_NONE;
    g.menuConfirm = false;
    redraw();
}

static void onMenuItem(int index) {
    if (index < 0 || index >= (int)g.menuItems.size()) return;
    MenuItem it = g.menuItems[index];
    if (it.sep || !it.enabled) return;
    int kind = g.menu;
    if (kind == MENU_ROUTE_ACT && it.value == RA_DELETE && !g.menuConfirm) {
        g.menuConfirm = true;           // second click deletes
        g.menuItems[index].text = tr(MA_DELETE_Q);
        g.menuItems[index].danger = true;
        redraw();
        return;
    }
    closeMenu();
    if (kind == MENU_SETTING) { setSetting(g.menuSetting, it.value); return; }
    if (kind == MENU_RULE) {
        int& field = g.menuSetting == 0 ? g.doc.base : g.doc.appMode;
        if (field != it.value) { field = it.value; saveDoc(); }
        return;
    }
    if (kind == MENU_TEST) {
        if (g.menuSetting >= 0 && g.menuSetting < (int)g.profiles.size()) {
            queueTest(g.profiles[g.menuSetting], it.value);
            pumpTests();
        }
        return;
    }
    if (kind == MENU_TEST_ALL) {
        if (it.value == 12) {
            std::vector<std::string> all;
            for (auto& p : g.profiles) if (p.valid) all.push_back(p.link);
            startAutoPick(all, true, false);
        } else if (it.value == 10) stopTests();
        else if (it.value == 11) clearTests();
        else testAll(it.value);
        return;
    }
    if (kind == MENU_CAT) {
        if (it.value < 0 || it.value >= countOf(kCats)) return;
        std::string all = kCats[it.value].lines;
        int added = 0;
        size_t p = 0;
        while (p <= all.size()) {
            size_t e = all.find('\n', p);
            if (e == std::string::npos) e = all.size();
            if (addRuleLine(g.menuSetting, all.substr(p, e - p), true)) ++added;
            p = e + 1;
        }
        if (!added) showToast(tr(M_RULE_DUP), true);
        return;
    }
    if (kind == MENU_ROUTES) {
        if (it.value < 3) selectRoute("b:" + std::to_string(it.value));
        else if (it.value - 100 < (int)g.userLists.size()) selectRoute("u:" + plat::toUtf8(g.userLists[it.value - 100]));
        return;
    }
    switch (it.value) {
        case RA_NEW:    newList(false); break;
        case RA_DUP:    newList(true); break;
        case RA_RENAME: startRouteRename(); break;
        case RA_EDIT:   openRules(); break;
        case RA_TEXT:   editList(); break;
        case RA_DELETE: deleteList(); break;
        case RA_FOLDER: plat::openFolder(routingDir()); break;
    }
}

static void togglePower() {
    if (g.conn == CS_OFF) connect();
    else if (g.conn != CS_STOPPING) disconnect();
}

static void quitApp() {
    g.quitting = true;
    if (IsWindowVisible(g.hwnd)) saveWindowState();
    ShowWindow(g.hwnd, SW_HIDE);
    disconnect();
    // let the cores finish their clean shutdown (routes, filters) before we go
    ULONGLONG until = GetTickCount64() + 6000;
    while (g.stopsPending > 0 && GetTickCount64() < until) {
        MSG msg;
        while (PeekMessageW(&msg, nullptr, WM_STOP_DONE, WM_STOP_DONE, PM_REMOVE)) onStopDone(msg.wParam);
        if (g.stopsPending > 0) Sleep(20);
    }
    removeTray();
    DestroyWindow(g.hwnd);
}

// Tray menu: servers and routing lists as submenus, so a long list stays tidy.
static void showTrayMenu(int x, int y) {
    enum { CMD_OPEN = 1, CMD_POWER, CMD_EXIT, CMD_SERVER = 1000, CMD_ROUTE_B = 3000, CMD_ROUTE_U = 3100 };
    HMENU m = CreatePopupMenu();
    AppendMenuW(m, MF_STRING, CMD_OPEN, tr(TR_OPEN));
    AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
    bool on = g.conn != CS_OFF;
    AppendMenuW(m, MF_STRING | (activeProf() || on ? 0 : MF_GRAYED), CMD_POWER, on ? tr(TR_DISCONNECT) : tr(TR_CONNECT));
    if (!g.profiles.empty()) {
        HMENU srv = CreatePopupMenu();
        bool first = true;
        int lastSub = -2;
        std::vector<std::pair<int, int>> order;   // (group, profile)
        for (size_t i = 0; i < g.profiles.size(); ++i) {
            int s = -1;
            for (size_t k = 0; k < g.subs.size(); ++k) if (g.subs[k].id == g.profiles[i].sub) s = (int)k;
            order.push_back({ s, (int)i });
        }
        std::stable_sort(order.begin(), order.end(), [](const std::pair<int, int>& a, const std::pair<int, int>& b) { return a.first < b.first; });
        for (auto& o : order) {
            if (o.second >= 500) break;
            if (o.first != lastSub && o.first >= 0) {   // a caption for each subscription
                if (!first) AppendMenuW(srv, MF_SEPARATOR, 0, nullptr);
                AppendMenuW(srv, MF_STRING | MF_GRAYED, 0, g.subs[o.first].title.c_str());
            }
            lastSub = o.first;
            first = false;
            AppendMenuW(srv, MF_STRING | (o.second == g.activeProfile ? MF_CHECKED : 0), CMD_SERVER + (UINT)o.second,
                        g.profiles[o.second].name.c_str());
        }
        AppendMenuW(m, MF_POPUP, (UINT_PTR)srv, tr(S_SERVERS));
    }
    {
        scanLists();
        HMENU rt = CreatePopupMenu();
        int b = builtinSel();
        for (int i = 0; i < 3; ++i) AppendMenuW(rt, MF_STRING | (b == i ? MF_CHECKED : 0), CMD_ROUTE_B + i, baseName(i));
        if (!g.userLists.empty()) AppendMenuW(rt, MF_SEPARATOR, 0, nullptr);
        std::wstring cur = userSel();
        for (size_t i = 0; i < g.userLists.size() && i < 200; ++i)
            AppendMenuW(rt, MF_STRING | (b < 0 && g.userLists[i] == cur ? MF_CHECKED : 0), CMD_ROUTE_U + (UINT)i, g.userLists[i].c_str());
        AppendMenuW(m, MF_POPUP, (UINT_PTR)rt, tr(S_ROUTING));
    }
    AppendMenuW(m, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(m, MF_STRING, CMD_EXIT, tr(TR_EXIT));
    SetMenuDefaultItem(m, CMD_OPEN, FALSE);
    SetForegroundWindow(g.hwnd);
    UINT cmd = (UINT)TrackPopupMenu(m, TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_NONOTIFY, x, y, 0, g.hwnd, nullptr);
    PostMessageW(g.hwnd, WM_NULL, 0, 0);
    DestroyMenu(m);   // submenus go with it
    if (cmd == CMD_OPEN) showMain();
    else if (cmd == CMD_POWER) togglePower();
    else if (cmd == CMD_EXIT) quitApp();
    else if (cmd >= CMD_SERVER && cmd < CMD_SERVER + 500) {
        setActive((int)cmd - CMD_SERVER);
        if (g.conn == CS_OFF) connect();
    } else if (cmd >= CMD_ROUTE_B && cmd < CMD_ROUTE_B + 3) {
        selectRoute("b:" + std::to_string(cmd - CMD_ROUTE_B));
    } else if (cmd >= CMD_ROUTE_U && cmd < CMD_ROUTE_U + 200 && cmd - CMD_ROUTE_U < g.userLists.size()) {
        selectRoute("u:" + plat::toUtf8(g.userLists[cmd - CMD_ROUTE_U]));
    }
}

// Everything needed to diagnose a problem, in one file, with secrets masked.
static void saveReport() {
    std::string r;
    auto line = [&](const std::string& k, const std::string& v) { r += k + ": " + v + "\r\n"; };
    auto num = [](int v) { return std::to_string(v); };
    r += "NineRay diagnostic report\r\n=========================\r\n";
    line("NineRay", NINERAY_VERSION);
    line("Windows build", num((int)g.build));
    line("Elevated", g.elevated ? "yes" : "no");
    line("Xray", g.xrayVer.empty() ? "-" : g.xrayVer);
    line("sing-box", g.sbVer.empty() ? "-" : g.sbVer);
    line("Rule lists", plat::toUtf8(g.rulesDate));
    r += "\r\n[settings]\r\n";
    line("tun", num(g.tun)); line("ipv6", num(g.ipv6)); line("leakProtect", num(g.leakProtect));
    line("blockAds", num(g.blockAds)); line("fakeip", num(g.fakeip)); line("mux", num(g.mux));
    line("fragment", num(g.fragment)); line("mtu", num(kMtu[std::max(0, std::min(g.mtuIdx, countOf(kMtu) - 1))]));
    line("stack", num(g.stack)); line("dnsRemote", netopts::remoteDns(netOpts()).ip);
    line("dnsDirect", netopts::directDns(netOpts()).ip);
    line("hy2", num(netOpts().hy2Up) + "/" + num(netOpts().hy2Down) + " Mbit/s, hop " + num(netOpts().hy2Hop) + " s");
    line("logLevel", num(g.logLevel)); line("singboxConfigFile", num(g.sbViaFile));
    line("routing", g.route);
    line("state", num(g.conn) + (g.lastError.empty() ? "" : " / " + plat::toUtf8(g.lastError)));

    const Profile* p = activeProf();
    std::vector<std::string> secrets;
    std::string cfg, perr;
    int engine = 0;
    if (p) {
        line("server", plat::toUtf8(p->summary));
        if (builtinSel() < 0) {
            std::string list;
            plat::readFile(listPath(userSel()), list);
            r += "\r\n[routing list]\r\n" + list + "\r\n";
        }
        if (buildConfig(p, engine, cfg, secrets, perr)) {
            for (auto& sec : secrets) {
                if (sec.size() < 3) continue;
                size_t pos = 0;
                while ((pos = cfg.find(sec, pos)) != std::string::npos) { cfg.replace(pos, sec.size(), "***"); pos += 3; }
            }
            r += "\r\n[" + std::string(engine == core::ENG_SINGBOX ? "sing-box" : "xray") + " config, secrets masked]\r\n" + cfg + "\r\n";
        } else {
            line("config error", perr);
        }
    }
    r += "\r\n[log]\r\n";
    size_t from = g.log.size() > 600 ? g.log.size() - 600 : 0;
    for (size_t i = from; i < g.log.size(); ++i) r += plat::toUtf8(g.log[i]) + "\r\n";

    SYSTEMTIME st;
    GetLocalTime(&st);
    wchar_t name[64];
    swprintf_s(name, L"report-%04u%02u%02u-%02u%02u%02u.txt", st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
    std::wstring path = plat::join(logsDir(), name);
    if (plat::writeFile(path, "\xEF\xBB\xBF" + r)) {
        showToast(tr(M_REPORT_SAVED));
        plat::showInExplorer(path);
    }
}

static void closeSettings() { if (g.settingsOpen) { g.settingsOpen = false; closeMenu(); redraw(); } }


static void onButton(const Button& b) {
    if (b.group != GRP_LIST && g.confirmDel >= 0 && b.id != BID_DELETE) g.confirmDel = -1;
    if (g.confirmSub >= 0 && b.id != BID_SUB_DEL) g.confirmSub = -1;
    switch (b.id) {
        case BID_SETTINGS: g.settingsOpen = true; g.pageScroll = 0; g.showTip = false; closeMenu(); endRename(true); break;
        case BID_BACK:
            if (g.appsOpen) closePicker();
            else if (g.rulesOpen) closeRules();
            else closeSettings();
            break;
        case BID_TEST:
        case BID_TEST_ALL: {
            int kind = b.id == BID_TEST ? MENU_TEST : MENU_TEST_ALL;
            if (g.menu == kind && (b.id == BID_TEST_ALL || g.menuSetting == b.index)) closeMenu();
            else { g.menuSetting = b.index; openMenu(kind, b.rect); }
            break;
        }
        case BID_GROUP:
            if (b.index >= 0 && b.index < (int)g.subs.size()) {
                g.subs[b.index].collapsed = !g.subs[b.index].collapsed;
                saveProfiles();
            }
            break;
        case BID_SUB_RENAME:
            if (b.index >= 0 && b.index < (int)g.subs.size()) {
                endRename(true);
                g.editTarget = EDIT_SUB;
                g.editIndex = b.index;
                g.editBuf = g.subs[b.index].title;
                g.editAll = true;
            }
            break;
        case BID_SUB_REFRESH:
            if (b.index >= 0 && b.index < (int)g.subs.size()) fetchSub(g.subs[b.index], true);
            break;
        case BID_SUB_DEL:
            if (g.confirmSub == b.index) deleteSub(b.index);
            else { g.confirmSub = b.index; SetTimer(g.hwnd, TIMER_CONFIRM, 3500, nullptr); }
            break;
        case BID_FIELD:      startField(b.index); break;
        case BID_RULE_ADD:   submitField(b.index); break;
        case BID_RULE_DEL:   deleteRow(b.index); break;
        case BID_RULE_COMBO:
        case BID_RULE_CAT: {
            int kind = b.id == BID_RULE_COMBO ? MENU_RULE : MENU_CAT;
            if (g.menu == kind && g.menuSetting == b.index) closeMenu();
            else { g.menuSetting = b.index; openMenu(kind, b.rect); }
            break;
        }
        case BID_APPS_RUNNING: openPicker(); break;
        case BID_APPS_BROWSE:  browseApp(); break;
        case BID_RULES_TEXT:
            if (g.docDirty) showToast(tr(M_SAVE_FIRST), true);
            else plat::openInEditor(listPath(g.docName));
            break;
        case BID_RULES_SAVE:   saveRules(); break;
        case BID_RULES_CANCEL: cancelRules(); break;
        case BID_PROC:
            if (b.index >= 0 && b.index < (int)g.procs.size()) toggleApp(g.procs[b.index].name);
            break;
        case BID_PICK_REFRESH: scanProcs(); break;
        case BID_TUN:
            g.tun = !g.tun;
            regSet(L"Tun", g.tun ? 1u : 0u);
            reconnect();
            break;
        case BID_SET_TOGGLE: setSetting(b.index, getSetting(b.index) ? 0 : 1); break;
        case BID_SET_COMBO:
            if (g.menu == MENU_SETTING && g.menuSetting == b.index) closeMenu();
            else { g.menuSetting = b.index; openMenu(MENU_SETTING, b.rect); }
            break;
        case BID_SET_ACTION:
            if (b.index == SA_REPORT) saveReport();
            else if (b.index == SA_LOGDIR) plat::openFolder(logsDir());
            else if (b.index == SA_CHECKUPD) updateAll(true);
            break;
        case BID_POWER:    togglePower(); break;
        case BID_ROUTE:
            if (g.menu == MENU_ROUTES) closeMenu(); else openMenu(MENU_ROUTES, b.rect);
            break;
        case BID_ROUTE_MORE:
            if (g.menu == MENU_ROUTE_ACT) closeMenu(); else openMenu(MENU_ROUTE_ACT, b.rect);
            break;
        case BID_MENU_ITEM: onMenuItem(b.index); break;
        case BID_PASTE:    importClipboard(); break;
        case BID_PROFILE:
            if (g.editIndex >= 0 && !(g.editTarget == EDIT_PROFILE && g.editIndex == b.index)) endRename(true);
            g.confirmDel = -1;
            setActive(b.index);
            break;
        case BID_RENAME:   startRename(b.index); break;
        case BID_DELETE:
            if (g.confirmDel == b.index) deleteProfile(b.index);
            else { g.confirmDel = b.index; SetTimer(g.hwnd, TIMER_CONFIRM, 3500, nullptr); }
            break;
        case BID_LOG:      g.logOn = !g.logOn; g.logScroll = 0; break;
        case BID_LOG_CLOSE: g.logOn = false; break;
        case BID_UPDATE:   updateAll(true); break;
        default: break;
    }
    redraw();
}

// ---------------------------------------------------------------------------
// Input
// ---------------------------------------------------------------------------
static const Button* buttonAt(float x, float y) {
    bool inMenu = g.menu != MENU_NONE && hasRect(g.menuRect) && ptIn(g.menuRect, x, y);
    for (auto it = g.buttons.rbegin(); it != g.buttons.rend(); ++it) {
        const Button& b = *it;
        if (b.id == BID_NONE || !ptIn(b.rect, x, y)) continue;
        if (inMenu && b.group != GRP_MENU) continue;
        if (b.group == GRP_PAGE && !ptIn(g.pageRect, x, y)) continue;
        if (b.group == GRP_LIST && !ptIn(g.listRect, x, y)) continue;
        if (b.id == BID_POWER) {   // round
            float dx = x - g.powerC.x, dy = y - g.powerC.y;
            if (dx * dx + dy * dy > g.powerR * g.powerR) continue;
        }
        return &b;
    }
    return nullptr;
}

static void mouseDip(LPARAM lp, float& x, float& y) {
    x = toDip(GET_X_LPARAM(lp));
    y = toDip(GET_Y_LPARAM(lp));
}

static void setHot(int key) {
    if (key == g.hotKey) return;
    g.hotKey = key;
    g.showTip = false;
    KillTimer(g.hwnd, TIMER_TIP);
    if (key) SetTimer(g.hwnd, TIMER_TIP, 450, nullptr);
    redraw();
}

static void updateHover(float x, float y) {
    const Button* b = buttonAt(x, y);
    setHot(b ? b->key() : 0);
}

static void moveSelection(int d) {
    std::vector<int> order;
    for (auto& e : listEntries()) if (!e.header) order.push_back(e.prof);
    if (order.empty()) return;
    int pos = -1;
    for (size_t k = 0; k < order.size(); ++k) if (order[k] == g.activeProfile) pos = (int)k;
    pos = pos < 0 ? 0 : std::max(0, std::min((int)order.size() - 1, pos + d));
    setActive(order[pos]);
}

static size_t editMax() { return g.editTarget == EDIT_FIELD ? 400 : 64; }

static bool editKey(WPARAM k) {
    if (g.editIndex < 0) return false;
    bool ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
    if (g.editTarget == EDIT_FIELD) {
        if (k == VK_RETURN) { submitField(g.editIndex); return true; }
        if (ctrl && k == 'V' && g.editIndex >= FLD_PROXY && g.editIndex <= FLD_BLOCK) {
            std::wstring c = plat::clipboardText(g.hwnd);
            if (c.find(L'\n') != std::wstring::npos) { pasteRules(g.editIndex - FLD_PROXY, c); return true; }
        }
    }
    if (k == VK_RETURN) endRename(true);
    else if (k == VK_ESCAPE) endRename(false);
    else if (ctrl && k == 'A') { g.editAll = true; redraw(); }
    else if (ctrl && k == 'V') {
        std::wstring c = plat::clipboardText(g.hwnd);
        c = c.substr(0, c.find_first_of(L"\r\n"));
        if (g.editAll) { g.editBuf.clear(); g.editAll = false; }
        g.editBuf += c;
        if (g.editBuf.size() > editMax()) g.editBuf.resize(editMax());
        if (g.editTarget == EDIT_FIELD && g.editIndex == FLD_FILTER) g.pageScroll = 0;
        redraw();
    } else if (k == VK_DELETE && g.editAll) { g.editBuf.clear(); g.editAll = false; redraw(); }
    return true;
}

static void onKey(WPARAM k) {
    bool ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
    if (pageOpen()) {   // pages only know Esc / F5
        if (k == VK_ESCAPE) {
            if (g.menu != MENU_NONE) closeMenu();
            else if (g.appsOpen) closePicker();
            else if (g.rulesOpen) closeRules();
            else closeSettings();
        } else if (k == VK_F5) {
            if (g.appsOpen) scanProcs();
            else if (!g.rulesOpen) updateAll(true);
        }
        return;
    }
    if (ctrl && k == 'V') { importClipboard(); return; }
    switch (k) {
        case VK_SPACE: case VK_RETURN: togglePower(); break;
        case VK_F5: updateAll(true); break;
        case VK_F2: startRename(g.activeProfile); break;
        case VK_DELETE:
            if (g.activeProfile >= 0) {
                if (g.confirmDel == g.activeProfile) deleteProfile(g.activeProfile);
                else { g.confirmDel = g.activeProfile; SetTimer(g.hwnd, TIMER_CONFIRM, 3500, nullptr); redraw(); }
            }
            break;
        case VK_UP:   moveSelection(-1); break;
        case VK_DOWN: moveSelection(+1); break;
        case 'L': g.logOn = !g.logOn; g.logScroll = 0; redraw(); break;
        case '1': case '2': case '3': selectRoute("b:" + std::to_string((int)(k - '1'))); break;
        case VK_ESCAPE:
            if (g.menu != MENU_NONE) closeMenu();
            else if (g.settingsOpen) closeSettings();
            else if (g.confirmDel >= 0) { g.confirmDel = -1; redraw(); }
            else if (g.logOn) { g.logOn = false; redraw(); }
            break;
    }
}

static void showSystemMenu(int sx, int sy) {
    HMENU m = GetSystemMenu(g.hwnd, FALSE);
    if (!m) return;
    bool zoomed = IsZoomed(g.hwnd) != FALSE;
    EnableMenuItem(m, SC_RESTORE, MF_BYCOMMAND | (zoomed ? MF_ENABLED : MF_GRAYED));
    EnableMenuItem(m, SC_MAXIMIZE, MF_BYCOMMAND | (zoomed ? MF_GRAYED : MF_ENABLED));
    EnableMenuItem(m, SC_MOVE, MF_BYCOMMAND | (zoomed ? MF_GRAYED : MF_ENABLED));
    EnableMenuItem(m, SC_SIZE, MF_BYCOMMAND | (zoomed ? MF_GRAYED : MF_ENABLED));
    int cmd = (int)TrackPopupMenu(m, TPM_RETURNCMD | TPM_RIGHTBUTTON, sx, sy, 0, g.hwnd, nullptr);
    if (cmd) PostMessageW(g.hwnd, WM_SYSCOMMAND, (WPARAM)cmd, 0);
}

static void captionAction(int code) {
    switch (code) {
        case HTMINBUTTON: ShowWindow(g.hwnd, SW_MINIMIZE); break;
        case HTMAXBUTTON: ShowWindow(g.hwnd, IsZoomed(g.hwnd) ? SW_RESTORE : SW_MAXIMIZE); break;
        case HTCLOSE:     PostMessageW(g.hwnd, WM_CLOSE, 0, 0); break;
    }
}

static void applyChrome(HWND hwnd) {
    BOOL dark = T.dark ? TRUE : FALSE;
    if (FAILED(DwmSetWindowAttribute(hwnd, kDwmDarkMode, &dark, sizeof(dark))))
        DwmSetWindowAttribute(hwnd, kDwmDarkModeOld, &dark, sizeof(dark));
    if (!g.customFrame) return;
    int corner = 2;   // DWMWCP_ROUND
    DwmSetWindowAttribute(hwnd, kDwmCornerPreference, &corner, sizeof(corner));
    if (g.build >= 22621) {
        int backdrop = 2;   // Mica
        DwmSetWindowAttribute(hwnd, kDwmSystemBackdropType, &backdrop, sizeof(backdrop));
    } else {
        BOOL mica = TRUE;
        DwmSetWindowAttribute(hwnd, kDwmMicaEffect, &mica, sizeof(mica));
    }
    MARGINS m = { -1, -1, -1, -1 };
    DwmExtendFrameIntoClientArea(hwnd, &m);
}

// ---------------------------------------------------------------------------
// Background work results
// ---------------------------------------------------------------------------
static void onCoreLine(UINT id, std::string* s) {
    if (id != g.runner.runId()) return;
    std::wstring line = redact(*s);
    addLog(line);
    bool started = line.find(L"started") != std::wstring::npos &&
                   (line.find(L"Xray") != std::wstring::npos || line.find(L"sing-box") != std::wstring::npos);
    bool fatal = line.find(L"Failed to start") != std::wstring::npos || line.find(L"FATAL") != std::wstring::npos;
    if (fatal || line.find(L"[Error]") != std::wstring::npos || line.find(L"ERROR") != std::wstring::npos ||
        line.find(L"panic") != std::wstring::npos) {
        // keep the readable tail of the message
        size_t p = line.find(L"> ");
        std::wstring t = p != std::wstring::npos ? line.substr(p + 2) : line;
        if (t.size() > 160) t = t.substr(0, 160) + L"\u2026";
        g.lastErrLine = t;
        if (fatal) g.fatal = true;
        // sing-box builds that can't take the config from stdin: retry through a temp file
        if (fatal && g.runner.engine() == core::ENG_SINGBOX && !g.sbViaFile && line.find(L"stdin") != std::wstring::npos)
            g.switchToFile = true;
    }
    if (started && (g.conn == CS_CONNECTING || g.conn == CS_RECONNECTING)) onConnected();
}

static void onCoreExit(UINT id, int code) {
    if (id != g.runner.runId()) return;
    addLog(trf(F_XRAY_EXIT, code));
    if (g.wantOn) onCoreFailed(trf(F_XRAY_EXIT, code));
}

// Swaps NineRay.exe for the downloaded one and restarts into it.
static void applyAppUpdate(const std::string& tag) {
    std::wstring exe = plat::exePath(), old = exe + L".old", nw = core::stagedAppPath();
    bool wasOn = g.wantOn;
    DeleteFileW(old.c_str());
    if (!MoveFileExW(exe.c_str(), old.c_str(), MOVEFILE_REPLACE_EXISTING)) {
        showToast(trf(F_UPD_FAILED, L"NineRay.exe"), true);
        return;
    }
    if (!MoveFileExW(nw.c_str(), exe.c_str(), MOVEFILE_REPLACE_EXISTING)) {
        MoveFileExW(old.c_str(), exe.c_str(), MOVEFILE_REPLACE_EXISTING);
        showToast(trf(F_UPD_FAILED, L"NineRay.exe"), true);
        return;
    }
    regSetStr(L"UpdatedTo", tag);
    std::wstring cmd = L"\"" + exe + L"\" --updated";
    if (wasOn) cmd += L" --connect";
    if (!IsWindowVisible(g.hwnd)) cmd += L" --hidden";
    // free the TUN adapter before the new copy starts
    g.wantOn = false;
    KillTimer(g.hwnd, TIMER_RETRY);
    stopCore();
    STARTUPINFOW si = { sizeof(si) };
    PROCESS_INFORMATION pi = {};
    std::wstring dirW = plat::exeDir();
    if (!CreateProcessW(exe.c_str(), &cmd[0], nullptr, nullptr, FALSE, 0, nullptr, dirW.c_str(), &si, &pi)) {
        MoveFileExW(exe.c_str(), nw.c_str(), MOVEFILE_REPLACE_EXISTING);   // roll back
        MoveFileExW(old.c_str(), exe.c_str(), MOVEFILE_REPLACE_EXISTING);
        if (wasOn) connect();
        return;
    }
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    quitApp();
}

static void onUpdateDone(core::UpdateResult* r) {
    g.updStage = 0;
    g.updPct = -1;
    if (!r->ok && (r->manual || r->connectAfter)) showToast(trf(F_UPD_FAILED, r->error.c_str()), true);
    if (r->coreStaged()) {
        bool wasRunning = g.runner.running();
        if (wasRunning) stopCore();
        std::wstring err;
        if (core::applyStaged(*r, err)) {
            regSetStr(L"EtagSite", r->etagSite);
            regSetStr(L"EtagIp", r->etagIp);
            refreshCoreInfo();
            if (r->ok) {
                if (r->xrayStaged && !r->sbStaged) showToast(trf(F_CORE_UPDATED, r->newXrayTag.c_str()));
                else if (r->sbStaged && !r->xrayStaged) showToast(trf(F_SB_UPDATED, r->newSbTag.c_str()));
                else if (r->xrayStaged || r->sbStaged) showToast(tr(M_CORES_UPDATED));
                else if (r->datStaged || r->srsStaged) showToast(tr(M_RULES_UPDATED));
            }
        } else {
            showToast(trf(F_UPD_FAILED, err.c_str()), true);
        }
        if (wasRunning && g.wantOn) { g.conn = CS_CONNECTING; launch(); }
    } else if (r->ok && r->manual && !r->appStaged) {
        showToast(tr(M_UP_TO_DATE));
    }
    if (r->ok) regSet(L"LastUpdateCheck", (DWORD)nowUnix());

    if (g.conn == CS_PREPARING) {
        std::vector<std::string> srs;
        if (g.wantOn && coreReady(engineOf(activeProf()), srs)) { g.conn = CS_CONNECTING; startCore(); }
        else if (g.wantOn && !r->connectAfter) launch();   // someone else's update: now fetch ours
        else {
            g.wantOn = false;
            g.lastError = r->ok ? std::wstring(tr(M_NO_CORE)) : r->error;
            setConn(CS_OFF);
        }
    }
    std::string appTag = r->appStaged ? r->newAppTag : "";
    delete r;
    redraw();
    if (!appTag.empty()) applyAppUpdate(appTag);
}

static void maybeAutoUpdate() {
    if (!g.autoUpdate || core::updating()) return;
    uint64_t last = regGet(L"LastUpdateCheck", 0);
    if (nowUnix() - last < 20 * 3600) return;
    updateAll(false);
}

// ---------------------------------------------------------------------------
// Window procedure
// ---------------------------------------------------------------------------
static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == g.msgTaskbarCreated && g.msgTaskbarCreated) { addTray(); return 0; }
    switch (msg) {
        case WM_CREATE:
            g.hwnd = hwnd;
            g.dpi = GetDpiForWindow(hwnd);
            if (!g.dpi) g.dpi = 96;
            applyChrome(hwnd);
            if (g.customFrame)
                SetWindowPos(hwnd, nullptr, 0, 0, 0, 0, SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER);
            return 0;

        case WM_APP_TRAY:
            switch (LOWORD(lp)) {
                case NIN_SELECT: case NIN_KEYSELECT: case WM_LBUTTONUP: showMain(); break;
                case WM_CONTEXTMENU: showTrayMenu(GET_X_LPARAM(wp), GET_Y_LPARAM(wp)); break;
            }
            return 0;

        case WM_APP_SHOW:
            showMain();
            return 0;

        case core::WM_CORE_LINE: {
            std::string* s = reinterpret_cast<std::string*>(lp);
            onCoreLine((UINT)wp, s);
            delete s;
            return 0;
        }
        case core::WM_CORE_EXIT:
            onCoreExit((UINT)wp, (int)lp);
            return 0;
        case core::WM_UPD_STATUS:
            g.updStage = (int)wp;
            g.updPct = (int)lp;
            redraw();
            return 0;
        case WM_SUB_DONE:
            onSubDone((SubResult*)lp);
            return 0;
        case WM_TEST_DONE:
            onTestDone((TestDone*)lp);
            return 0;
        case WM_STOP_DONE:
            onStopDone(wp);
            return 0;
        case WM_CHECK_DONE:
            onCheckDone((unsigned)wp, (tester::Result*)lp);
            return 0;
        case core::WM_UPD_DONE:
            onUpdateDone(reinterpret_cast<core::UpdateResult*>(lp));
            return 0;

        case WM_NCCALCSIZE:
            if (g.customFrame && wp) {
                NCCALCSIZE_PARAMS* p = (NCCALCSIZE_PARAMS*)lp;
                LONG top = p->rgrc[0].top;
                LRESULT r = DefWindowProcW(hwnd, msg, wp, lp);
                p->rgrc[0].top = top;
                if (IsZoomed(hwnd)) p->rgrc[0].top += frameThicknessPx();
                return r;
            }
            break;

        case WM_NCHITTEST:
            if (g.customFrame) {
                LRESULT r = DefWindowProcW(hwnd, msg, wp, lp);
                if (r != HTCLIENT) return r;
                POINT pt = { GET_X_LPARAM(lp), GET_Y_LPARAM(lp) };
                ScreenToClient(hwnd, &pt);
                float x = toDip(pt.x), y = toDip(pt.y);
                if (!IsZoomed(hwnd) && pt.y < GetSystemMetricsForDpi(SM_CYFRAME, g.dpi)) return HTTOP;
                if (y < g.rowH) {
                    if (ptIn(g.capRect[0], x, y)) return HTMINBUTTON;
                    if (ptIn(g.capRect[1], x, y)) return HTMAXBUTTON;
                    if (ptIn(g.capRect[2], x, y)) return HTCLOSE;
                    return buttonAt(x, y) ? HTCLIENT : HTCAPTION;
                }
                return HTCLIENT;
            }
            break;

        case WM_NCMOUSEMOVE:
            if (g.customFrame) {
                int code = (wp == HTMINBUTTON || wp == HTMAXBUTTON || wp == HTCLOSE) ? (int)wp : 0;
                if (!g.trackingNcLeave) {
                    TRACKMOUSEEVENT tme = { sizeof(tme), TME_LEAVE | TME_NONCLIENT, hwnd, 0 };
                    TrackMouseEvent(&tme);
                    g.trackingNcLeave = true;
                }
                if (code != g.capHot) { g.capHot = code; redraw(); }
                if (g.hotKey) setHot(0);
                if (code) return 0;
            }
            break;

        case WM_NCMOUSELEAVE:
            g.trackingNcLeave = false;
            if (g.capHot || g.capPressed) { g.capHot = 0; g.capPressed = 0; redraw(); }
            break;

        case WM_NCLBUTTONDOWN:
            closeMenu();
            endRename(true);
            if (g.customFrame && (wp == HTMINBUTTON || wp == HTMAXBUTTON || wp == HTCLOSE)) {
                g.capPressed = (int)wp; redraw();
                return 0;
            }
            break;

        case WM_NCLBUTTONUP:
            if (g.customFrame && (wp == HTMINBUTTON || wp == HTMAXBUTTON || wp == HTCLOSE)) {
                int code = (int)wp;
                bool fire = (g.capPressed == code);
                g.capPressed = 0; redraw();
                if (fire) captionAction(code);
                return 0;
            }
            break;

        case WM_NCLBUTTONDBLCLK:
            if (g.customFrame && (wp == HTMINBUTTON || wp == HTMAXBUTTON || wp == HTCLOSE)) return 0;
            if (g.customFrame && wp == HTCAPTION) { captionAction(HTMAXBUTTON); return 0; }
            break;

        case WM_NCRBUTTONUP:
            if (g.customFrame && wp == HTCAPTION) { showSystemMenu(GET_X_LPARAM(lp), GET_Y_LPARAM(lp)); return 0; }
            break;

        case WM_SYSKEYDOWN:
            if (g.customFrame && wp == VK_SPACE) {
                RECT wr; GetWindowRect(hwnd, &wr);
                showSystemMenu(wr.left + 8, wr.top + MulDiv((int)g.rowH, g.dpi, 96));
                return 0;
            }
            if (wp == VK_F4) { PostMessageW(hwnd, WM_CLOSE, 0, 0); return 0; }
            break;

        case WM_ACTIVATE:
            g.active = LOWORD(wp) != WA_INACTIVE;
            if (!g.active) { endRename(true); closeMenu(); }
            else checkListChanged();
            redraw();
            break;

        case WM_SETTINGCHANGE:
        case WM_DWMCOLORIZATIONCOLORCHANGED:
            applyTheme();
            break;

        case WM_DPICHANGED: {
            g.dpi = HIWORD(wp);
            RECT* r = (RECT*)lp;
            SetWindowPos(hwnd, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE);
            if (g.rt) g.rt->SetDpi((float)g.dpi, (float)g.dpi);
            redraw();
            return 0;
        }

        case WM_GETMINMAXINFO: {
            MINMAXINFO* mm = (MINMAXINFO*)lp;
            mm->ptMinTrackSize.x = MulDiv(420, g.dpi, 96);
            mm->ptMinTrackSize.y = MulDiv(600, g.dpi, 96);
            return 0;
        }

        case WM_SIZE:
            if (g.rt) {
                RECT rc; GetClientRect(hwnd, &rc);
                g.rt->Resize(D2D1::SizeU((UINT32)(rc.right - rc.left), (UINT32)(rc.bottom - rc.top)));
            }
            redraw();
            return 0;

        case WM_PAINT: {
            PAINTSTRUCT ps;
            BeginPaint(hwnd, &ps);
            paint();
            EndPaint(hwnd, &ps);
            return 0;
        }

        case WM_ERASEBKGND:
            return 1;

        case WM_TIMER:
            switch (wp) {
                case TIMER_TIP: KillTimer(hwnd, TIMER_TIP); g.showTip = true; redraw(); break;
                case TIMER_SPIN:
                    if (isBusy() || core::updating()) { if (IsWindowVisible(hwnd)) redraw(); }
                    else KillTimer(hwnd, TIMER_SPIN);
                    break;
                case TIMER_STATS:
                    readCounters();
                    if (++g.statTick % 2 == 0) checkListChanged();
                    if (IsWindowVisible(hwnd)) redraw();
                    break;
                case TIMER_TOAST: KillTimer(hwnd, TIMER_TOAST); g.toast.clear(); redraw(); break;
                case TIMER_CONFIRM: KillTimer(hwnd, TIMER_CONFIRM); g.confirmDel = -1; g.confirmSub = -1; redraw(); break;
                case TIMER_CHECK:
                    KillTimer(hwnd, TIMER_CHECK);
                    startCheck();
                    break;
                case TIMER_SUBS:
                    SetTimer(hwnd, TIMER_SUBS, 30 * 60 * 1000, nullptr);   // then every half hour
                    refreshSubs(false);
                    break;
                case TIMER_RETRY:
                    KillTimer(hwnd, TIMER_RETRY);
                    if (g.wantOn) launch();
                    break;
                case TIMER_CONNECT:
                    // No "started" line seen: alive after a few seconds counts as up.
                    KillTimer(hwnd, TIMER_CONNECT);
                    if (g.conn == CS_CONNECTING || g.conn == CS_RECONNECTING) {
                        if (g.runner.running()) onConnected();
                        else onCoreFailed(tr(M_TIMEOUT));
                    }
                    break;
                case TIMER_AUTOUPD:
                    SetTimer(hwnd, TIMER_AUTOUPD, 60 * 60 * 1000, nullptr);   // then hourly
                    maybeAutoUpdate();
                    break;
            }
            return 0;

        case WM_MOUSEMOVE: {
            float x, y; mouseDip(lp, x, y);
            bool moved = (x != g.mouseX || y != g.mouseY);
            g.mouseX = x; g.mouseY = y;
            if (!moved) return 0;
            if (!g.trackingLeave) {
                TRACKMOUSEEVENT tme = { sizeof(tme), TME_LEAVE, hwnd, 0 };
                TrackMouseEvent(&tme);
                g.trackingLeave = true;
            }
            if (g.capHot) { g.capHot = 0; redraw(); }
            updateHover(x, y);
            return 0;
        }

        case WM_MOUSELEAVE:
            g.trackingLeave = false;
            g.mouseX = g.mouseY = -1;
            setHot(0);
            return 0;

        case WM_LBUTTONDOWN: {
            float x, y; mouseDip(lp, x, y);
            g.showTip = false;
            const Button* b = buttonAt(x, y);
            if (g.editIndex >= 0) {
                bool onField = b && ((g.editTarget == EDIT_PROFILE && b->id == BID_PROFILE && b->index == g.editIndex) ||
                                     (g.editTarget == EDIT_ROUTE && b->id == BID_ROUTE) ||
                                     (g.editTarget == EDIT_FIELD && b->id == BID_FIELD && b->index == g.editIndex) ||
                                     (g.editTarget == EDIT_SUB && b->id == BID_GROUP && b->index == g.editIndex));
                if (!onField) endRename(true);
            }
            if (g.menu != MENU_NONE && !ptIn(g.menuRect, x, y)) {
                bool own = b && ((g.menu == MENU_ROUTES && b->id == BID_ROUTE) || (g.menu == MENU_ROUTE_ACT && b->id == BID_ROUTE_MORE) ||
                                 (g.menu == MENU_SETTING && b->id == BID_SET_COMBO && b->index == g.menuSetting) ||
                                 (g.menu == MENU_RULE && b->id == BID_RULE_COMBO && b->index == g.menuSetting) ||
                                 (g.menu == MENU_CAT && b->id == BID_RULE_CAT && b->index == g.menuSetting) ||
                                 (g.menu == MENU_TEST && b->id == BID_TEST && b->index == g.menuSetting) ||
                                 (g.menu == MENU_TEST_ALL && b->id == BID_TEST_ALL));
                if (!own) { closeMenu(); return 0; }
            }
            if (b) {
                if (b->enabled) { g.pressedKey = b->key(); SetCapture(hwnd); redraw(); }
                return 0;
            }
            if (g.confirmDel >= 0) { g.confirmDel = -1; redraw(); }
            if (y < g.rowH && !g.customFrame) { ReleaseCapture(); SendMessageW(hwnd, WM_NCLBUTTONDOWN, HTCAPTION, 0); }
            return 0;
        }

        case WM_LBUTTONUP: {
            float x, y; mouseDip(lp, x, y);
            int pressed = g.pressedKey;
            g.pressedKey = 0;
            if (pressed) {
                ReleaseCapture();
                const Button* b = buttonAt(x, y);
                if (b && b->key() == pressed && b->enabled) {
                    Button copy = *b;
                    bool field = g.editIndex >= 0 &&
                                 ((g.editTarget == EDIT_PROFILE && copy.id == BID_PROFILE && copy.index == g.editIndex) ||
                                  (g.editTarget == EDIT_ROUTE && copy.id == BID_ROUTE) ||
                                  (g.editTarget == EDIT_FIELD && copy.id == BID_FIELD && copy.index == g.editIndex) ||
                                  (g.editTarget == EDIT_SUB && copy.id == BID_GROUP && copy.index == g.editIndex));
                    if (field) { /* clicking the field keeps editing */ }
                    else onButton(copy);
                }
                redraw();
            }
            updateHover(x, y);
            return 0;
        }

        case WM_LBUTTONDBLCLK: {
            float x, y; mouseDip(lp, x, y);
            const Button* b = buttonAt(x, y);
            if (b && b->id == BID_PROFILE && !(g.editTarget == EDIT_PROFILE && b->index == g.editIndex)) {   // double-click: select + connect
                setActive(b->index);
                if (g.conn == CS_OFF) connect();
                return 0;
            }
            return WndProc(hwnd, WM_LBUTTONDOWN, wp, lp);
        }

        case WM_CAPTURECHANGED:
            if ((HWND)lp != hwnd && g.pressedKey) { g.pressedKey = 0; redraw(); }
            return 0;

        case WM_MOUSEWHEEL: {
            POINT pt = { GET_X_LPARAM(lp), GET_Y_LPARAM(lp) };
            ScreenToClient(hwnd, &pt);
            float x = toDip(pt.x), y = toDip(pt.y);
            int delta = GET_WHEEL_DELTA_WPARAM(wp);
            if (g.menu != MENU_NONE) return 0;
            if (pageOpen()) {
                g.pageScroll = std::max(0.0f, g.pageScroll - delta / 120.0f * 72.0f);
                redraw();
                updateHover(x, y);
                return 0;
            }
            if (ptIn(g.listRect, x, y)) {
                if (g.logOn) g.logScroll = std::max(0.0f, g.logScroll + delta / 120.0f * 3.0f);
                else g.listScroll = std::max(0.0f, g.listScroll - delta / 120.0f * 62.0f);
                redraw();
                updateHover(x, y);
            }
            return 0;
        }

        case WM_KEYDOWN:
            if (editKey(wp)) return 0;
            onKey(wp);
            return 0;

        case WM_CHAR:
            if (g.editIndex >= 0) {
                wchar_t c = (wchar_t)wp;
                if (c == L'\b') {
                    if (g.editAll) g.editBuf.clear();
                    else if (!g.editBuf.empty()) g.editBuf.pop_back();
                    g.editAll = false;
                } else if (c >= 32 && c != 127) {
                    if (g.editAll) { g.editBuf.clear(); g.editAll = false; }
                    if (g.editBuf.size() < editMax()) g.editBuf += c;
                }
                if (g.editTarget == EDIT_FIELD && g.editIndex == FLD_FILTER) g.pageScroll = 0;   // live search
                redraw();
                return 0;
            }
            break;

        case WM_POWERBROADCAST:
            // After sleep the network comes back with new routes: restart cleanly.
            if (wp == PBT_APMRESUMEAUTOMATIC && g.wantOn) {
                stopCore();
                g.retries = 0;
                setConn(CS_RECONNECTING);
                SetTimer(hwnd, TIMER_RETRY, 3000, nullptr);
            }
            return TRUE;

        case WM_QUERYENDSESSION:
            return TRUE;

        case WM_ENDSESSION:
            if (wp) { g.runner.stop(); plat::systemProxyRestore(kProxyBackup); removeTray(); }
            return 0;

        case WM_CLOSE:
            if (g.closeToTray && !g.quitting && g.trayAdded) {
                saveWindowState();
                closeSettings();
                endRename(true);
                ShowWindow(hwnd, SW_HIDE);
                if (!g.trayHintShown) { g.trayHintShown = true; regSet(L"TrayHintShown", 1); trayBalloon(tr(M_TRAY)); }
                return 0;
            }
            if (!g.quitting) { quitApp(); return 0; }
            break;

        case WM_DESTROY:
            for (int t = TIMER_TIP; t <= TIMER_CONFIRM; ++t) KillTimer(hwnd, t);
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

// ---------------------------------------------------------------------------
// Entry point
// ---------------------------------------------------------------------------
// Version 1.0 kept one "rules.txt" on top of three modes: turn it into a list.
static void migrateOldRules() {
    std::wstring old = plat::join(plat::dataDir(), L"rules.txt");
    std::string text;
    if (!plat::readFile(old, text)) return;
    rules::List L;
    rules::parse(text, L, rules::BASE_BLOCKED);
    if (!L.rules.empty()) {
        int base = builtinSel() >= 0 ? builtinSel() : rules::BASE_BLOCKED;
        std::string body = text;
        if (body.compare(0, 3, "\xEF\xBB\xBF") == 0) body = body.substr(3);
        std::string out = std::string("\xEF\xBB\xBF") + "base = " + rules::baseKey(base) + "\r\n" + body;
        std::wstring name = uniqueListName(g.lang == LANG_RU ? L"\u041C\u043E\u0438 \u043F\u0440\u0430\u0432\u0438\u043B\u0430" : L"My rules");
        if (plat::writeFile(listPath(name), out)) {
            g.route = "u:" + plat::toUtf8(name);
            regSetStr(L"Route", g.route);
        }
    }
    plat::moveReplace(old, old + L".old");
}

static bool fontExists(const wchar_t* family) {
    IDWriteFontCollection* fc = nullptr;
    if (FAILED(g.dwrite->GetSystemFontCollection(&fc, FALSE)) || !fc) return false;
    UINT32 idx = 0; BOOL exists = FALSE;
    fc->FindFamilyName(family, &idx, &exists);
    fc->Release();
    return exists != FALSE;
}

static IDWriteTextFormat* makeFormat(const wchar_t* family, float size, DWRITE_FONT_WEIGHT weight = DWRITE_FONT_WEIGHT_NORMAL) {
    IDWriteTextFormat* f = nullptr;
    g.dwrite->CreateTextFormat(family, nullptr, weight, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, size, L"", &f);
    if (f) f->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
    return f;
}

static HICON loadIcon(int id, int size) {
    return (HICON)LoadImageW(g.hinst, MAKEINTRESOURCEW(id), IMAGE_ICON, size, size, LR_DEFAULTCOLOR);
}

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, PWSTR, int nCmdShow) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);

    bool autostartLaunch = false, updatedLaunch = false, connectArg = false, hiddenArg = false;
    {
        int argc = 0;
        LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
        for (int i = 1; argv && i < argc; ++i) {
            if (_wcsicmp(argv[i], L"--autostart") == 0) autostartLaunch = true;
            else if (_wcsicmp(argv[i], L"--updated") == 0) updatedLaunch = true;
            else if (_wcsicmp(argv[i], L"--connect") == 0) connectArg = true;
            else if (_wcsicmp(argv[i], L"--hidden") == 0) hiddenArg = true;
        }
        if (argv) LocalFree(argv);
    }

    // Single instance: a second launch just brings the first one up. (An elevated
    // first instance's mutex may be inaccessible to us: that also means "running".)
    // After a self-update the old copy is still on its way out: wait for it.
    HANDLE mutex = CreateMutexW(nullptr, TRUE, L"Local\\NineRay.SingleInstance");
    DWORD mutexErr = GetLastError();
    for (int i = 0; updatedLaunch && mutex && mutexErr == ERROR_ALREADY_EXISTS && i < 100; ++i) {
        CloseHandle(mutex);
        Sleep(100);
        mutex = CreateMutexW(nullptr, TRUE, L"Local\\NineRay.SingleInstance");
        mutexErr = GetLastError();
    }
    if (!mutex || mutexErr == ERROR_ALREADY_EXISTS) {
        HWND other = FindWindowW(kClassName, nullptr);
        if (other && !autostartLaunch) {
            DWORD pid = 0;
            GetWindowThreadProcessId(other, &pid);
            AllowSetForegroundWindow(pid);
            PostMessageW(other, WM_APP_SHOW, 0, 0);
        }
        if (mutex) CloseHandle(mutex);
        if (other || mutex) return 0;
    }

    // TUN needs administrator rights: restart elevated (one UAC prompt). The
    // autostart task already starts us elevated, without a prompt.
    if (!plat::isElevated()) {
        if (mutex) { CloseHandle(mutex); mutex = nullptr; }
        std::wstring exe = plat::exePath();
        SHELLEXECUTEINFOW sei = { sizeof(sei) };
        sei.fMask = SEE_MASK_NOASYNC;
        sei.lpVerb = L"runas";
        sei.lpFile = exe.c_str();
        sei.lpParameters = autostartLaunch ? L"--autostart" : L"";
        sei.nShow = SW_SHOWNORMAL;
        if (ShellExecuteExW(&sei)) return 0;
        // declined: carry on unelevated (the UI explains that TUN can't start)
    }

    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    g.hinst = hInst;
    g.build = windowsBuild();
    g.customFrame = g.build >= 22000;
    g.elevated = plat::isElevated();
    g.themeMode = (int)std::min<DWORD>(regGet(L"Theme", 0), 2);
    applyTheme();
    DWORD sysLang = (PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_RUSSIAN) ? LANG_RU : LANG_EN;
    g.lang = (int)std::min<DWORD>(regGet(L"Language", sysLang), LANG_COUNT - 1);
    g.route = regGetStr(L"Route");
    if (g.route.size() < 3) g.route = "b:" + std::to_string(std::min<DWORD>(regGet(L"Mode", 0), 2));
    g.sbViaFile = regGet(L"SingboxConfigFile", 0) != 0;
    g.autostart = regGet(L"Autostart", 0) != 0;
    g.connectOnStart = regGet(L"ConnectOnStart", 0) != 0;
    g.autoUpdate = regGet(L"AutoUpdate", 1) != 0;
    g.ipv6 = regGet(L"IPv6", 0) != 0;
    g.preferHy2 = regGet(L"PreferHy2", 1) != 0;
    g.tun = regGet(L"Tun", 1) != 0;
    g.fakeip = regGet(L"FakeIP", 0) != 0;
    g.mux = regGet(L"Mux", 0) != 0;
    g.logToFile = regGet(L"LogToFile", 0) != 0;
    g.fragment = (int)std::min<DWORD>(regGet(L"Fragment", 0), 2);
    g.mtuIdx = (int)std::min<DWORD>(regGet(L"TunMtu", 0), countOf(kMtu) - 1);
    g.stack = (int)std::min<DWORD>(regGet(L"TunStack", 0), 2);
    g.dnsRemote = (int)std::min<DWORD>(regGet(L"DnsRemote", 0), netopts::kRemoteDnsCount - 1);
    g.dnsDirect = (int)std::min<DWORD>(regGet(L"DnsDirect", 0), netopts::kDirectDnsCount - 1);
    g.hy2Up = (int)std::min<DWORD>(regGet(L"Hy2Up", 0), countOf(kHy2Up) - 1);
    g.hy2Down = (int)std::min<DWORD>(regGet(L"Hy2Down", 0), countOf(kHy2Down) - 1);
    g.hy2Hop = (int)std::min<DWORD>(regGet(L"Hy2Hop", 1), countOf(kHop) - 1);
    g.logLevel = (int)std::min<DWORD>(regGet(L"LogLevel", 0), 2);
    g.leakProtect = regGet(L"LeakProtect", 1) != 0;
    g.blockAds = regGet(L"BlockAds", 0) != 0;
    g.closeToTray = regGet(L"CloseToTray", 1) != 0;
    g.trayHintShown = regGet(L"TrayHintShown", 0) != 0;

    if (FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, &g.d2d))) return 1;
    if (FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
                                   reinterpret_cast<IUnknown**>(&g.dwrite)))) return 1;
    g.d2d->CreateStrokeStyle(D2D1::StrokeStyleProperties(D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND),
                             nullptr, 0, &g.roundCap);

    const wchar_t* uiFont = fontExists(L"Segoe UI Variable Text") ? L"Segoe UI Variable Text" : L"Segoe UI";
    const wchar_t* displayFont = fontExists(L"Segoe UI Variable Display") ? L"Segoe UI Variable Display" : L"Segoe UI";
    const wchar_t* iconFont = fontExists(L"Segoe Fluent Icons") ? L"Segoe Fluent Icons" : L"Segoe MDL2 Assets";
    const wchar_t* monoFont = fontExists(L"Cascadia Mono") ? L"Cascadia Mono" : L"Consolas";
    g.fText    = makeFormat(uiFont, 13.0f);
    g.fSmall   = makeFormat(uiFont, 12.0f);
    g.fTrim    = makeFormat(uiFont, 12.5f);
    g.fStrong  = makeFormat(uiFont, 13.5f, DWRITE_FONT_WEIGHT_SEMI_BOLD);
    g.fHead    = makeFormat(displayFont, 18.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD);
    g.fTitle   = makeFormat(displayFont, 20.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD);
    g.fIcon    = makeFormat(iconFont, 16.0f);
    g.fIconSm  = makeFormat(iconFont, 11.0f);
    g.fBigIcon = makeFormat(iconFont, 30.0f);
    g.fMono    = makeFormat(monoFont, 11.5f);
    g.fPage    = makeFormat(displayFont, 28.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD);
    g.fSmallTrim = makeFormat(uiFont, 12.0f);
    g.fSmallWrap = makeFormat(uiFont, 12.0f);
    if (g.fSmallWrap) g.fSmallWrap->SetWordWrapping(DWRITE_WORD_WRAPPING_WRAP);
    if (!g.fText || !g.fSmall || !g.fTrim || !g.fStrong || !g.fHead || !g.fTitle || !g.fIcon || !g.fIconSm ||
        !g.fBigIcon || !g.fMono) return 1;
    DWRITE_TRIMMING trim = { DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0 };
    if (SUCCEEDED(g.dwrite->CreateEllipsisTrimmingSign(g.fTrim, &g.ellipsis))) g.fTrim->SetTrimming(&trim, g.ellipsis);
    if (SUCCEEDED(g.dwrite->CreateEllipsisTrimmingSign(g.fMono, &g.ellipsisMono))) g.fMono->SetTrimming(&trim, g.ellipsisMono);
    if (!g.fPage || !g.fSmallTrim || !g.fSmallWrap) return 1;
    if (SUCCEEDED(g.dwrite->CreateEllipsisTrimmingSign(g.fSmallTrim, &g.ellipsisSmall))) g.fSmallTrim->SetTrimming(&trim, g.ellipsisSmall);

    loadProfiles();
    refreshCoreInfo();
    migrateOldRules();
    if (plat::systemProxyPending(kProxyBackup)) plat::systemProxyRestore(kProxyBackup);   // left over from a crash
    if (g.logToFile) { pruneLogs(); openLogFile(); writeLogFile(L"--- NineRay " NR_WIDEN(NINERAY_VERSION) L" started ---"); }
    scanLists();
    loadList(false);
    if (updatedLaunch) {   // the previous exe may take a moment to let go of its file
        std::wstring old = plat::exePath() + L".old";
        for (int i = 0; i < 30 && plat::fileExists(old) && !DeleteFileW(old.c_str()); ++i) Sleep(100);
    }

    WNDCLASSEXW wc = {};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW | CS_DBLCLKS;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
    wc.lpszClassName = kClassName;
    wc.hIcon = loadIcon(kIconId, GetSystemMetrics(SM_CXICON));
    wc.hIconSm = loadIcon(kIconId, GetSystemMetrics(SM_CXSMICON));
    if (!wc.hIcon) wc.hIcon = LoadIcon(nullptr, IDI_APPLICATION);
    RegisterClassExW(&wc);
    int trayPx = GetSystemMetrics(SM_CXSMICON);
    g.iconOn = loadIcon(kIconId, trayPx);
    g.iconOff = loadIcon(kIconOffId, trayPx);
    if (!g.iconOn) g.iconOn = wc.hIconSm;
    if (!g.iconOff) g.iconOff = g.iconOn;

    int sysDpi = (int)GetDpiForSystem();
    int winW = (int)std::max<DWORD>(420, std::min<DWORD>(regGet(L"WindowWidth", 500), 4000));
    int winH = (int)std::max<DWORD>(600, std::min<DWORD>(regGet(L"WindowHeight", 760), 4000));
    RECT work = {};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
    int pxW = std::min(MulDiv(winW, sysDpi, 96), (int)(work.right - work.left));
    int pxH = std::min(MulDiv(winH, sysDpi, 96), (int)(work.bottom - work.top));

    DWORD style = WS_OVERLAPPEDWINDOW;
    if (g.customFrame) style &= ~WS_SYSMENU;
    HWND hwnd = CreateWindowExW(0, kClassName, L"NineRay", style, CW_USEDEFAULT, CW_USEDEFAULT, pxW, pxH,
                                nullptr, nullptr, hInst, nullptr);
    if (!hwnd) return 1;

    g.msgTaskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");
    ChangeWindowMessageFilterEx(hwnd, g.msgTaskbarCreated, MSGFLT_ALLOW, nullptr);   // we run elevated
    ChangeWindowMessageFilterEx(hwnd, WM_APP_SHOW, MSGFLT_ALLOW, nullptr);
    addTray();

    if (!autostartLaunch && !hiddenArg) {
        BOOL cloak = TRUE;
        DwmSetWindowAttribute(hwnd, kDwmCloak, &cloak, sizeof(cloak));
        ShowWindow(hwnd, nCmdShow == SW_SHOWMINIMIZED || nCmdShow == SW_MINIMIZE ? nCmdShow : SW_SHOWNORMAL);
        UpdateWindow(hwnd);
        cloak = FALSE;
        DwmSetWindowAttribute(hwnd, kDwmCloak, &cloak, sizeof(cloak));
    }

    // Keep the scheduled task pointing at this exe (the folder may have moved).
    if (g.autostart) {
        HANDLE th = CreateThread(nullptr, 0, [](LPVOID) -> DWORD { std::wstring e; plat::setAutostart(true, e); return 0; },
                                 nullptr, 0, nullptr);
        if (th) CloseHandle(th);
    }
    if (g.autoUpdate) SetTimer(hwnd, TIMER_AUTOUPD, 20 * 1000, nullptr);
    SetTimer(hwnd, TIMER_SUBS, 4 * 1000, nullptr);   // subscriptions: shortly after start
    if (updatedLaunch) {
        std::string tag = regGetStr(L"UpdatedTo");
        if (!tag.empty()) showToast(trf(F_APP_UPDATED, tag.c_str()));
        regSetStr(L"UpdatedTo", "");
    }
    if ((g.connectOnStart || connectArg) && activeProf()) connect();

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    discardDeviceResources();
    SafeRelease(g.fText); SafeRelease(g.fSmall); SafeRelease(g.fTrim); SafeRelease(g.fStrong);
    SafeRelease(g.fHead); SafeRelease(g.fTitle); SafeRelease(g.fIcon); SafeRelease(g.fIconSm);
    SafeRelease(g.fBigIcon); SafeRelease(g.fMono); SafeRelease(g.ellipsis); SafeRelease(g.ellipsisMono);
    SafeRelease(g.fPage); SafeRelease(g.fSmallTrim); SafeRelease(g.fSmallWrap); SafeRelease(g.ellipsisSmall);
    releaseProcs();
    closeLogFile();
    SafeRelease(g.roundCap); SafeRelease(g.dwrite); SafeRelease(g.d2d);
    CoUninitialize();
    if (mutex) CloseHandle(mutex);
    return 0;
}
