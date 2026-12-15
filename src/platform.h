// platform.h - Win32 OS utilities for NineRay: files, HTTP (WinHTTP), SHA-256,
// DPAPI, clipboard, hidden child processes, zip extraction, autostart task.
// Author: haos9cr. MIT License.
#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <string>
#include <vector>
#include <functional>
#include <cstdint>

namespace plat {

// --- paths / files ----------------------------------------------------------
std::wstring exePath();
std::wstring exeDir();
std::wstring dataDir();      // %APPDATA%\NineRay (created on demand)
std::wstring tempDir();      // %TEMP%\NineRay (created on demand)
std::wstring join(const std::wstring& a, const std::wstring& b);

bool fileExists(const std::wstring& p);
bool dirExists(const std::wstring& p);
bool ensureDir(const std::wstring& p);          // creates intermediate folders
uint64_t fileTime(const std::wstring& p);       // last write (FILETIME ticks), 0 if missing
uint64_t fileSize(const std::wstring& p);
bool readFile(const std::wstring& p, std::string& out);
bool writeFile(const std::wstring& p, const std::string& data);   // temp file + rename
bool moveReplace(const std::wstring& from, const std::wstring& to);
void deleteTree(const std::wstring& dir);
// Recursive search for a file named 'name' whose full path contains 'mustContain'
// (case-insensitive, may be empty). Returns "" when not found.
std::wstring findFile(const std::wstring& dir, const std::wstring& name, const std::wstring& mustContain = L"");

std::string toUtf8(const std::wstring& s);
std::wstring fromUtf8(const std::string& s);

// --- HTTP ---------------------------------------------------------------------
struct HttpResult {
    int status = 0;            // HTTP status (0 = network error)
    std::string body;          // when not saving to a file
    std::string etag;
    std::wstring error;
};
using Progress = std::function<void(uint64_t done, uint64_t total)>;
// GET 'url' (redirects followed). With 'saveTo', a 200 body goes to that file.
// 'ifNoneMatch' makes the request conditional (304 = unchanged).
bool httpGet(const std::wstring& url, HttpResult& r, const std::wstring& saveTo = L"",
             const std::string& ifNoneMatch = "", const Progress& progress = nullptr);

std::string sha256File(const std::wstring& path);   // lowercase hex, "" on error

// --- DPAPI (current user) -------------------------------------------------------
bool protect(const std::string& plain, std::string& blob);
bool unprotect(const std::string& blob, std::string& plain);

// --- misc ---------------------------------------------------------------------
std::wstring clipboardText(HWND owner);
bool isElevated();
// Runs a command line without a window; optionally waits and collects output.
bool runHidden(const std::wstring& cmdline, DWORD timeoutMs, DWORD* exitCode = nullptr,
               std::string* output = nullptr);
bool extractZip(const std::wstring& zip, const std::wstring& destDir);   // via Windows tar.exe

// Autostart at logon via Task Scheduler, "run with highest privileges" (no UAC prompt).
bool setAutostart(bool on, std::wstring& err);

// System (WinINet) proxy for the current user. enable() remembers the previous
// settings in 'backupKey' (HKCU) so restore() works even after a crash.
bool systemProxyEnable(int httpPort, const wchar_t* backupKey);
void systemProxyRestore(const wchar_t* backupKey);
bool systemProxyPending(const wchar_t* backupKey);   // a backup exists = ours is still set

void openInEditor(const std::wstring& path);
void showInExplorer(const std::wstring& path);
void openFolder(const std::wstring& path);

} // namespace plat
