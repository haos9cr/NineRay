// xrayconf.h - builds the complete Xray JSON config (TUN + routing + DNS).
// Author: haos9cr. MIT License.
#pragma once
#include <string>
#include "rules.h"

namespace xconf {

struct Options {
    bool ipv6 = true;          // route IPv6 into the tunnel too
    bool leakProtect = true;   // WFP filters against DNS leaks
    bool blockAds = false;
    int socksPort = 10808;     // local SOCKS5 (HTTP on +1), 0 = off
    std::string outbound;      // proxy outbound JSON (tag "proxy")
    std::string serverHost;    // proxy server name: resolved by the domestic DNS, directly
    rules::List list;          // routing list (its base decides the rest)
};

std::string build(const Options& o);

// Name of the TUN adapter (both cores use it; also used to read traffic counters).
extern const wchar_t* const kTunName;

} // namespace xconf
