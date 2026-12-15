// platform.cpp - see platform.h. Author: haos9cr. MIT License.
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "platform.h"
#include <winhttp.h>
#include <bcrypt.h>
#include <wincrypt.h>
#include <shellapi.h>
#include <shlobj.h>
#define SECURITY_WIN32
#include <security.h>
#include <secext.h>
#include <taskschd.h>
#include <oleauto.h>
#include <algorithm>
#include <cwctype>

#pragma comment(lib, "winhttp.lib")
#pragma comment(lib, "bcrypt.lib")
#pragma comment(lib, "crypt32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "secur32.lib")
#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "oleaut32.lib")

#ifndef WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY
#define WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY 4
#endif

namespace plat {

// ---------------------------------------------------------------------------
// Paths / files
// ---------------------------------------------------------------------------
std::wstring exePath() {
    wchar_t buf[MAX_PATH * 4];
    DWORD n = GetModuleFileNameW(nullptr, buf, (DWORD)(sizeof(buf) / sizeof(buf[0])));
    return std::wstring(buf, n);
}

std::wstring exeDir() {
    std::wstring p = exePath();
    size_t s = p.find_last_of(L"\\/");
    return s == std::wstring::npos ? L"." : p.substr(0, s);
}

std::wstring join(const std::wstring& a, const std::wstring& b) {
    if (a.empty()) return b;
    if (a.back() == L'\\' || a.back() == L'/') return a + b;
    return a + L"\\" + b;
}

static std::wstring envDir(const wchar_t* var, const wchar_t* sub) {
    wchar_t buf[MAX_PATH * 2];
    DWORD n = GetEnvironmentVariableW(var, buf, (DWORD)(sizeof(buf) / sizeof(buf[0])));
    std::wstring base = (n && n < sizeof(buf) / sizeof(buf[0])) ? std::wstring(buf, n) : exeDir();
    std::wstring d = join(base, sub);
    ensureDir(d);
    return d;
}

std::wstring dataDir() { return envDir(L"APPDATA", L"NineRay"); }
std::wstring tempDir() { return envDir(L"TEMP", L"NineRay"); }

bool fileExists(const std::wstring& p) {
    DWORD a = GetFileAttributesW(p.c_str());
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}

bool dirExists(const std::wstring& p) {
    DWORD a = GetFileAttributesW(p.c_str());
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY);
}

bool ensureDir(const std::wstring& p) {
    if (p.empty() || dirExists(p)) return true;
    size_t s = p.find_last_of(L"\\/");
    if (s != std::wstring::npos && s > 2) ensureDir(p.substr(0, s));
    return CreateDirectoryW(p.c_str(), nullptr) || GetLastError() == ERROR_ALREADY_EXISTS;
}

uint64_t fileTime(const std::wstring& p) {
    WIN32_FILE_ATTRIBUTE_DATA d;
    if (!GetFileAttributesExW(p.c_str(), GetFileExInfoStandard, &d)) return 0;
    return ((uint64_t)d.ftLastWriteTime.dwHighDateTime << 32) | d.ftLastWriteTime.dwLowDateTime;
}

uint64_t fileSize(const std::wstring& p) {
    WIN32_FILE_ATTRIBUTE_DATA d;
    if (!GetFileAttributesExW(p.c_str(), GetFileExInfoStandard, &d)) return 0;
    return ((uint64_t)d.nFileSizeHigh << 32) | d.nFileSizeLow;
}

