// xrayconf.cpp - see xrayconf.h. Author: haos9cr. MIT License.
//
// Traffic path: Windows -> TUN adapter "NineRay" (Xray's own tun inbound,
// routes and WFP leak filters set up by Xray) -> routing rules -> proxy / direct.
// DNS: the TUN adapter's resolver (1.1.1.1) is captured on port 53 and answered
// by Xray's DNS module; queries for proxied names go out as DoH through the
// proxy, the rest to a domestic resolver directly (depends on the base).
//
// Rule lists: "rf-geosite.dat" / "rf-geoip.dat" from runetfreedom/russia-v2ray-rules-dat
// (all v2fly categories + ru-blocked etc.), next to xray.exe. geoip:ru / geoip:private
// come from Xray's bundled geoip.dat.
#include "xrayconf.h"
#include "links.h"
#include <cctype>
#include <cstring>
#include <algorithm>

namespace xconf {

const wchar_t* const kTunName = L"NineRay";

using links::jstr;
using namespace rules;

static bool startsWith(const std::string& s, const char* p) {
    size_t n = strlen(p);
    return s.size() >= n && s.compare(0, n, p) == 0;
}

static std::string jarr(const std::vector<std::string>& v) {
    std::string o = "[";
    for (size_t i = 0; i < v.size(); ++i) { if (i) o += ","; o += jstr(v[i]); }
    return o + "]";
}

static std::string mapDomain(const std::string& d) {
    if (startsWith(d, "geosite:")) return "ext:rf-geosite.dat:" + d.substr(8);
    return d;
}

static std::string mapIp(const std::string& i) {
    if (startsWith(i, "geoip:")) {
        std::string t = i.substr(6);
        if (t == "ru" || t == "private" || t == "cn" || t == "ir") return i;   // Xray's bundled geoip.dat
        return "ext:rf-geoip.dat:" + t;
    }
    return i;
}

static std::string mapProcess(std::string p) {
    // Xray: bare names match without ".exe"; paths keep it (forward slashes)
    if (p.find('/') == std::string::npos && p.size() > 4) {
        std::string tail = p.substr(p.size() - 4);
        for (auto& c : tail) c = (char)tolower((unsigned char)c);
        if (tail == ".exe") p = p.substr(0, p.size() - 4);
    }
    return p;
}

static const char* outTag(int act) {
    return act == ACT_BLOCK ? "block" : act == ACT_DIRECT ? "direct" : "proxy";
}

static const char* kRemoteDns = "https://1.1.1.1/dns-query";
static const char* kLocalDns = "77.88.8.8";

std::string build(const Options& o) {
    const List& L = o.list;
    const std::string sniff = "\"sniffing\":{\"enabled\":true,\"destOverride\":[\"http\",\"tls\",\"quic\"],\"routeOnly\":true}";

    // names the user sends through the server / directly (for picking the resolver)
    std::vector<std::string> proxyNames, directNames;
    for (auto& r : L.rules) {
        for (auto& d : r.domain) {
            if (r.action == ACT_PROXY) proxyNames.push_back(mapDomain(d));
            else if (r.action == ACT_DIRECT) directNames.push_back(mapDomain(d));
        }
    }

    // --- DNS ------------------------------------------------------------------
    std::vector<std::string> servers;
    auto server = [&](const char* addr, const std::vector<std::string>& domains) {
        if (domains.empty()) return;
        servers.push_back("{\"address\":" + jstr(addr) + ",\"domains\":" + jarr(domains) + ",\"skipFallback\":true}");
    };
    // The server's own name must never need the tunnel to resolve.
    if (!o.serverHost.empty() && !links::isIpLiteral(o.serverHost))
        server(kLocalDns, { "full:" + o.serverHost });
    switch (L.base) {
        case BASE_BLOCKED:
            proxyNames.push_back("ext:rf-geosite.dat:ru-blocked");
            server(kRemoteDns, proxyNames);
            servers.push_back(jstr(kLocalDns));
            break;
        case BASE_DIRECT:
            server(kRemoteDns, proxyNames);
            servers.push_back(jstr(kLocalDns));
            break;
        case BASE_EXCEPT_RU:
            directNames.push_back("ext:rf-geosite.dat:category-ru");
            directNames.push_back("ext:rf-geosite.dat:ru-available-only-inside");
            server(kLocalDns, directNames);
            servers.push_back(jstr(kRemoteDns));
            break;
        default:
            server(kLocalDns, directNames);
            servers.push_back(jstr(kRemoteDns));
            break;
    }
    std::string dns = "\"dns\":{\"tag\":\"dns-in\",\"queryStrategy\":" + jstr(o.ipv6 ? "UseIP" : "UseIPv4") + ",\"servers\":[";
    for (size_t i = 0; i < servers.size(); ++i) { if (i) dns += ","; dns += servers[i]; }
    dns += "]}";

    // --- inbounds -------------------------------------------------------------
    std::vector<std::string> gw = { "172.19.0.1/30" }, routes = { "0.0.0.0/0" };
    if (o.ipv6) { gw.push_back("fdfe:dcba:9876::1/126"); routes.push_back("::/0"); }
    std::string tun = "{\"tag\":\"tun-in\",\"protocol\":\"tun\",\"settings\":{\"name\":\"NineRay\",\"mtu\":1500,"
                      "\"gateway\":" + jarr(gw) + ",\"dns\":[\"1.1.1.1\"],"
                      "\"autoSystemRoutingTable\":" + jarr(routes) + ",\"autoOutboundsInterface\":\"auto\"";
    if (o.leakProtect) tun += ",\"autoSystemWfpBlockLeak\":[\"dns\",\"misconfigtun\"]";
    tun += "}," + sniff + "}";
    std::string inbounds = "\"inbounds\":[" + tun;
    if (o.socksPort > 0) {
        inbounds += ",{\"tag\":\"socks-in\",\"listen\":\"127.0.0.1\",\"port\":" + std::to_string(o.socksPort) +
                    ",\"protocol\":\"socks\",\"settings\":{\"udp\":true}," + sniff + "}";
        inbounds += ",{\"tag\":\"http-in\",\"listen\":\"127.0.0.1\",\"port\":" + std::to_string(o.socksPort + 1) +
                    ",\"protocol\":\"http\",\"settings\":{}," + sniff + "}";
    }
    inbounds += "]";

    // --- outbounds --------------------------------------------------------------
    std::string outbounds = "\"outbounds\":[" + o.outbound +
        ",{\"tag\":\"direct\",\"protocol\":\"freedom\",\"settings\":{\"domainStrategy\":" +
        jstr(o.ipv6 ? "UseIP" : "UseIPv4") + "}}"
        ",{\"tag\":\"block\",\"protocol\":\"blackhole\"}"
        ",{\"tag\":\"dns-out\",\"protocol\":\"dns\"}]";

    // --- routing ------------------------------------------------------------------
    std::vector<std::string> rules;
    auto rule = [&](const std::string& match, const char* out) {
        rules.push_back("{" + match + ",\"outboundTag\":\"" + out + "\"}");
    };
    rule("\"inboundTag\":[\"tun-in\"],\"port\":\"53\"", "dns-out");                 // system DNS -> Xray DNS
    rule("\"inboundTag\":[\"dns-in\"],\"ip\":[\"1.1.1.1\",\"1.0.0.1\"]", "proxy");   // DoH through the server
    rule("\"inboundTag\":[\"dns-in\"]", "direct");
    rule("\"ip\":[\"10.0.0.0/8\",\"172.16.0.0/12\",\"192.168.0.0/16\",\"127.0.0.0/8\",\"169.254.0.0/16\","
         "\"100.64.0.0/10\",\"224.0.0.0/4\",\"255.255.255.255/32\",\"::1/128\",\"fc00::/7\",\"fe80::/10\",\"ff00::/8\"]",
         "direct");
    if (o.blockAds) rule("\"domain\":[\"ext:rf-geosite.dat:category-ads-all\"]", "block");

    // User rules. In Xray every field of a rule must match, so a line with both
    // names and addresses becomes two rules (names OR addresses, AND the rest).
    for (auto& r : L.rules) {
        std::string extra;
        if (!r.ports.empty()) {
            std::string p;
            for (size_t i = 0; i < r.ports.size(); ++i) { if (i) p += ","; p += r.ports[i]; }
            extra += ",\"port\":" + jstr(p);
        }
        if (!r.network.empty()) extra += ",\"network\":" + jstr(r.network);
        if (!r.process.empty()) {
            std::vector<std::string> pr;
            for (auto& x : r.process) pr.push_back(mapProcess(x));
            extra += ",\"process\":" + jarr(pr);
        }
        std::vector<std::string> doms, ips;
        for (auto& d : r.domain) doms.push_back(mapDomain(d));
        for (auto& i : r.ip) ips.push_back(mapIp(i));
        if (!doms.empty()) rule("\"domain\":" + jarr(doms) + extra, outTag(r.action));
        if (!ips.empty())  rule("\"ip\":" + jarr(ips) + extra, outTag(r.action));
        if (doms.empty() && ips.empty() && !extra.empty()) rule(extra.substr(1), outTag(r.action));
    }

    const char* fallback = "proxy";
    switch (L.base) {
        case BASE_BLOCKED:
            rule("\"domain\":[\"ext:rf-geosite.dat:ru-blocked\"]", "proxy");
            rule("\"ip\":[\"ext:rf-geoip.dat:ru-blocked\"]", "proxy");
            fallback = "direct";
            break;
        case BASE_EXCEPT_RU:
            rule("\"domain\":[\"ext:rf-geosite.dat:category-ru\",\"ext:rf-geosite.dat:ru-available-only-inside\"]", "direct");
            rule("\"ip\":[\"geoip:ru\"]", "direct");
            break;
        case BASE_DIRECT:
            fallback = "direct";
            break;
        default: break;
    }
    if (L.finalAction >= 0) fallback = outTag(L.finalAction);
    rule("\"network\":\"tcp,udp\"", fallback);

    std::string routing = "\"routing\":{\"domainStrategy\":\"IPIfNonMatch\",\"rules\":[";
    for (size_t i = 0; i < rules.size(); ++i) { if (i) routing += ","; routing += rules[i]; }
    routing += "]}";

    return "{\"log\":{\"loglevel\":\"warning\"}," + dns + "," + inbounds + "," + outbounds + "," + routing + "}";
}

} // namespace xconf
