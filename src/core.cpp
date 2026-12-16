// core.cpp - see core.h. Author: haos9cr. MIT License.
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "core.h"
#include "platform.h"
#include "version.h"
#include <atomic>
#include <mutex>
#include <vector>
#include <cctype>
#include <cstdlib>
#include <algorithm>

namespace core {

#if defined(_M_ARM64) || defined(__aarch64__)
static const wchar_t* kXrayAsset = L"Xray-windows-arm64-v8a.zip";
static const char* kSbArch = "windows-arm64";
static const wchar_t* kWintunArch = L"\\arm64\\";
#else
static const wchar_t* kXrayAsset = L"Xray-windows-64.zip";
static const char* kSbArch = "windows-amd64";
static const wchar_t* kWintunArch = L"\\amd64\\";
#endif
static const wchar_t* kXrayApi = L"https://api.github.com/repos/XTLS/Xray-core/releases/latest";
static const wchar_t* kXrayDl = L"https://github.com/XTLS/Xray-core/releases/download/";
static const wchar_t* kSbApi = L"https://api.github.com/repos/SagerNet/sing-box/releases/latest";
static const wchar_t* kWintunUrl = L"https://www.wintun.net/builds/wintun-0.14.1.zip";
static const char* kWintunSha = "07c256185d6ee3652e09fa55c0b673e2624b565e02c4b9091c79ca7d2f24ef51";
static const wchar_t* kDatBase = L"https://raw.githubusercontent.com/runetfreedom/russia-v2ray-rules-dat/release/";
static const wchar_t* kSrsRf = L"https://raw.githubusercontent.com/runetfreedom/russia-v2ray-rules-dat/release/sing-box/";
static const wchar_t* kSrsSiteSn = L"https://raw.githubusercontent.com/SagerNet/sing-geosite/rule-set/";
static const wchar_t* kSrsIpSn = L"https://raw.githubusercontent.com/SagerNet/sing-geoip/rule-set/";

std::wstring dir() { return plat::join(plat::exeDir(), L"core"); }
std::wstring srsDir() { return plat::join(dir(), L"srs"); }
static std::wstring stagingDir() { return plat::join(dir(), L".staging"); }
std::wstring exePathOf(int engine) { return plat::join(dir(), engine == ENG_SINGBOX ? L"sing-box.exe" : L"xray.exe"); }
std::wstring stagedAppPath() { return plat::exePath() + L".new"; }

static std::wstring versionFile(int engine) {
    return plat::join(dir(), engine == ENG_SINGBOX ? L"sing-box.version.txt" : L"version.txt");
}

std::string installedVersion(int engine) {
    std::string s;
    if (!plat::fileExists(exePathOf(engine)) || !plat::readFile(versionFile(engine), s)) return "";
    while (!s.empty() && isspace((unsigned char)s.back())) s.pop_back();
    return s;
}

std::vector<std::string> missingSrs(const std::vector<std::string>& srs) {
    std::vector<std::string> m;
    for (auto& s : srs)
        if (!plat::fileExists(plat::join(srsDir(), plat::fromUtf8(s) + L".srs"))) m.push_back(s);
    return m;
}

int missing(int engine, const std::vector<std::string>& srs) {
    std::wstring d = dir();
    int m = MISS_NONE;
    if (!plat::fileExists(plat::join(d, L"wintun.dll"))) m |= MISS_WINTUN;
    if (engine == ENG_SINGBOX) {
        if (!plat::fileExists(exePathOf(ENG_SINGBOX))) m |= MISS_CORE;
        if (!missingSrs(srs).empty()) m |= MISS_RULES;
    } else {
        if (!plat::fileExists(plat::join(d, L"xray.exe")) || !plat::fileExists(plat::join(d, L"geoip.dat")) ||
            !plat::fileExists(plat::join(d, L"geosite.dat")))
            m |= MISS_CORE;
        if (!plat::fileExists(plat::join(d, L"rf-geosite.dat")) || !plat::fileExists(plat::join(d, L"rf-geoip.dat")))
            m |= MISS_RULES;
    }
    return m;
}

// ---------------------------------------------------------------------------
// Runner
// ---------------------------------------------------------------------------
struct ReaderArgs { HWND hwnd; UINT id; HANDLE pipe; HANDLE proc; };

static void postLine(HWND hwnd, UINT id, const std::string& line) {
    std::string* msg = new std::string(line);
    if (!PostMessageW(hwnd, WM_CORE_LINE, id, (LPARAM)msg)) delete msg;   // window gone
}

static DWORD WINAPI readerThread(LPVOID p) {
    ReaderArgs a = *(ReaderArgs*)p;
    delete (ReaderArgs*)p;
    std::string pending;
    char buf[4096];
    DWORD got = 0;
    while (ReadFile(a.pipe, buf, sizeof(buf), &got, nullptr) && got) {
        pending.append(buf, got);
        size_t nl;
        while ((nl = pending.find('\n')) != std::string::npos) {
            std::string line = pending.substr(0, nl);
            pending.erase(0, nl + 1);
            while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
            if (!line.empty()) postLine(a.hwnd, a.id, line);
        }
        if (pending.size() > 65536) pending.clear();
    }
    if (!pending.empty()) postLine(a.hwnd, a.id, pending);
    WaitForSingleObject(a.proc, 5000);
    DWORD code = 0;
    GetExitCodeProcess(a.proc, &code);
    PostMessageW(a.hwnd, WM_CORE_EXIT, a.id, (LPARAM)code);
    CloseHandle(a.pipe);
    CloseHandle(a.proc);
    return 0;
}

Runner::~Runner() {
    stop();
    if (job_) CloseHandle(job_);
}

bool Runner::running() const {
    return proc_ && WaitForSingleObject(proc_, 0) == WAIT_TIMEOUT;
}

void Runner::forgetFile() {
    if (tmpFile_.empty()) return;
    // overwrite before deleting: the file held the server's parameters
    uint64_t sz = plat::fileSize(tmpFile_);
    if (sz) plat::writeFile(tmpFile_, std::string((size_t)sz, ' '));
    DeleteFileW(tmpFile_.c_str());
    tmpFile_.clear();
}

bool Runner::start(HWND notify, int engine, const std::string& config, std::wstring& err, bool viaFile) {
    stop();
    engine_ = engine;
    if (!job_) {
        // The core dies with us (even on a crash), so routes and filters never outlive the app.
        job_ = CreateJobObjectW(nullptr, nullptr);
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION li = {};
        li.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
        if (job_) SetInformationJobObject(job_, JobObjectExtendedLimitInformation, &li, sizeof(li));
    }

    std::wstring exe = exePathOf(engine);
    std::wstring cmd;
    if (engine == ENG_SINGBOX) {
        std::wstring src = L"stdin";
        if (viaFile) {
            wchar_t name[64];
            swprintf_s(name, L"sb-%llu.json", (unsigned long long)GetTickCount64());
            tmpFile_ = plat::join(plat::tempDir(), name);
            if (!plat::writeFile(tmpFile_, config)) { err = L"cannot write the config file"; tmpFile_.clear(); return false; }
            src = L"\"" + tmpFile_ + L"\"";
        }
        cmd = L"\"" + exe + L"\" run -c " + src + L" --disable-color";
    } else {
        cmd = L"\"" + exe + L"\" run -config stdin: -format json";
    }

    SECURITY_ATTRIBUTES sa = { sizeof(sa), nullptr, TRUE };
    HANDLE outR = nullptr, outW = nullptr, inR = nullptr, inW = nullptr;
    if (!CreatePipe(&outR, &outW, &sa, 0) || !CreatePipe(&inR, &inW, &sa, 1 << 20)) {
        err = L"CreatePipe failed";
        return false;
    }
    SetHandleInformation(outR, HANDLE_FLAG_INHERIT, 0);
    SetHandleInformation(inW, HANDLE_FLAG_INHERIT, 0);

    STARTUPINFOW si = {};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    si.hStdInput = inR;
    si.hStdOutput = outW;
    si.hStdError = outW;
    PROCESS_INFORMATION pi = {};
    std::wstring cwd = dir();
    BOOL ok = CreateProcessW(exe.c_str(), &cmd[0], nullptr, nullptr, TRUE,
                             CREATE_NO_WINDOW | CREATE_SUSPENDED, nullptr, cwd.c_str(), &si, &pi);
    DWORD le = GetLastError();
    CloseHandle(outW);
    CloseHandle(inR);
    if (!ok) {
        CloseHandle(outR);
        CloseHandle(inW);
        forgetFile();
        wchar_t b[96];
        swprintf_s(b, L"cannot start %s (error %u)", engine == ENG_SINGBOX ? L"sing-box.exe" : L"xray.exe", (unsigned)le);
        err = b;
        return false;
    }
    if (job_) AssignProcessToJobObject(job_, pi.hProcess);
    ResumeThread(pi.hThread);
    CloseHandle(pi.hThread);

    if (!viaFile) {   // feed the config, then EOF
        DWORD wr = 0;
        size_t pos = 0;
        while (pos < config.size() && WriteFile(inW, config.data() + pos, (DWORD)(config.size() - pos), &wr, nullptr) && wr)
            pos += wr;
    }
    CloseHandle(inW);

    proc_ = pi.hProcess;
    pid_ = pi.dwProcessId;
    ++id_;
    ReaderArgs* a = new ReaderArgs{ notify, id_, outR, nullptr };
    DuplicateHandle(GetCurrentProcess(), proc_, GetCurrentProcess(), &a->proc,
                    SYNCHRONIZE | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, 0);
    HANDLE th = CreateThread(nullptr, 0, readerThread, a, 0, nullptr);
    if (th) CloseHandle(th);
    else { CloseHandle(outR); if (a->proc) CloseHandle(a->proc); delete a; }
    return true;
}

// Ctrl+C (clean shutdown: the core removes its routes, DNS settings and filters), then
// kill. One at a time: attaching to a console is per process.
static std::mutex g_ctrlc;

static void stopProcess(HANDLE proc, DWORD pid) {
    if (WaitForSingleObject(proc, 0) != WAIT_TIMEOUT) return;
    std::lock_guard<std::mutex> lock(g_ctrlc);
    bool sent = false;
    if (AttachConsole(pid)) {
        SetConsoleCtrlHandler(nullptr, TRUE);   // don't let the Ctrl+C hit us
        sent = GenerateConsoleCtrlEvent(CTRL_C_EVENT, 0) != FALSE;
        FreeConsole();
    }
    if (!sent || WaitForSingleObject(proc, 4000) != WAIT_OBJECT_0) {
        TerminateProcess(proc, 1);
        WaitForSingleObject(proc, 10000);   // never start the next core while this one lives
    }
    if (sent) {
        Sleep(50);
        SetConsoleCtrlHandler(nullptr, FALSE);
    }
}

void Runner::stop() {
    if (proc_) {
        stopProcess(proc_, pid_);
        CloseHandle(proc_);
        proc_ = nullptr;
        pid_ = 0;
        ++id_;   // anything still queued from that run is now stale
    }
    forgetFile();
}

struct StopArgs { HANDLE proc; DWORD pid; HWND hwnd; UINT msg; };

static DWORD WINAPI stopThread(LPVOID param) {
    StopArgs* a = (StopArgs*)param;
    stopProcess(a->proc, a->pid);
    CloseHandle(a->proc);
    PostMessageW(a->hwnd, a->msg, 0, 0);
    delete a;
    return 0;
}

bool Runner::stopAsync(HWND notify, UINT doneMsg) {
    forgetFile();
    if (!proc_) return false;
    HANDLE p = proc_;
    DWORD pid = pid_;
    proc_ = nullptr;
    pid_ = 0;
    ++id_;
    if (WaitForSingleObject(p, 0) != WAIT_TIMEOUT) { CloseHandle(p); return false; }   // already gone
    StopArgs* a = new StopArgs{ p, pid, notify, doneMsg };
    HANDLE th = CreateThread(nullptr, 0, stopThread, a, 0, nullptr);
    if (th) { CloseHandle(th); return true; }
    delete a;
    stopProcess(p, pid);   // no thread: do it here
    CloseHandle(p);
    return false;
}

// ---------------------------------------------------------------------------
// Updater
// ---------------------------------------------------------------------------
static std::atomic<bool> g_updating{ false };

bool updating() { return g_updating.load(); }

static std::vector<int> versionParts(const std::string& v) {
    std::vector<int> p;
    size_t i = 0;
    while (i < v.size() && !isdigit((unsigned char)v[i])) ++i;
    while (i < v.size()) {
        if (!isdigit((unsigned char)v[i])) break;
        p.push_back(atoi(v.c_str() + i));
        while (i < v.size() && isdigit((unsigned char)v[i])) ++i;
        if (i < v.size() && v[i] == '.') ++i; else break;
    }
    return p;
}

bool versionNewer(const std::string& a, const std::string& b) {
    std::vector<int> x = versionParts(a), y = versionParts(b);
    if (x.empty()) return false;
    size_t n = std::max(x.size(), y.size());
    x.resize(n, 0); y.resize(n, 0);
    return x > y;
}

static std::string jsonStringField(const std::string& body, const char* key, size_t from = 0, size_t to = std::string::npos) {
    std::string k = std::string("\"") + key + "\"";
    size_t p = body.find(k, from);
    if (p == std::string::npos || p >= to) return "";
    p = body.find(':', p + k.size());
    if (p == std::string::npos) return "";
    size_t q = p + 1;
    while (q < body.size() && isspace((unsigned char)body[q])) ++q;
    if (q >= body.size() || body[q] != '"') return "";   // null or not a string
    size_t e = body.find('"', q + 1);
    if (e == std::string::npos) return "";
    return body.substr(q + 1, e - q - 1);
}

// Finds a release asset by name: its download URL and SHA-256 ("digest").
static bool findAsset(const std::string& body, const std::string& name, std::string& url, std::string& sha) {
    std::string key = "\"name\":\"" + name + "\"";
    size_t p = body.find(key);
    if (p == std::string::npos) {
        key = "\"name\": \"" + name + "\"";
        p = body.find(key);
        if (p == std::string::npos) return false;
    }
    size_t next = body.find("\"name\"", p + key.size());
    url = jsonStringField(body, "browser_download_url", p, next);
    std::string dg = jsonStringField(body, "digest", p, next);
    sha = dg.compare(0, 7, "sha256:") == 0 ? dg.substr(7) : "";
    for (auto& c : sha) c = (char)tolower((unsigned char)c);
    return !url.empty();
}

static std::string findSha256(const std::string& text) {
    // .dgst: "SHA2-256= <hex>"; .sha256: "<hex>  file"
    size_t p = text.find("SHA2-256=");
    size_t from = p == std::string::npos ? 0 : p + 9;
    std::string hex;
    for (size_t i = from; i < text.size(); ++i) {
        char c = (char)tolower((unsigned char)text[i]);
        if (isxdigit((unsigned char)c)) { hex += c; if (hex.size() == 64) return hex; }
        else if (!hex.empty()) hex.clear();
    }
    return "";
}

struct Ctx {
    HWND hwnd;
    int lastStage = -1, lastPct = -2;
    void status(int stage, int pct) {
        if (stage == lastStage && pct == lastPct) return;
        lastStage = stage; lastPct = pct;
        PostMessageW(hwnd, WM_UPD_STATUS, (WPARAM)stage, (LPARAM)pct);
    }
    plat::Progress progress(int stage) {
        return [this, stage](uint64_t done, uint64_t total) {
            status(stage, total ? (int)(done * 100 / total) : -1);
        };
    }
};

static std::wstring httpErr(const plat::HttpResult& r, const wchar_t* what) {
    std::wstring s = what;
    if (r.status && r.status != 200) s += L": HTTP " + std::to_wstring(r.status);
    else if (!r.error.empty()) s += L": " + r.error;
    return s;
}

static bool updateXray(const UpdateJob& job, UpdateResult& res, Ctx& c, const std::wstring& tmp, const std::wstring& stg) {
    c.status(ST_CHECK, -1);
    plat::HttpResult r;
    if (!plat::httpGet(kXrayApi, r) || r.status != 200) { res.error = httpErr(r, L"GitHub API (Xray)"); return false; }
    std::string tag = jsonStringField(r.body, "tag_name");
    if (tag.empty() || tag.size() > 40) { res.error = L"GitHub API: no tag_name"; return false; }
    if (tag == job.xrayTag && plat::fileExists(exePathOf(ENG_XRAY))) return true;   // up to date

    std::wstring url = std::wstring(kXrayDl) + plat::fromUtf8(tag) + L"/" + kXrayAsset;
    std::wstring zip = plat::join(tmp, L"xray.zip");
    c.status(ST_XRAY, 0);
    plat::HttpResult z;
    if (!plat::httpGet(url, z, zip, "", c.progress(ST_XRAY)) || z.status != 200) { res.error = httpErr(z, L"Xray download"); return false; }
    plat::HttpResult d;
    if (!plat::httpGet(url + L".dgst", d) || d.status != 200) { res.error = httpErr(d, L"Xray checksum"); return false; }
    std::string want = findSha256(d.body), have = plat::sha256File(zip);
    if (want.empty() || want != have) { res.error = L"Xray checksum mismatch"; return false; }

    std::wstring ex = plat::join(tmp, L"xray");
    if (!plat::extractZip(zip, ex)) { res.error = L"cannot unpack Xray"; return false; }
    const wchar_t* need[] = { L"xray.exe", L"geoip.dat", L"geosite.dat" };
    for (const wchar_t* n : need) {
        std::wstring f = plat::findFile(ex, n);
        if (f.empty() || !plat::moveReplace(f, plat::join(stg, n))) {
            res.error = std::wstring(L"Xray archive: missing ") + n;
            return false;
        }
    }
    std::wstring wt = plat::findFile(ex, L"wintun.dll");
    if (!wt.empty() && plat::moveReplace(wt, plat::join(stg, L"wintun.dll"))) res.wintunStaged = true;
    res.newXrayTag = tag;
    res.xrayStaged = true;
    return true;
}

static bool updateSingbox(const UpdateJob& job, UpdateResult& res, Ctx& c, const std::wstring& tmp, const std::wstring& stg) {
    c.status(ST_CHECK, -1);
    plat::HttpResult r;
    if (!plat::httpGet(kSbApi, r) || r.status != 200) { res.error = httpErr(r, L"GitHub API (sing-box)"); return false; }
    std::string tag = jsonStringField(r.body, "tag_name");
    if (tag.empty() || tag.size() > 40) { res.error = L"GitHub API: no tag_name"; return false; }
    if (tag == job.sbTag && plat::fileExists(exePathOf(ENG_SINGBOX))) return true;

    std::string ver = tag[0] == 'v' ? tag.substr(1) : tag;
    std::string asset = "sing-box-" + ver + "-" + kSbArch + ".zip";
    std::string url, sha;
    if (!findAsset(r.body, asset, url, sha)) { res.error = L"sing-box release: no " + plat::fromUtf8(asset); return false; }
    if (sha.size() != 64) { res.error = L"sing-box release: no checksum"; return false; }
    std::wstring zip = plat::join(tmp, L"sing-box.zip");
    c.status(ST_SINGBOX, 0);
    plat::HttpResult z;
    if (!plat::httpGet(plat::fromUtf8(url), z, zip, "", c.progress(ST_SINGBOX)) || z.status != 200) {
        res.error = httpErr(z, L"sing-box download");
        return false;
    }
    if (plat::sha256File(zip) != sha) { res.error = L"sing-box checksum mismatch"; return false; }
    std::wstring ex = plat::join(tmp, L"sing-box");
    if (!plat::extractZip(zip, ex)) { res.error = L"cannot unpack sing-box"; return false; }
    std::wstring exe = plat::findFile(ex, L"sing-box.exe");
    if (exe.empty()) { res.error = L"sing-box archive: no sing-box.exe"; return false; }
    // libraries shipped next to the exe (e.g. libcronet.dll)
    std::wstring folder = exe.substr(0, exe.find_last_of(L'\\'));
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(plat::join(folder, L"*.dll").c_str(), &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do { plat::moveReplace(plat::join(folder, fd.cFileName), plat::join(stg, fd.cFileName)); } while (FindNextFileW(h, &fd));
        FindClose(h);
    }
    if (!plat::moveReplace(exe, plat::join(stg, L"sing-box.exe"))) { res.error = L"cannot stage sing-box.exe"; return false; }
    res.newSbTag = tag;
    res.sbStaged = true;
    return true;
}

static bool updateWintun(UpdateResult& res, Ctx& c, const std::wstring& tmp, const std::wstring& stg) {
    if (plat::fileExists(plat::join(dir(), L"wintun.dll")) || plat::fileExists(plat::join(stg, L"wintun.dll")))
        return true;
    c.status(ST_WINTUN, 0);
    std::wstring zip = plat::join(tmp, L"wintun.zip");
    plat::HttpResult r;
    if (!plat::httpGet(kWintunUrl, r, zip, "", c.progress(ST_WINTUN)) || r.status != 200) {
        res.error = httpErr(r, L"Wintun download");
        return false;
    }
    if (plat::sha256File(zip) != kWintunSha) { res.error = L"Wintun checksum mismatch"; return false; }
    std::wstring ex = plat::join(tmp, L"wintun");
    if (!plat::extractZip(zip, ex)) { res.error = L"cannot unpack Wintun"; return false; }
    std::wstring dll = plat::findFile(ex, L"wintun.dll", kWintunArch);
    if (dll.empty() || !plat::moveReplace(dll, plat::join(stg, L"wintun.dll"))) {
        res.error = L"Wintun archive: no wintun.dll";
        return false;
    }
    res.wintunStaged = true;
    return true;
}

static bool updateDat(const UpdateJob& job, UpdateResult& res, Ctx& c, const std::wstring& stg) {
    struct F { const wchar_t* remote; const wchar_t* local; const std::string* etagIn; std::string* etagOut; };
    F files[] = {
        { L"geosite.dat", L"rf-geosite.dat", &job.etagSite, &res.etagSite },
        { L"geoip.dat",   L"rf-geoip.dat",   &job.etagIp,   &res.etagIp },
    };
    for (auto& f : files) {
        c.status(ST_RULES, 0);
        bool have = plat::fileExists(plat::join(dir(), f.local));
        std::wstring url = std::wstring(kDatBase) + f.remote;
        std::wstring out = plat::join(stg, f.local);
        plat::HttpResult r;
        if (!plat::httpGet(url, r, out, have ? *f.etagIn : std::string(), c.progress(ST_RULES))) {
            res.error = httpErr(r, L"rule lists");
            return false;
        }
        if (r.status == 304) { *f.etagOut = *f.etagIn; continue; }
        if (plat::fileSize(out) < 1024) { res.error = L"rule lists: file too small"; DeleteFileW(out.c_str()); return false; }
        plat::HttpResult s;
        if (plat::httpGet(url + L".sha256sum", s) && s.status == 200) {
            std::string want = findSha256(s.body);
            if (!want.empty() && want != plat::sha256File(out)) {
                res.error = L"rule lists: checksum mismatch";
                DeleteFileW(out.c_str());
                return false;
            }
        }
        *f.etagOut = r.etag;
        res.datStaged = true;
    }
    return true;
}

// sing-box rule sets: runetfreedom first (Russian lists + all v2fly categories),
// SagerNet's sing-geosite / sing-geoip as a fallback.
static bool fetchSrs(const std::string& name, bool force, UpdateResult& res, Ctx& c, const std::wstring& stg) {
    std::wstring wname = plat::fromUtf8(name);
    std::wstring have = plat::join(srsDir(), wname + L".srs");
    std::string etag;
    if (!force && plat::fileExists(have)) plat::readFile(have + L".etag", etag);
    bool site = name.compare(0, 8, "geosite-") == 0;
    std::wstring urls[2] = {
        std::wstring(kSrsRf) + (site ? L"rule-set-geosite/" : L"rule-set-geoip/") + wname + L".srs",
        std::wstring(site ? kSrsSiteSn : kSrsIpSn) + wname + L".srs",
    };
    plat::ensureDir(plat::join(stg, L"srs"));
    std::wstring out = plat::join(plat::join(stg, L"srs"), wname + L".srs");
    plat::HttpResult r;
    for (int i = 0; i < 2; ++i) {
        c.status(ST_SRS, -1);
        if (!plat::httpGet(urls[i], r, out, etag, c.progress(ST_SRS))) {
            if (r.status == 0) { res.error = httpErr(r, (L"rule set " + wname).c_str()); return false; }
        }
        if (r.status == 304) return true;
        if (r.status == 200) break;
        if (r.status != 404) { res.error = httpErr(r, (L"rule set " + wname).c_str()); return false; }
        etag.clear();   // a different source: no conditional request
    }
    if (r.status != 200) { res.error = L"rule set not found: " + wname; return false; }
    if (plat::fileSize(out) < 16) { DeleteFileW(out.c_str()); res.error = L"rule set too small: " + wname; return false; }
    plat::writeFile(out + L".etag", r.etag);
    res.srsStaged = true;
    return true;
}

static bool updateSrs(const UpdateJob& job, UpdateResult& res, Ctx& c, const std::wstring& stg) {
    std::vector<std::string> list = missingSrs(job.srsNeed);
    if (job.srsRefresh) {   // refresh everything we already have
        WIN32_FIND_DATAW fd;
        HANDLE h = FindFirstFileW(plat::join(srsDir(), L"*.srs").c_str(), &fd);
        if (h != INVALID_HANDLE_VALUE) {
            do {
                std::wstring n = fd.cFileName;
                list.push_back(plat::toUtf8(n.substr(0, n.size() - 4)));
            } while (FindNextFileW(h, &fd));
            FindClose(h);
        }
    }
    for (auto& s : list) if (!fetchSrs(s, false, res, c, stg)) return false;
    return true;
}

static bool updateApp(const UpdateJob& job, UpdateResult& res, Ctx& c) {
    c.status(ST_CHECK, -1);
    plat::HttpResult r;
    std::wstring api = L"https://api.github.com/repos/" + plat::fromUtf8(NINERAY_REPO) + L"/releases/latest";
    if (!plat::httpGet(api, r)) { res.error = httpErr(r, L"GitHub API (NineRay)"); return false; }
    if (r.status == 404) return true;                 // no releases published yet
    if (r.status != 200) { res.error = httpErr(r, L"GitHub API (NineRay)"); return false; }
    std::string tag = jsonStringField(r.body, "tag_name");
    if (tag.empty() || !versionNewer(tag, job.appVersion)) return true;
    std::string url, sha;
    if (!findAsset(r.body, "NineRay.exe", url, sha)) return true;   // release without a build (yet)
    if (sha.size() != 64) {
        std::string surl, dummy;
        if (findAsset(r.body, "NineRay.exe.sha256", surl, dummy)) {
            plat::HttpResult s;
            if (plat::httpGet(plat::fromUtf8(surl), s) && s.status == 200) sha = findSha256(s.body);
        }
    }
    if (sha.size() != 64) { res.error = L"NineRay update: no checksum"; return false; }
    c.status(ST_APP, 0);
    std::wstring out = stagedAppPath();
    plat::HttpResult z;
    if (!plat::httpGet(plat::fromUtf8(url), z, out, "", c.progress(ST_APP)) || z.status != 200) {
        res.error = httpErr(z, L"NineRay download");
        return false;
    }
    if (plat::sha256File(out) != sha) { DeleteFileW(out.c_str()); res.error = L"NineRay update: checksum mismatch"; return false; }
    res.newAppTag = tag;
    res.appStaged = true;
    return true;
}

struct JobBox { UpdateJob job; };

static DWORD WINAPI updateThread(LPVOID p) {
    UpdateJob job = ((JobBox*)p)->job;
    delete (JobBox*)p;
    UpdateResult* res = new UpdateResult();
    res->connectAfter = job.connectAfter;
    res->manual = job.manual;
    res->etagSite = job.etagSite;
    res->etagIp = job.etagIp;
    Ctx c{ job.hwnd };

    std::wstring stg = stagingDir();
    plat::ensureDir(dir());
    plat::ensureDir(stg);   // keep files staged by an earlier run that wasn't applied yet
    std::wstring tmp = plat::join(plat::tempDir(), L"update");
    plat::deleteTree(tmp);
    plat::ensureDir(tmp);

    // Each part reports its own error; later parts still run so one broken
    // source doesn't block the rest.
    std::wstring firstErr;
    auto step = [&](bool ok) { if (!ok) { if (firstErr.empty()) firstErr = res->error; res->error.clear(); } };
    if (job.xray) step(updateXray(job, *res, c, tmp, stg));
    if (job.singbox) step(updateSingbox(job, *res, c, tmp, stg));
    if (job.xray || job.singbox) step(updateWintun(*res, c, tmp, stg));
    if (job.dat) step(updateDat(job, *res, c, stg));
    if (job.srsRefresh || !job.srsNeed.empty()) step(updateSrs(job, *res, c, stg));
    if (job.app) step(updateApp(job, *res, c));
    res->ok = firstErr.empty();
    res->error = firstErr;
    plat::deleteTree(tmp);

    g_updating = false;
    if (!PostMessageW(job.hwnd, WM_UPD_DONE, 0, (LPARAM)res)) delete res;
    return 0;
}

bool startUpdate(const UpdateJob& job) {
    bool expected = false;
    if (!g_updating.compare_exchange_strong(expected, true)) return false;
    JobBox* b = new JobBox{ job };
    HANDLE th = CreateThread(nullptr, 0, updateThread, b, 0, nullptr);
    if (!th) { delete b; g_updating = false; return false; }
    CloseHandle(th);
    return true;
}

static bool moveAll(const std::wstring& from, const std::wstring& to, std::wstring& err) {
    bool ok = true;
    plat::ensureDir(to);
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(plat::join(from, L"*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return true;
    do {
        std::wstring n = fd.cFileName;
        if (n == L"." || n == L"..") continue;
        std::wstring src = plat::join(from, n), dst = plat::join(to, n);
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) { if (!moveAll(src, dst, err)) ok = false; continue; }
        if (!plat::moveReplace(src, dst)) { ok = false; err = L"cannot replace " + n; }
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    return ok;
}

bool applyStaged(const UpdateResult& r, std::wstring& err) {
    std::wstring stg = stagingDir();
    bool ok = moveAll(stg, dir(), err);
    if (ok && r.xrayStaged && !r.newXrayTag.empty()) plat::writeFile(versionFile(ENG_XRAY), r.newXrayTag);
    if (ok && r.sbStaged && !r.newSbTag.empty()) plat::writeFile(versionFile(ENG_SINGBOX), r.newSbTag);
    if (ok) plat::deleteTree(stg);
    return ok;
}

} // namespace core