bool readFile(const std::wstring& p, std::string& out) {
    out.clear();
    HANDLE f = CreateFileW(p.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                           nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER sz;
    bool ok = GetFileSizeEx(f, &sz) && sz.QuadPart < (1LL << 31);
    if (ok) {
        out.resize((size_t)sz.QuadPart);
        DWORD rd = 0;
        size_t pos = 0;
        while (ok && pos < out.size()) {
            DWORD chunk = (DWORD)std::min<size_t>(out.size() - pos, 1 << 24);
            ok = ReadFile(f, &out[pos], chunk, &rd, nullptr) && rd > 0;
            pos += rd;
        }
    }
    CloseHandle(f);
    if (!ok) out.clear();
    return ok;
}

bool writeFile(const std::wstring& p, const std::string& data) {
    std::wstring tmp = p + L".tmp";
    HANDLE f = CreateFileW(tmp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    DWORD wr = 0;
    bool ok = data.empty() || (WriteFile(f, data.data(), (DWORD)data.size(), &wr, nullptr) && wr == data.size());
    FlushFileBuffers(f);
    CloseHandle(f);
    if (!ok) { DeleteFileW(tmp.c_str()); return false; }
    return moveReplace(tmp, p);
}

bool moveReplace(const std::wstring& from, const std::wstring& to) {
    return MoveFileExW(from.c_str(), to.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_COPY_ALLOWED) != FALSE;
}

void deleteTree(const std::wstring& dir) {
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(join(dir, L"*").c_str(), &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            std::wstring n = fd.cFileName;
            if (n == L"." || n == L"..") continue;
            std::wstring full = join(dir, n);
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) deleteTree(full);
            else { SetFileAttributesW(full.c_str(), FILE_ATTRIBUTE_NORMAL); DeleteFileW(full.c_str()); }
        } while (FindNextFileW(h, &fd));
        FindClose(h);
    }
    RemoveDirectoryW(dir.c_str());
}

static std::wstring lower(std::wstring s) {
    for (auto& c : s) c = (wchar_t)towlower(c);
    return s;
}

