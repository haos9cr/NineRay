// tester.cpp - see tester.h. Author: haos9cr. MIT License.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <winhttp.h>
#include <algorithm>
#include <string>
#include "tester.h"
#include "core.h"
#include "platform.h"

#pragma comment(lib, "ws2_32.lib")
#pragma comment(lib, "winhttp.lib")

namespace tester {
namespace {

const wchar_t* kPingHost = L"www.gstatic.com";
const wchar_t* kPingPath = L"/generate_204";
const wchar_t* kSpeedHost = L"speed.cloudflare.com";
const wchar_t* kSpeedPath = L"/__down?bytes=50000000";
const DWORD kSpeedMs = 8000;   // measure for at most this long

struct WinsockInit {
    WinsockInit() { WSADATA w; WSAStartup(MAKEWORD(2, 2), &w); }
} g_winsock;

// One job object for every test core: closing NineRay (or a crash) kills them.
HANDLE testJob() {
    static HANDLE job = [] {
        HANDLE j = CreateJobObjectW(nullptr, nullptr);
        if (j) {
            JOBOBJECT_EXTENDED_LIMIT_INFORMATION li = {};
            li.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
            SetInformationJobObject(j, JobObjectExtendedLimitInformation, &li, sizeof(li));
        }
        return j;
    }();
    return job;
}

int freePort() {
    SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (s == INVALID_SOCKET) return 0;
    sockaddr_in a = {};
    a.sin_family = AF_INET;
    a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    int port = 0;
    if (bind(s, (sockaddr*)&a, sizeof(a)) == 0) {
        int len = sizeof(a);
        if (getsockname(s, (sockaddr*)&a, &len) == 0) port = ntohs(a.sin_port);
    }
    closesocket(s);
    return port;
}

bool portOpen(int port) {
    SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (s == INVALID_SOCKET) return false;
    sockaddr_in a = {};
    a.sin_family = AF_INET;
    a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    a.sin_port = htons((u_short)port);
    bool ok = connect(s, (sockaddr*)&a, sizeof(a)) == 0;
    closesocket(s);
    return ok;
}

struct Inet {
    HINTERNET h = nullptr;
    explicit Inet(HINTERNET x = nullptr) : h(x) {}
    ~Inet() { if (h) WinHttpCloseHandle(h); }
    operator HINTERNET() const { return h; }
};

HINTERNET openSession(int proxyPort) {
    std::wstring proxy = L"http=127.0.0.1:" + std::to_wstring(proxyPort) + L";https=127.0.0.1:" + std::to_wstring(proxyPort);
    HINTERNET s = WinHttpOpen(L"NineRay-check", WINHTTP_ACCESS_TYPE_NAMED_PROXY, proxy.c_str(), L"<-loopback>", 0);
    if (s) WinHttpSetTimeouts(s, 5000, 6000, 6000, 8000);
    return s;
}

std::wstring errText(DWORD e) {
    switch (e) {
        case ERROR_WINHTTP_TIMEOUT: return L"timeout";
        case ERROR_WINHTTP_CANNOT_CONNECT: return L"no connection";
        case ERROR_WINHTTP_CONNECTION_ERROR: return L"connection reset";
        case ERROR_WINHTTP_SECURE_FAILURE: return L"TLS error";
        case ERROR_WINHTTP_NAME_NOT_RESOLVED: return L"name not resolved";
        default: return L"error " + std::to_wstring(e);
    }
}

// Delay: three requests on one kept-alive connection through the proxy; the best of
// the 2nd and 3rd is one round trip through the server to the site.
Result measurePing(int port) {
    Result r;
    Inet session(openSession(port));
    if (!session.h) { r.error = errText(GetLastError()); return r; }
    Inet conn(WinHttpConnect(session, kPingHost, INTERNET_DEFAULT_HTTPS_PORT, 0));
    if (!conn.h) { r.error = errText(GetLastError()); return r; }
    int times[3];
    int n = 0;
    for (int i = 0; i < 3; ++i) {
        Inet req(WinHttpOpenRequest(conn, L"GET", kPingPath, nullptr, WINHTTP_NO_REFERER,
                                    WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE));
        if (!req.h) { r.error = errText(GetLastError()); return r; }
        ULONGLONG t0 = GetTickCount64();
        if (!WinHttpSendRequest(req, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
            !WinHttpReceiveResponse(req, nullptr)) {
            if (n == 0) { r.error = errText(GetLastError()); return r; }
            break;
        }
        DWORD status = 0, sz = sizeof(status);
        WinHttpQueryHeaders(req, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX,
                            &status, &sz, WINHTTP_NO_HEADER_INDEX);
        char sink[512];
        DWORD got = 0;
        while (WinHttpReadData(req, sink, sizeof(sink), &got) && got) {}
        int ms = (int)(GetTickCount64() - t0);
        if (status != 204 && status != 200) { r.error = L"HTTP " + std::to_wstring(status); return r; }
        times[n++] = ms;
    }
    int best = times[0];   // the 1st includes the connection setup: only a fallback
    if (n > 1) best = *std::min_element(times + 1, times + n);
    r.ok = true;
    r.ms = std::max(1, best);
    return r;
}

Result measureSpeed(int port) {
    Result r;
    Inet session(openSession(port));
    if (!session.h) { r.error = errText(GetLastError()); return r; }
    WinHttpSetTimeouts(session, 6000, 8000, 8000, 10000);
    Inet conn(WinHttpConnect(session, kSpeedHost, INTERNET_DEFAULT_HTTPS_PORT, 0));
    if (!conn.h) { r.error = errText(GetLastError()); return r; }
    Inet req(WinHttpOpenRequest(conn, L"GET", kSpeedPath, nullptr, WINHTTP_NO_REFERER,
                                WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE));
    if (!req.h) { r.error = errText(GetLastError()); return r; }
    if (!WinHttpSendRequest(req, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
        !WinHttpReceiveResponse(req, nullptr)) {
        r.error = errText(GetLastError());
        return r;
    }
    DWORD status = 0, sz = sizeof(status);
    WinHttpQueryHeaders(req, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX,
                        &status, &sz, WINHTTP_NO_HEADER_INDEX);
    if (status != 200) { r.error = L"HTTP " + std::to_wstring(status); return r; }
    static char buf[1 << 16];
    uint64_t bytes = 0;
    ULONGLONG t0 = GetTickCount64(), now = t0;
    for (;;) {
        DWORD got = 0;
        if (!WinHttpReadData(req, buf, sizeof(buf), &got)) break;
        if (got == 0) break;
        bytes += got;
        now = GetTickCount64();
        if (now - t0 >= kSpeedMs) break;
    }
    double sec = std::max(0.001, (now - t0) / 1000.0);
    if (bytes < 64 * 1024) { r.error = L"too little data"; return r; }
    r.ok = true;
    r.mbps = bytes * 8.0 / sec / 1e6;
    return r;
}

std::string testConfig(int engine, const std::string& outbound, int port) {
    std::string p = std::to_string(port);
    if (engine == core::ENG_SINGBOX)
        return "{\"log\":{\"level\":\"error\"},\"dns\":{\"servers\":[{\"type\":\"local\",\"tag\":\"local\"}]},"
               "\"inbounds\":[{\"type\":\"http\",\"tag\":\"in\",\"listen\":\"127.0.0.1\",\"listen_port\":" + p + "}],"
               "\"outbounds\":[" + outbound + "],"
               "\"route\":{\"default_domain_resolver\":\"local\",\"final\":\"proxy\"}}";
    return "{\"log\":{\"loglevel\":\"error\"},"
           "\"inbounds\":[{\"tag\":\"in\",\"listen\":\"127.0.0.1\",\"port\":" + p + ",\"protocol\":\"http\",\"settings\":{}}],"
           "\"outbounds\":[" + outbound + "]}";
}

}  // namespace

Result run(int engine, const std::string& outbound, int kind) {
    Result r;
    std::wstring exe = core::exePathOf(engine);
    if (!plat::fileExists(exe)) { r.error = L"core not downloaded yet"; return r; }
    int port = freePort();
    if (!port) { r.error = L"no free port"; return r; }
    std::string cfg = testConfig(engine, outbound, port);

    SECURITY_ATTRIBUTES sa = { sizeof(sa), nullptr, TRUE };
    HANDLE rd = nullptr, wr = nullptr;
    if (!CreatePipe(&rd, &wr, &sa, 0)) { r.error = L"pipe"; return r; }
    SetHandleInformation(wr, HANDLE_FLAG_INHERIT, 0);
    HANDLE nul = CreateFileW(L"NUL", GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, OPEN_EXISTING, 0, nullptr);

    std::wstring cmd = L"\"" + exe + L"\" " +
                       (engine == core::ENG_SINGBOX ? L"run -c stdin --disable-color" : L"run -config stdin: -format json");
    STARTUPINFOW si = { sizeof(si) };
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdInput = rd;
    si.hStdOutput = nul;
    si.hStdError = nul;
    PROCESS_INFORMATION pi = {};
    std::wstring dirOf = core::dir();
    BOOL started = CreateProcessW(nullptr, &cmd[0], nullptr, nullptr, TRUE, CREATE_NO_WINDOW | CREATE_SUSPENDED,
                                  nullptr, dirOf.c_str(), &si, &pi);
    CloseHandle(rd);
    if (nul != INVALID_HANDLE_VALUE) CloseHandle(nul);
    if (!started) {
        CloseHandle(wr);
        r.error = L"cannot start the core";
        return r;
    }
    if (testJob()) AssignProcessToJobObject(testJob(), pi.hProcess);
    ResumeThread(pi.hThread);
    CloseHandle(pi.hThread);
    DWORD w = 0;
    WriteFile(wr, cfg.data(), (DWORD)cfg.size(), &w, nullptr);
    CloseHandle(wr);
    SecureZeroMemory(&cfg[0], cfg.size());

    bool up = false;
    for (int i = 0; i < 60 && !up; ++i) {   // up to ~6 s for the core to listen
        if (WaitForSingleObject(pi.hProcess, 0) == WAIT_OBJECT_0) break;
        up = portOpen(port);
        if (!up) Sleep(100);
    }
    if (!up) r.error = L"the core did not start";
    else r = kind == SPEED ? measureSpeed(port) : measurePing(port);

    TerminateProcess(pi.hProcess, 0);
    WaitForSingleObject(pi.hProcess, 3000);
    CloseHandle(pi.hProcess);
    return r;
}

Result viaPort(int port) {
    if (!portOpen(port)) { Result r; r.error = L"no local port"; return r; }
    return measurePing(port);
}

}  // namespace tester
