// tester.h - server checks: delay and download speed through a server, and the
// "is the VPN really carrying traffic" check through the running core.
// Author: haos9cr. MIT License.
#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <string>

namespace tester {

enum Kind { PING = 0, SPEED };

struct Result {
    bool ok = false;
    int ms = -1;           // PING: best round trip through the server
    double mbps = -1;      // SPEED: megabits per second
    std::wstring error;
};

// Runs on a worker thread. Starts a private core (engine: core::ENG_*) whose only
// outbound is 'outbound' (tag "proxy"), with an HTTP inbound on a free localhost port,
// measures through it and stops it. The core is killed if NineRay exits meanwhile.
Result run(int engine, const std::string& outbound, int kind);

// Delay of a request through a local HTTP proxy port (the running core's check inbound).
Result viaPort(int port);

}  // namespace tester