std::wstring findFile(const std::wstring& dir, const std::wstring& name, const std::wstring& mustContain) {
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(join(dir, L"*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return L"";
    std::wstring found;
    std::vector<std::wstring> subdirs;
    do {
        std::wstring n = fd.cFileName;
        if (n == L"." || n == L"..") continue;
        std::wstring full = join(dir, n);
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) { subdirs.push_back(full); continue; }
        if (lower(n) == lower(name) &&
            (mustContain.empty() || lower(full).find(lower(mustContain)) != std::wstring::npos)) {
            found = full;
            break;
        }
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    for (size_t i = 0; found.empty() && i < subdirs.size(); ++i) found = findFile(subdirs[i], name, mustContain);
    return found;
}

std::string toUtf8(const std::wstring& s) {
    if (s.empty()) return {};
    int n = WideCharToMultiByte(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0, nullptr, nullptr);
    std::string out((size_t)n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, s.data(), (int)s.size(), &out[0], n, nullptr, nullptr);
    return out;
}

std::wstring fromUtf8(const std::string& s) {
    if (s.empty()) return {};
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
    std::wstring out((size_t)n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), &out[0], n);
    return out;
}

// ---------------------------------------------------------------------------
// HTTP
// ---------------------------------------------------------------------------
namespace {
struct Inet {
    HINTERNET h = nullptr;
    explicit Inet(HINTERNET x = nullptr) : h(x) {}
    ~Inet() { if (h) WinHttpCloseHandle(h); }
    operator HINTERNET() const { return h; }
};
std::wstring lastErr(const wchar_t* what) {
    wchar_t b[96];
    swprintf_s(b, L"%s (0x%08X)", what, (unsigned)GetLastError());
    return b;
}
}

bool httpGet(const std::wstring& url, HttpResult& r, const std::wstring& saveTo,
             const std::string& ifNoneMatch, const Progress& progress) {
    r = HttpResult();
    URL_COMPONENTS uc = {};
    uc.dwStructSize = sizeof(uc);
    wchar_t host[256] = {}, path[2048] = {}, extra[2048] = {};
    uc.lpszHostName = host;   uc.dwHostNameLength = 255;
    uc.lpszUrlPath = path;    uc.dwUrlPathLength = 2047;
    uc.lpszExtraInfo = extra; uc.dwExtraInfoLength = 2047;
    if (!WinHttpCrackUrl(url.c_str(), 0, 0, &uc)) { r.error = lastErr(L"bad URL"); return false; }

    Inet session(WinHttpOpen(L"NineRay/1.0", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                             WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0));
    if (!session.h)
        session.h = WinHttpOpen(L"NineRay/1.0", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                                WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!session.h) { r.error = lastErr(L"WinHttpOpen"); return false; }
    WinHttpSetTimeouts(session, 15000, 15000, 30000, 60000);

    Inet conn(WinHttpConnect(session, std::wstring(host, uc.dwHostNameLength).c_str(), uc.nPort, 0));
    if (!conn.h) { r.error = lastErr(L"connect"); return false; }
    std::wstring object = std::wstring(path, uc.dwUrlPathLength) + std::wstring(extra, uc.dwExtraInfoLength);
    Inet req(WinHttpOpenRequest(conn, L"GET", object.c_str(), nullptr, WINHTTP_NO_REFERER,
                                WINHTTP_DEFAULT_ACCEPT_TYPES,
                                uc.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0));
    if (!req.h) { r.error = lastErr(L"request"); return false; }

    std::wstring headers = L"Accept: */*\r\n";
    if (!ifNoneMatch.empty()) headers += L"If-None-Match: " + fromUtf8(ifNoneMatch) + L"\r\n";
    if (!WinHttpSendRequest(req, headers.c_str(), (DWORD)-1L, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
        !WinHttpReceiveResponse(req, nullptr)) {
        r.error = lastErr(L"network error");
        return false;
    }

    DWORD status = 0, sz = sizeof(status);
    WinHttpQueryHeaders(req, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                        WINHTTP_HEADER_NAME_BY_INDEX, &status, &sz, WINHTTP_NO_HEADER_INDEX);
    r.status = (int)status;
    {
        wchar_t etag[512] = {};
        DWORD es = sizeof(etag);
        if (WinHttpQueryHeaders(req, WINHTTP_QUERY_ETAG, WINHTTP_HEADER_NAME_BY_INDEX, etag, &es,
                                WINHTTP_NO_HEADER_INDEX))
            r.etag = toUtf8(etag);
    }
    {
        DWORD hs = 0;
        WinHttpQueryHeaders(req, WINHTTP_QUERY_RAW_HEADERS_CRLF, WINHTTP_HEADER_NAME_BY_INDEX, WINHTTP_NO_OUTPUT_BUFFER,
                            &hs, WINHTTP_NO_HEADER_INDEX);
        if (hs > 0 && hs < (1u << 20)) {
            std::wstring raw(hs / sizeof(wchar_t) + 1, L'\0');
            if (WinHttpQueryHeaders(req, WINHTTP_QUERY_RAW_HEADERS_CRLF, WINHTTP_HEADER_NAME_BY_INDEX, &raw[0], &hs,
                                    WINHTTP_NO_HEADER_INDEX)) {
                raw.resize(hs / sizeof(wchar_t));
                r.headers = toUtf8(raw);
            }
        }
    }
    if (status != 200) return status == 304;

    uint64_t total = 0;
    {
        wchar_t cl[64] = {};
        DWORD cs = sizeof(cl);
        if (WinHttpQueryHeaders(req, WINHTTP_QUERY_CONTENT_LENGTH, WINHTTP_HEADER_NAME_BY_INDEX, cl, &cs,
                                WINHTTP_NO_HEADER_INDEX))
            total = _wcstoui64(cl, nullptr, 10);
    }

    HANDLE out = INVALID_HANDLE_VALUE;
    std::wstring tmp;
    if (!saveTo.empty()) {
        tmp = saveTo + L".part";
        out = CreateFileW(tmp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (out == INVALID_HANDLE_VALUE) { r.error = lastErr(L"cannot write file"); return false; }
    }
    std::vector<char> buf(1 << 16);
    uint64_t done = 0;
    bool ok = true;
    for (;;) {
        DWORD got = 0;
        if (!WinHttpReadData(req, buf.data(), (DWORD)buf.size(), &got)) { ok = false; r.error = lastErr(L"download interrupted"); break; }
        if (got == 0) break;
        if (out != INVALID_HANDLE_VALUE) {
            DWORD wr = 0;
            if (!WriteFile(out, buf.data(), got, &wr, nullptr) || wr != got) { ok = false; r.error = lastErr(L"disk write"); break; }
        } else {
            r.body.append(buf.data(), got);
            if (r.body.size() > (64u << 20)) { ok = false; r.error = L"response too large"; break; }
        }
        done += got;
        if (progress) progress(done, total);
    }
    if (out != INVALID_HANDLE_VALUE) {
        CloseHandle(out);
        if (ok && total && done != total) { ok = false; r.error = L"download incomplete"; }
        if (ok) ok = moveReplace(tmp, saveTo);
        if (!ok) DeleteFileW(tmp.c_str());
    }
    return ok;
}

// ---------------------------------------------------------------------------
// SHA-256
// ---------------------------------------------------------------------------
std::string sha256File(const std::wstring& path) {
    HANDLE f = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                           FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
    if (f == INVALID_HANDLE_VALUE) return "";
    BCRYPT_ALG_HANDLE alg = nullptr;
    BCRYPT_HASH_HANDLE hash = nullptr;
    std::string hex;
    if (BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr, 0) == 0 &&
        BCryptCreateHash(alg, &hash, nullptr, 0, nullptr, 0, 0) == 0) {
        std::vector<unsigned char> buf(1 << 16);
        DWORD rd = 0;
        bool ok = true;
        while (ReadFile(f, buf.data(), (DWORD)buf.size(), &rd, nullptr) && rd > 0)
            if (BCryptHashData(hash, buf.data(), rd, 0) != 0) { ok = false; break; }
        unsigned char digest[32];
        if (ok && BCryptFinishHash(hash, digest, sizeof(digest), 0) == 0) {
            static const char* d = "0123456789abcdef";
            for (unsigned char c : digest) { hex += d[c >> 4]; hex += d[c & 15]; }
        }
    }
    if (hash) BCryptDestroyHash(hash);
    if (alg) BCryptCloseAlgorithmProvider(alg, 0);
    CloseHandle(f);
    return hex;
}

// ---------------------------------------------------------------------------
// DPAPI
// ---------------------------------------------------------------------------
static const char kEntropy[] = "NineRay/haos9cr/profiles";

bool protect(const std::string& plain, std::string& blob) {
    DATA_BLOB in = { (DWORD)plain.size(), (BYTE*)plain.data() };
    DATA_BLOB ent = { (DWORD)(sizeof(kEntropy) - 1), (BYTE*)kEntropy };
    DATA_BLOB out = {};
    if (!CryptProtectData(&in, L"NineRay", &ent, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &out)) return false;
    blob.assign((const char*)out.pbData, out.cbData);
    LocalFree(out.pbData);
    return true;
}

bool unprotect(const std::string& blob, std::string& plain) {
    DATA_BLOB in = { (DWORD)blob.size(), (BYTE*)blob.data() };
    DATA_BLOB ent = { (DWORD)(sizeof(kEntropy) - 1), (BYTE*)kEntropy };
    DATA_BLOB out = {};
    if (!CryptUnprotectData(&in, nullptr, &ent, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &out)) return false;
    plain.assign((const char*)out.pbData, out.cbData);
    SecureZeroMemory(out.pbData, out.cbData);
    LocalFree(out.pbData);
    return true;
}

// ---------------------------------------------------------------------------
// Misc
// ---------------------------------------------------------------------------
std::wstring clipboardText(HWND owner) {
    std::wstring s;
    if (!OpenClipboard(owner)) return s;
    HANDLE h = GetClipboardData(CF_UNICODETEXT);
    if (h) {
        const wchar_t* p = (const wchar_t*)GlobalLock(h);
        if (p) { s = p; GlobalUnlock(h); }
    }
    CloseClipboard();
    return s;
}

bool isElevated() {
    HANDLE tok = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &tok)) return false;
    TOKEN_ELEVATION e = {};
    DWORD sz = 0;
    bool r = GetTokenInformation(tok, TokenElevation, &e, sizeof(e), &sz) && e.TokenIsElevated;
    CloseHandle(tok);
    return r;
}

