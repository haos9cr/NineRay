// sysproxy.cpp - Windows (WinINet) proxy settings for system proxy mode.
// Separate from platform.cpp because <wininet.h> and <winhttp.h> clash.
// Author: haos9cr. MIT License.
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
#include <wininet.h>
#include <cstdio>

#pragma comment(lib, "wininet.lib")
#pragma comment(lib, "advapi32.lib")

namespace plat {

// ---------------------------------------------------------------------------
// System proxy
// ---------------------------------------------------------------------------
static bool queryProxy(DWORD& flags, std::wstring& server, std::wstring& bypass, std::wstring& pac) {
    INTERNET_PER_CONN_OPTIONW opt[4] = {};
    opt[0].dwOption = INTERNET_PER_CONN_FLAGS;
    opt[1].dwOption = INTERNET_PER_CONN_PROXY_SERVER;
    opt[2].dwOption = INTERNET_PER_CONN_PROXY_BYPASS;
    opt[3].dwOption = INTERNET_PER_CONN_AUTOCONFIG_URL;
    INTERNET_PER_CONN_OPTION_LISTW list = {};
    list.dwSize = sizeof(list);
    list.dwOptionCount = 4;
    list.pOptions = opt;
    DWORD sz = sizeof(list);
    if (!InternetQueryOptionW(nullptr, INTERNET_OPTION_PER_CONNECTION_OPTION, &list, &sz)) return false;
    flags = opt[0].Value.dwValue;
    auto take = [](LPWSTR s) { std::wstring r = s ? s : L""; if (s) GlobalFree(s); return r; };
    server = take(opt[1].Value.pszValue);
    bypass = take(opt[2].Value.pszValue);
    pac = take(opt[3].Value.pszValue);
    return true;
}

static bool setProxy(DWORD flags, const std::wstring& server, const std::wstring& bypass, const std::wstring& pac) {
    INTERNET_PER_CONN_OPTIONW opt[4] = {};
    opt[0].dwOption = INTERNET_PER_CONN_FLAGS;
    opt[0].Value.dwValue = flags;
    opt[1].dwOption = INTERNET_PER_CONN_PROXY_SERVER;
    opt[1].Value.pszValue = (LPWSTR)server.c_str();
    opt[2].dwOption = INTERNET_PER_CONN_PROXY_BYPASS;
    opt[2].Value.pszValue = (LPWSTR)bypass.c_str();
    opt[3].dwOption = INTERNET_PER_CONN_AUTOCONFIG_URL;
    opt[3].Value.pszValue = (LPWSTR)pac.c_str();
    INTERNET_PER_CONN_OPTION_LISTW list = {};
    list.dwSize = sizeof(list);
    list.dwOptionCount = 4;
    list.pOptions = opt;
    bool ok = InternetSetOptionW(nullptr, INTERNET_OPTION_PER_CONNECTION_OPTION, &list, sizeof(list)) != FALSE;
    InternetSetOptionW(nullptr, INTERNET_OPTION_SETTINGS_CHANGED, nullptr, 0);
    InternetSetOptionW(nullptr, INTERNET_OPTION_REFRESH, nullptr, 0);
    return ok;
}

static void regPutStr(HKEY k, const wchar_t* name, const std::wstring& v) {
    RegSetValueExW(k, name, 0, REG_SZ, (const BYTE*)v.c_str(), (DWORD)((v.size() + 1) * sizeof(wchar_t)));
}
static std::wstring regTakeStr(HKEY k, const wchar_t* name) {
    wchar_t buf[2048] = {};
    DWORD sz = sizeof(buf) - sizeof(wchar_t), type = 0;
    if (RegQueryValueExW(k, name, nullptr, &type, (BYTE*)buf, &sz) != ERROR_SUCCESS || type != REG_SZ) return L"";
    return buf;
}

bool systemProxyEnable(int httpPort, const wchar_t* backupKey) {
    HKEY k;
    if (!systemProxyPending(backupKey)) {   // keep the user's own settings to put back later
        DWORD flags = PROXY_TYPE_DIRECT;
        std::wstring server, bypass, pac;
        queryProxy(flags, server, bypass, pac);
        if (RegCreateKeyExW(HKEY_CURRENT_USER, backupKey, 0, nullptr, 0, KEY_SET_VALUE, nullptr, &k, nullptr) == ERROR_SUCCESS) {
            RegSetValueExW(k, L"Flags", 0, REG_DWORD, (const BYTE*)&flags, sizeof(flags));
            regPutStr(k, L"Server", server);
            regPutStr(k, L"Bypass", bypass);
            regPutStr(k, L"Pac", pac);
            RegCloseKey(k);
        }
    }
    wchar_t srv[64];
    swprintf_s(srv, L"127.0.0.1:%d", httpPort);
    return setProxy(PROXY_TYPE_DIRECT | PROXY_TYPE_PROXY, srv,
                    L"localhost;127.*;10.*;172.16.*;172.17.*;172.18.*;172.19.*;172.20.*;172.21.*;172.22.*;"
                    L"172.23.*;172.24.*;172.25.*;172.26.*;172.27.*;172.28.*;172.29.*;172.30.*;172.31.*;192.168.*;<local>",
                    L"");
}

bool systemProxyPending(const wchar_t* backupKey) {
    HKEY k;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, backupKey, 0, KEY_QUERY_VALUE, &k) != ERROR_SUCCESS) return false;
    DWORD type = 0, sz = 0;
    bool has = RegQueryValueExW(k, L"Flags", nullptr, &type, nullptr, &sz) == ERROR_SUCCESS;
    RegCloseKey(k);
    return has;
}

void systemProxyRestore(const wchar_t* backupKey) {
    HKEY k;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, backupKey, 0, KEY_QUERY_VALUE, &k) != ERROR_SUCCESS) return;
    DWORD flags = PROXY_TYPE_DIRECT, sz = sizeof(flags), type = 0;
    if (RegQueryValueExW(k, L"Flags", nullptr, &type, (BYTE*)&flags, &sz) != ERROR_SUCCESS) { RegCloseKey(k); return; }
    std::wstring server = regTakeStr(k, L"Server"), bypass = regTakeStr(k, L"Bypass"), pac = regTakeStr(k, L"Pac");
    RegCloseKey(k);
    setProxy(flags, server, bypass, pac);
    RegDeleteKeyW(HKEY_CURRENT_USER, backupKey);
}

} // namespace plat
