// xrayconf.h - builds the complete Xray JSON config (TUN or local proxy,
// routing, DNS). Author: haos9cr. MIT License.
#pragma once
#include <string>
#include "rules.h"
#include "netopts.h"

namespace xconf {

struct Options {
    netopts::Opts net;
    std::string outbound;      // proxy outbound JSON (tag "proxy")
    std::string serverHost;    // proxy server name: resolved by the direct DNS
    rules::List list;          // routing list (its base decides the rest)
};

std::string build(const Options& o);

// Name of the TUN adapter (both cores use it; also used to read traffic counters).
extern const wchar_t* const kTunName;

} // namespace xconf