static std::wstring xmlEsc(const std::wstring& s) {
    std::wstring o;
    for (wchar_t c : s) {
        switch (c) {
            case L'&': o += L"&amp;"; break;
            case L'<': o += L"&lt;"; break;
            case L'>': o += L"&gt;"; break;
            case L'"': o += L"&quot;"; break;
            default: o += c;
        }
    }
    return o;
}

static const wchar_t* kTaskName = L"NineRay";

// Task Scheduler through its COM API (no schtasks.exe). The task runs NineRay at
// logon with the highest rights the user has, so TUN works without a UAC prompt.
static const GUID kClsidTaskScheduler = {0x0f87369f, 0xa4e5, 0x4cfc, {0xbd, 0x3e, 0x73, 0xe6, 0x15, 0x45, 0x72, 0xdd}};
static const GUID kIidTaskService = {0x2faba4c7, 0x4da9, 0x4013, {0x96, 0x97, 0x20, 0xcc, 0x3f, 0xd4, 0x0f, 0x85}};

static std::wstring hrText(HRESULT hr) {
    wchar_t* msg = nullptr;
    FormatMessageW(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
                   nullptr, (DWORD)hr, 0, (LPWSTR)&msg, 0, nullptr);
    std::wstring s = msg ? msg : L"";
    if (msg) LocalFree(msg);
    while (!s.empty() && (s.back() == L'\n' || s.back() == L'\r' || s.back() == L' ' || s.back() == L'.')) s.pop_back();
    wchar_t code[32];
    swprintf_s(code, L" (0x%08X)", (unsigned)hr);
    return (s.empty() ? L"Task Scheduler error" : s) + code;
}

