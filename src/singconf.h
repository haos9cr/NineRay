// singconf.h - builds the sing-box JSON config (TUN + routing + DNS) for
// protocols Xray doesn't handle well (Hysteria2). Same routing lists and
// options as xrayconf. Author: haos9cr. MIT License.
#pragma once
#include <string>
#include <vector>
#include "rules.h"

namespace sconf {

struct Options {
    bool ipv6 = true;
    bool leakProtect = true;   // strict_route: blocks DNS leaks via other interfaces
    bool blockAds = false;
    int socksPort = 10808;     // local mixed (SOCKS5/HTTP) proxy; HTTP also on +1
    std::string outbound;      // proxy outbound JSON (tag "proxy")
    std::string serverHost;
    std::string srsDir;        // folder with the .srs rule sets (UTF-8)
    rules::List list;
};

std::string build(const Options& o);

// Rule-set names the config needs, e.g. "geosite-ru-blocked", "geoip-ru"
// (files <name>.srs in srsDir).
std::vector<std::string> neededRuleSets(const rules::List& l, bool blockAds);

} // namespace sconf
