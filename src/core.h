// core.h - the proxy cores (Xray, sing-box): start/stop and log capture, and
// the updater that keeps the cores, wintun.dll, rule lists and NineRay itself
// current. Author: haos9cr. MIT License.
#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <string>
#include <vector>

namespace core {

// Window messages posted to the UI thread.
static const UINT WM_CORE_LINE = WM_APP + 10;   // wParam: run id, lParam: std::string* (delete it)
static const UINT WM_CORE_EXIT = WM_APP + 11;   // wParam: run id, lParam: exit code
static const UINT WM_UPD_STATUS = WM_APP + 12;  // wParam: Stage, lParam: percent or -1
static const UINT WM_UPD_DONE = WM_APP + 13;    // lParam: UpdateResult* (delete it)

enum Engine { ENG_XRAY = 0, ENG_SINGBOX };

std::wstring dir();          // <exe folder>\core
std::wstring srsDir();       // <exe folder>\core\srs
std::wstring exePathOf(int engine);
std::string installedVersion(int engine);   // tag, "" if not installed

enum Missing { MISS_NONE = 0, MISS_CORE = 1, MISS_WINTUN = 2, MISS_RULES = 4 };
// What the engine still needs before it can start. For sing-box 'srs' lists
// the rule sets the config refers to.
int missing(int engine, const std::vector<std::string>& srs = {});
std::vector<std::string> missingSrs(const std::vector<std::string>& srs);

// --- running a core ----------------------------------------------------------------
class Runner {
public:
    ~Runner();
    // Starts the core with the config fed through stdin (never written to disk).
    // 'viaFile' is the fallback for a core that can't read stdin: a temp file,
    // deleted again as soon as the core has read it (see forgetFile()).
    bool start(HWND notify, int engine, const std::string& config, std::wstring& err, bool viaFile = false);
    void stop();               // Ctrl+C (clean shutdown: routes, filters), then kill
    // The same on a worker thread; 'doneMsg' is posted to 'notify' when the process is
    // gone. Returns false when there was nothing to stop (no message then).
    bool stopAsync(HWND notify, UINT doneMsg);
    bool running() const;
    UINT runId() const { return id_; }
    int engine() const { return engine_; }
    void forgetFile();
private:
    HANDLE proc_ = nullptr;
    HANDLE job_ = nullptr;
    DWORD pid_ = 0;
    UINT id_ = 0;
    int engine_ = ENG_XRAY;
    std::wstring tmpFile_;
};

// --- updates -------------------------------------------------------------------------
enum Stage { ST_NONE = 0, ST_CHECK, ST_XRAY, ST_SINGBOX, ST_WINTUN, ST_RULES, ST_SRS, ST_APP };

struct UpdateJob {
    HWND hwnd = nullptr;
    bool xray = false, singbox = false, dat = false, srsRefresh = false, app = false;
    std::vector<std::string> srsNeed;          // rule sets to fetch if missing
    bool connectAfter = false;                 // passed back in the result
    bool manual = false;                       // passed back in the result
    std::string xrayTag, sbTag, etagSite, etagIp, appVersion;
};

struct UpdateResult {
    bool ok = true;
    std::wstring error;
    bool connectAfter = false, manual = false;
    bool xrayStaged = false, sbStaged = false, wintunStaged = false, datStaged = false, srsStaged = false;
    bool appStaged = false;
    std::string newXrayTag, newSbTag, newAppTag, etagSite, etagIp;
    bool coreStaged() const { return xrayStaged || sbStaged || wintunStaged || datStaged || srsStaged; }
};

bool startUpdate(const UpdateJob& job);   // false if one is already running
bool updating();
// Moves downloaded core files into place. The cores must not be running.
bool applyStaged(const UpdateResult& r, std::wstring& err);
// Path of the downloaded new NineRay.exe (valid when appStaged).
std::wstring stagedAppPath();

// "v1.2.3" > "1.2" ?
bool versionNewer(const std::string& a, const std::string& b);

} // namespace core