bool setAutostart(bool on, std::wstring& err) {
    HRESULT ci = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    bool ok = false;
    ITaskService* svc = nullptr;
    ITaskFolder* root = nullptr;
    VARIANT empty;
    VariantInit(&empty);
    BSTR rootPath = SysAllocString(L"\\");
    BSTR name = SysAllocString(kTaskName);
    HRESULT hr = CoCreateInstance(kClsidTaskScheduler, nullptr, CLSCTX_INPROC_SERVER, kIidTaskService, (void**)&svc);
    if (SUCCEEDED(hr)) hr = svc->Connect(empty, empty, empty, empty);
    if (SUCCEEDED(hr)) hr = svc->GetFolder(rootPath, &root);
    if (FAILED(hr)) {
        err = hrText(hr);
    } else if (!on) {
        hr = root->DeleteTask(name, 0);
        ok = SUCCEEDED(hr) || hr == HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);   // a missing task is fine too
        if (!ok) err = hrText(hr);
    } else {
        wchar_t user[512] = {};
        ULONG ul = 512;
        if (!GetUserNameExW(NameSamCompatible, user, &ul)) {
            DWORD ul2 = 512;
            GetUserNameW(user, &ul2);
        }
    std::wstring exe = exePath();
    std::wstring xml =
                L"<Task version=\"1.2\" xmlns=\"http://schemas.microsoft.com/windows/2004/02/mit/task\">\r\n"
        L"  <RegistrationInfo><Author>haos9cr</Author><Description>NineRay: start at logon</Description></RegistrationInfo>\r\n"
        L"  <Triggers><LogonTrigger><Enabled>true</Enabled><UserId>" + xmlEsc(user) + L"</UserId><Delay>PT3S</Delay></LogonTrigger></Triggers>\r\n"
        L"  <Principals><Principal id=\"Author\"><UserId>" + xmlEsc(user) + L"</UserId>"
        L"<LogonType>InteractiveToken</LogonType><RunLevel>HighestAvailable</RunLevel></Principal></Principals>\r\n"
        L"  <Settings>\r\n"
        L"    <MultipleInstancesPolicy>IgnoreNew</MultipleInstancesPolicy>\r\n"
        L"    <DisallowStartIfOnBatteries>false</DisallowStartIfOnBatteries>\r\n"
        L"    <StopIfGoingOnBatteries>false</StopIfGoingOnBatteries>\r\n"
        L"    <AllowHardTerminate>true</AllowHardTerminate>\r\n"
        L"    <StartWhenAvailable>false</StartWhenAvailable>\r\n"
        L"    <RunOnlyIfNetworkAvailable>false</RunOnlyIfNetworkAvailable>\r\n"
        L"    <IdleSettings><StopOnIdleEnd>false</StopOnIdleEnd><RestartOnIdle>false</RestartOnIdle></IdleSettings>\r\n"
        L"    <AllowStartOnDemand>true</AllowStartOnDemand>\r\n"
        L"    <Enabled>true</Enabled>\r\n"
        L"    <Hidden>false</Hidden>\r\n"
        L"    <RunOnlyIfIdle>false</RunOnlyIfIdle>\r\n"
        L"    <WakeToRun>false</WakeToRun>\r\n"
        L"    <ExecutionTimeLimit>PT0S</ExecutionTimeLimit>\r\n"
        L"    <Priority>7</Priority>\r\n"
        L"  </Settings>\r\n"
        L"  <Actions Context=\"Author\"><Exec><Command>\"" + xmlEsc(exe) + L"\"</Command>"
        L"<Arguments>--autostart</Arguments><WorkingDirectory>" + xmlEsc(exeDir()) + L"</WorkingDirectory></Exec></Actions>\r\n"
        L"</Task>\r\n";
        BSTR bxml = SysAllocStringLen(xml.data(), (UINT)xml.size());
        VARIANT vuser;
        VariantInit(&vuser);
        vuser.vt = VT_BSTR;
        vuser.bstrVal = SysAllocString(user);
        IRegisteredTask* task = nullptr;
        hr = root->RegisterTask(name, bxml, TASK_CREATE_OR_UPDATE, vuser, empty, TASK_LOGON_INTERACTIVE_TOKEN, empty, &task);
        if (task) task->Release();
        VariantClear(&vuser);
        SysFreeString(bxml);
        ok = SUCCEEDED(hr);
        if (!ok) err = hrText(hr);
    }
    if (root) root->Release();
    if (svc) svc->Release();
    SysFreeString(rootPath);
    SysFreeString(name);
    if (SUCCEEDED(ci)) CoUninitialize();
    return ok;
}

void showInExplorer(const std::wstring& path) {
    std::wstring args = L"/select,\"" + path + L"\"";
    ShellExecuteW(nullptr, L"open", L"explorer.exe", args.c_str(), nullptr, SW_SHOWNORMAL);
}

void openInEditor(const std::wstring& path) {
    wchar_t win[MAX_PATH];
    GetWindowsDirectoryW(win, MAX_PATH);
    std::wstring np = join(win, L"notepad.exe");
    std::wstring args = L"\"" + path + L"\"";
    ShellExecuteW(nullptr, L"open", np.c_str(), args.c_str(), nullptr, SW_SHOWNORMAL);
}

void openFolder(const std::wstring& path) {
    ShellExecuteW(nullptr, L"open", path.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
}

} // namespace plat
