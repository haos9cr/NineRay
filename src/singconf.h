// singconf.h - builds the sing-box JSON config (TUN + routing + DNS) for
// protocols Xray doesn't handle well (Hysteria2). Same routing lists and
// options as xrayconf. Author: haos9cr. MIT License.
#pragma once
#include <string>
#include <vector>
#include "rules.h"
#include "netopts.h"

namespace sconf {

struct Options {
    netopts::Opts net;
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
