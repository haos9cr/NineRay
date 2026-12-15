// xrayconf.cpp - see xrayconf.h. Author: haos9cr. MIT License.
//
// Traffic path (TUN): Windows -> TUN adapter "NineRay" (Xray's own tun inbound;
// routes and WFP leak filters set up by Xray) -> routing rules -> proxy / direct.
// Without TUN only the local SOCKS/HTTP inbounds exist (system proxy mode).
//
// DNS: the TUN adapter's resolver is captured on port 53 and answered by Xray's
// DNS module. Everything is resolved by DoH through the server, except Russian
// names, names the list sends direct and the server's own name, which use the
// direct resolver (so a provider's DNS can't hand out block-page addresses).
// With FakeIP, apps get addresses from 198.18.0.0/15 and routing works on names.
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
using namespace netopts;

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

static std::string dnsAddr(const DnsServer& d) {
    return d.doh ? std::string("https://") + d.ip + "/dns-query" : std::string(d.ip);
}

static const char* kFragment = "{\"packets\":\"tlshello\",\"length\":\"100-200\",\"interval\":\"10-20\"}";

std::string build(const Options& o) {
    const List& L = o.list;
    const Opts& n = o.net;
    const char* ds = n.ipv6 ? "UseIP" : "UseIPv4";
    const std::string sniff = n.fakeip
        ? "\"sniffing\":{\"enabled\":true,\"destOverride\":[\"fakedns\",\"http\",\"tls\",\"quic\"],\"metadataOnly\":false,\"routeOnly\":false}"
        : "\"sniffing\":{\"enabled\":true,\"destOverride\":[\"http\",\"tls\",\"quic\"],\"routeOnly\":true}";

    // names the user sends through the server / directly (for picking the resolver)
    std::vector<std::string> directNames;
    for (auto& r : L.rules)
        if (r.action == ACT_DIRECT)
            for (auto& d : r.domain) directNames.push_back(mapDomain(d));

    // --- DNS ------------------------------------------------------------------
    const DnsServer& rem = remoteDns(n);
    const DnsServer& dir = directDns(n);
    std::string remote = dnsAddr(rem), direct = dnsAddr(dir);
    std::vector<std::string> servers;
    auto server = [&](const std::string& addr, const std::vector<std::string>& domains) {
        if (domains.empty()) return;
        servers.push_back("{\"address\":" + jstr(addr) + ",\"domains\":" + jarr(domains) + ",\"skipFallback\":true}");
    };
    std::vector<std::string> local = directNames;
    if (!o.serverHost.empty() && !links::isIpLiteral(o.serverHost)) local.insert(local.begin(), "full:" + o.serverHost);
    local.push_back("ext:rf-geosite.dat:category-ru");
    local.push_back("ext:rf-geosite.dat:ru-available-only-inside");
    if (n.fakeip) {   // Windows' "connected to the internet" check needs real answers
        local.push_back("domain:msftconnecttest.com");
        local.push_back("domain:msftncsi.com");
    }
    server(direct, local);
    if (n.fakeip) servers.push_back("\"fakedns\"");
    servers.push_back(jstr(remote));
    std::string dns = "\"dns\":{\"tag\":\"dns-in\",\"queryStrategy\":" + jstr(n.ipv6 ? "UseIP" : "UseIPv4") + ",\"servers\":[";
    for (size_t i = 0; i < servers.size(); ++i) { if (i) dns += ","; dns += servers[i]; }
    dns += "]}";
    std::string fakedns = n.fakeip ? ",\"fakedns\":[{\"ipPool\":\"198.18.0.0/15\",\"poolSize\":65535}]" : "";

    // --- inbounds -------------------------------------------------------------
    std::vector<std::string> inb;
    if (n.tun) {
        std::vector<std::string> gw = { "172.19.0.1/30" }, routes = { "0.0.0.0/0" };
        if (n.ipv6) { gw.push_back("fdfe:dcba:9876::1/126"); routes.push_back("::/0"); }
        std::string tun = "{\"tag\":\"tun-in\",\"protocol\":\"tun\",\"settings\":{\"name\":\"NineRay\",\"mtu\":" +
                          std::to_string(n.mtu > 0 ? n.mtu : 1500) + ",\"gateway\":" + jarr(gw) + ",\"dns\":[\"1.1.1.1\"],"
                          "\"autoSystemRoutingTable\":" + jarr(routes) + ",\"autoOutboundsInterface\":\"auto\"";
        if (n.leakProtect) tun += ",\"autoSystemWfpBlockLeak\":[\"dns\",\"misconfigtun\"]";
        tun += "}," + sniff + "}";
        inb.push_back(tun);
    }
    if (n.socksPort > 0) {
        inb.push_back("{\"tag\":\"socks-in\",\"listen\":\"127.0.0.1\",\"port\":" + std::to_string(n.socksPort) +
                      ",\"protocol\":\"socks\",\"settings\":{\"udp\":true}," + sniff + "}");
        inb.push_back("{\"tag\":\"http-in\",\"listen\":\"127.0.0.1\",\"port\":" + std::to_string(n.socksPort + 1) +
                      ",\"protocol\":\"http\",\"settings\":{}," + sniff + "}");
        // NineRay's own "is the server really working" check: always through the server
        inb.push_back("{\"tag\":\"check-in\",\"listen\":\"127.0.0.1\",\"port\":" + std::to_string(n.socksPort + 2) +
                      ",\"protocol\":\"http\",\"settings\":{}}");
    }
    std::string inbounds = "\"inbounds\":[";
    for (size_t i = 0; i < inb.size(); ++i) { if (i) inbounds += ","; inbounds += inb[i]; }
    inbounds += "]";

    // --- outbounds --------------------------------------------------------------
    std::string directSettings = "\"domainStrategy\":" + jstr(ds);
    if (n.fragment == FRAG_ALL) directSettings += std::string(",\"fragment\":") + kFragment;
    std::string outbounds = "\"outbounds\":[" + o.outbound +
        ",{\"tag\":\"direct\",\"protocol\":\"freedom\",\"settings\":{" + directSettings + "}}";
    if (n.fragment >= FRAG_SERVER)   // the proxy dials its server through this one (dialerProxy "frag")
        outbounds += ",{\"tag\":\"frag\",\"protocol\":\"freedom\",\"settings\":{\"domainStrategy\":" + jstr(ds) +
                     ",\"fragment\":" + kFragment + "}}";
    outbounds += ",{\"tag\":\"block\",\"protocol\":\"blackhole\"},{\"tag\":\"dns-out\",\"protocol\":\"dns\"}]";

    // --- routing ------------------------------------------------------------------
    std::vector<std::string> rules;
    std::string onlyApps;   // set below: appended to every rule that goes to the server
    auto rule = [&](const std::string& match, const char* out) {
        std::string m = match;
        if (!onlyApps.empty() && strcmp(out, "proxy") == 0 && m.find("\"process\"") == std::string::npos) m += onlyApps;
        rules.push_back("{" + m + ",\"outboundTag\":\"" + out + "\"}");
    };
    if (n.socksPort > 0) rule("\"inboundTag\":[\"check-in\"]", "proxy");
    if (n.tun) rule("\"inboundTag\":[\"tun-in\"],\"port\":\"53\"", "dns-out");        // system DNS -> Xray DNS
    rule("\"inboundTag\":[\"dns-in\"],\"ip\":[" + jstr(rem.ip) + "]", "proxy");         // DoH through the server
    rule("\"inboundTag\":[\"dns-in\"]", "direct");
    rule("\"ip\":[\"10.0.0.0/8\",\"172.16.0.0/12\",\"192.168.0.0/16\",\"127.0.0.0/8\",\"169.254.0.0/16\","
         "\"100.64.0.0/10\",\"224.0.0.0/4\",\"255.255.255.255/32\",\"::1/128\",\"fc00::/7\",\"fe80::/10\",\"ff00::/8\"]",
         "direct");
    // server tests run their own Xray / sing-box: they must reach the servers directly
    if (n.tun) rule("\"process\":[\"xray\",\"sing-box\"]", "direct");
    if (n.blockAds) rule("\"domain\":[\"ext:rf-geosite.dat:category-ads-all\"]", "block");

    // Programs: "except" sends them direct before any other rule; "only" adds the
    // program condition to every rule that would use the server (see 'rule' below).
    std::vector<std::string> appProcs;
    for (auto& a : L.apps) appProcs.push_back(mapProcess(a));
    if (L.appMode == APPS_EXCEPT && !appProcs.empty()) rule("\"process\":" + jarr(appProcs), "direct");
    if (L.appMode == APPS_ONLY && !appProcs.empty()) onlyApps = ",\"process\":" + jarr(appProcs);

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
            // blocked in Russia, plus YouTube (throttled rather than blocked, so not in the lists)
            rule("\"domain\":[\"ext:rf-geosite.dat:ru-blocked\",\"ext:rf-geosite.dat:youtube\"]", "proxy");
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
    if (!onlyApps.empty() && strcmp(fallback, "proxy") == 0) rule("\"network\":\"tcp,udp\"", "direct");   // other programs

    std::string routing = "\"routing\":{\"domainStrategy\":\"IPIfNonMatch\",\"rules\":[";
    for (size_t i = 0; i < rules.size(); ++i) { if (i) routing += ","; routing += rules[i]; }
    routing += "]}";

    static const char* levels[] = { "warning", "info", "debug" };
    std::string log = std::string("\"log\":{\"loglevel\":\"") + levels[std::max(0, std::min(n.logLevel, 2))] + "\"}";
    return "{" + log + "," + dns + fakedns + "," + inbounds + "," + outbounds + "," + routing + "}";
}

} // namespace xconf
