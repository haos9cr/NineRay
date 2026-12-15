// singconf.cpp - see singconf.h. Author: haos9cr. MIT License.
//
// Written for sing-box 1.12+ (typed DNS servers, rule actions; no legacy
// inbound sniffing, dns/block outbounds or geosite/geoip databases).
// DNS: DoH through the server for everything except Russian names, names the
// list sends direct and the server's own name (direct resolver); optional FakeIP.
#include "singconf.h"
#include "links.h"
#include <cctype>
#include <cstring>
#include <algorithm>

namespace sconf {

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

static std::string jnums(const std::vector<std::string>& v) {
    std::string o = "[";
    for (size_t i = 0; i < v.size(); ++i) { if (i) o += ","; o += v[i]; }
    return o + "]";
}

static void addUnique(std::vector<std::string>& v, const std::string& s) {
    if (std::find(v.begin(), v.end(), s) == v.end()) v.push_back(s);
}

// Domain conditions of one rule, split into plain matchers and rule-sets.
struct DomainPart {
    std::vector<std::string> full, suffix, keyword, regex, sets;
    bool plainEmpty() const { return full.empty() && suffix.empty() && keyword.empty() && regex.empty(); }
    std::string plainJson() const {
        std::string o;
        auto f = [&](const char* k, const std::vector<std::string>& v) {
            if (v.empty()) return;
            if (!o.empty()) o += ",";
            o += std::string("\"") + k + "\":" + jarr(v);
        };
        f("domain", full); f("domain_suffix", suffix); f("domain_keyword", keyword); f("domain_regex", regex);
        return o;
    }
};

static void splitDomains(const std::vector<std::string>& in, DomainPart& d) {
    for (auto& x : in) {
        if (startsWith(x, "domain:"))       d.suffix.push_back(x.substr(7));
        else if (startsWith(x, "full:"))    d.full.push_back(x.substr(5));
        else if (startsWith(x, "keyword:")) d.keyword.push_back(x.substr(8));
        else if (startsWith(x, "regexp:"))  d.regex.push_back(x.substr(7));
        else if (startsWith(x, "geosite:")) addUnique(d.sets, "geosite-" + x.substr(8));
    }
}

std::vector<std::string> neededRuleSets(const List& l, bool blockAds) {
    std::vector<std::string> v;
    // Russian names always go to the direct resolver
    addUnique(v, "geosite-category-ru");
    addUnique(v, "geosite-ru-available-only-inside");
    switch (l.base) {
        case BASE_BLOCKED:   addUnique(v, "geosite-ru-blocked"); addUnique(v, "geosite-youtube"); addUnique(v, "geoip-ru-blocked"); break;
        case BASE_EXCEPT_RU: addUnique(v, "geoip-ru"); break;
        default: break;
    }
    if (blockAds) addUnique(v, "geosite-category-ads-all");
    std::vector<std::string> gs, gi;
    collectGeo(l, gs, gi);
    for (auto& s : gs) addUnique(v, "geosite-" + s);
    for (auto& i : gi) if (i != "private") addUnique(v, "geoip-" + i);
    return v;
}

std::string build(const Options& o) {
    const List& L = o.list;
    const Opts& n = o.net;
    const bool fragDirect = n.fragment == FRAG_ALL;
    auto actionJson = [&](int act) -> std::string {
        if (act == ACT_BLOCK) return "\"action\":\"reject\"";
        if (act == ACT_DIRECT)
            return std::string("\"action\":\"route\",\"outbound\":\"direct\"") + (fragDirect ? ",\"tls_fragment\":true" : "");
        return "\"action\":\"route\",\"outbound\":\"proxy\"";
    };
    std::vector<std::string> routeRules, dnsRules;

    // Programs (see rules.h): names with ".exe" for process_name.
    std::vector<std::string> appNames;
    for (auto a : L.apps) {
        std::string l = a;
        for (auto& c : l) c = (char)tolower((unsigned char)c);
        if (l.size() < 4 || l.compare(l.size() - 4, 4, ".exe") != 0) a += ".exe";
        appNames.push_back(a);
    }
    const bool onlyApps = L.appMode == APPS_ONLY && !appNames.empty();
    const std::string appCond = "\"process_name\":" + jarr(appNames);
    // "only": every rule that would use the server also needs one of the programs
    auto proxyCond = [&](int act, bool hasProcess) -> std::string {
        return (onlyApps && act == ACT_PROXY && !hasProcess) ? "," + appCond : "";
    };

    // --- user rules -> route rules -------------------------------------------------
    // A sing-box default rule ORs names with addresses and ANDs everything else,
    // but rule-sets are a separate "AND" field: keep each kind in its own rule.
    std::vector<std::string> directPlain, directSets;   // names for the direct resolver
    for (auto& r : L.rules) {
        std::string cond;
        auto add = [&](const std::string& s) { if (!cond.empty()) cond += ","; cond += s; };
        if (!r.ports.empty()) {
            std::vector<std::string> single, ranges;
            for (auto p : r.ports) {
                size_t d = p.find('-');
                if (d == std::string::npos) single.push_back(p);
                else ranges.push_back(p.substr(0, d) + ":" + p.substr(d + 1));
            }
            if (!single.empty()) add("\"port\":" + jnums(single));
            if (!ranges.empty()) add("\"port_range\":" + jarr(ranges));
        }
        if (!r.network.empty()) add("\"network\":[" + jstr(r.network) + "]");
        if (!r.process.empty()) {
            std::vector<std::string> names, paths;
            for (auto p : r.process) {
                if (p.find('/') != std::string::npos) {
                    std::replace(p.begin(), p.end(), '/', '\\');
                    paths.push_back(p);
                } else {
                    std::string l = p;
                    for (auto& c : l) c = (char)tolower((unsigned char)c);
                    if (l.size() < 4 || l.compare(l.size() - 4, 4, ".exe") != 0) p += ".exe";
                    names.push_back(p);
                }
            }
            // name OR path isn't expressible in one default rule: names win
            if (!names.empty()) add("\"process_name\":" + jarr(names));
            else add("\"process_path\":" + jarr(paths));
        }
        const std::string act = actionJson(r.action);
        auto emit = [&](const std::string& match) {
            std::string body = match;
            if (!cond.empty()) body += (body.empty() ? "" : ",") + cond;
            if (body.empty()) return;
            body += proxyCond(r.action, !r.process.empty());
            routeRules.push_back("{" + body + "," + act + "}");
        };

        DomainPart d;
        splitDomains(r.domain, d);
        std::vector<std::string> cidrs, ipSets;
        bool priv = false;
        for (auto& i : r.ip) {
            if (startsWith(i, "geoip:")) {
                std::string t = i.substr(6);
                if (t == "private") priv = true; else addUnique(ipSets, "geoip-" + t);
            } else cidrs.push_back(i);
        }
        bool any = false;
        if (!d.plainEmpty()) { emit(d.plainJson()); any = true; }
        if (!d.sets.empty()) { emit("\"rule_set\":" + jarr(d.sets)); any = true; }
        if (!cidrs.empty() || priv) {
            std::string m;
            if (!cidrs.empty()) m = "\"ip_cidr\":" + jarr(cidrs);
            if (priv) m += std::string(m.empty() ? "" : ",") + "\"ip_is_private\":true";
            emit(m);
            any = true;
        }
        if (!ipSets.empty()) { emit("\"rule_set\":" + jarr(ipSets)); any = true; }
        if (!any) emit("");

        if (r.action == ACT_DIRECT) {
            if (!d.plainEmpty()) directPlain.push_back(d.plainJson());
            for (auto& s : d.sets) addUnique(directSets, s);
        }
    }

    // --- DNS ---------------------------------------------------------------------------
    auto dnsRule = [&](const std::string& match, const char* server) {
        dnsRules.push_back("{" + match + ",\"action\":\"route\",\"server\":\"" + server + "\"}");
    };
    if (!o.serverHost.empty() && !links::isIpLiteral(o.serverHost))
        dnsRule("\"domain\":[" + jstr(o.serverHost) + "]", "local");
    if (n.fakeip)   // Windows' "connected to the internet" check needs real answers
        dnsRule("\"domain_suffix\":[\"msftconnecttest.com\",\"msftncsi.com\"]", "local");
    for (auto& p : directPlain) dnsRule(p, "local");
    addUnique(directSets, "geosite-category-ru");
    addUnique(directSets, "geosite-ru-available-only-inside");
    dnsRule("\"rule_set\":" + jarr(directSets), "local");
    if (n.fakeip) dnsRule("\"query_type\":[\"A\",\"AAAA\"]", "fakeip");

    const DnsServer& rem = remoteDns(n);
    const DnsServer& dir = directDns(n);
    std::string dns = "\"dns\":{\"servers\":["
        "{\"type\":\"https\",\"tag\":\"remote\",\"server\":" + jstr(rem.ip) + ",\"detour\":\"proxy\"},"
        "{\"type\":\"" + std::string(dir.doh ? "https" : "udp") + "\",\"tag\":\"local\",\"server\":" + jstr(dir.ip) + "}";
    if (n.fakeip) dns += ",{\"type\":\"fakeip\",\"tag\":\"fakeip\",\"inet4_range\":\"198.18.0.0/15\"}";
    dns += "],\"rules\":[";
    for (size_t i = 0; i < dnsRules.size(); ++i) { if (i) dns += ","; dns += dnsRules[i]; }
    dns += "],\"final\":\"remote\",\"strategy\":\"" + std::string(n.ipv6 ? "prefer_ipv4" : "ipv4_only") + "\"}";

    // --- inbounds ------------------------------------------------------------------------
    std::vector<std::string> inb;
    if (n.tun) {
        std::vector<std::string> addr = { "172.19.0.1/30" };
        if (n.ipv6) addr.push_back("fdfe:dcba:9876::1/126");
        static const char* stacks[] = { "mixed", "system", "gvisor" };
        std::string t = "{\"type\":\"tun\",\"tag\":\"tun-in\",\"interface_name\":\"NineRay\",\"address\":" + jarr(addr) +
                        ",\"auto_route\":true,\"strict_route\":" + (n.leakProtect ? "true" : "false") +
                        ",\"stack\":\"" + stacks[std::max(0, std::min(n.stack, 2))] + "\"";
        if (n.mtu > 0) t += ",\"mtu\":" + std::to_string(n.mtu);
        inb.push_back(t + "}");
    }
    if (n.socksPort > 0) {
        inb.push_back("{\"type\":\"mixed\",\"tag\":\"mixed-in\",\"listen\":\"127.0.0.1\",\"listen_port\":" + std::to_string(n.socksPort) + "}");
        inb.push_back("{\"type\":\"http\",\"tag\":\"http-in\",\"listen\":\"127.0.0.1\",\"listen_port\":" + std::to_string(n.socksPort + 1) + "}");
        // NineRay's own "is the server really working" check: always through the server
        inb.push_back("{\"type\":\"http\",\"tag\":\"check-in\",\"listen\":\"127.0.0.1\",\"listen_port\":" + std::to_string(n.socksPort + 2) + "}");
    }
    std::string inbounds = "\"inbounds\":[";
    for (size_t i = 0; i < inb.size(); ++i) { if (i) inbounds += ","; inbounds += inb[i]; }
    inbounds += "]";

    std::string outbounds = "\"outbounds\":[" + o.outbound + ",{\"type\":\"direct\",\"tag\":\"direct\"}]";

    // --- route -----------------------------------------------------------------------------
    std::vector<std::string> rr;
    rr.push_back("{\"action\":\"sniff\"}");
    if (n.socksPort > 0) rr.push_back("{\"inbound\":[\"check-in\"],\"action\":\"route\",\"outbound\":\"proxy\"}");
    rr.push_back("{\"protocol\":\"dns\",\"action\":\"hijack-dns\"}");
    rr.push_back("{\"port\":[53],\"action\":\"hijack-dns\"}");
    rr.push_back("{\"ip_is_private\":true,\"action\":\"route\",\"outbound\":\"direct\"}");
    // server tests run their own Xray / sing-box: they must reach the servers directly
    if (n.tun) rr.push_back("{\"process_name\":[\"xray.exe\",\"sing-box.exe\"],\"action\":\"route\",\"outbound\":\"direct\"}");
    if (n.blockAds) rr.push_back("{\"rule_set\":[\"geosite-category-ads-all\"],\"action\":\"reject\"}");
    if (L.appMode == APPS_EXCEPT && !appNames.empty()) rr.push_back("{" + appCond + "," + actionJson(ACT_DIRECT) + "}");
    for (auto& r : routeRules) rr.push_back(r);
    int fin = ACT_PROXY;
    switch (L.base) {
        case BASE_BLOCKED:
            // blocked in Russia, plus YouTube (throttled rather than blocked, so not in the lists)
            rr.push_back("{\"rule_set\":[\"geosite-ru-blocked\",\"geosite-youtube\"]" + proxyCond(ACT_PROXY, false) + "," + actionJson(ACT_PROXY) + "}");
            rr.push_back("{\"rule_set\":[\"geoip-ru-blocked\"]" + proxyCond(ACT_PROXY, false) + "," + actionJson(ACT_PROXY) + "}");
            fin = ACT_DIRECT;
            break;
        case BASE_EXCEPT_RU:
            rr.push_back("{\"rule_set\":[\"geosite-category-ru\",\"geosite-ru-available-only-inside\"]," + actionJson(ACT_DIRECT) + "}");
            rr.push_back("{\"rule_set\":[\"geoip-ru\"]," + actionJson(ACT_DIRECT) + "}");
            break;
        case BASE_DIRECT: fin = ACT_DIRECT; break;
        default: break;
    }
    if (L.finalAction >= 0) fin = L.finalAction;
    // the catch-all is a rule (not route.final) so direct traffic can carry route options
    rr.push_back("{\"network\":[\"tcp\",\"udp\"]" + proxyCond(fin, false) + "," + actionJson(fin) + "}");
    if (onlyApps && fin == ACT_PROXY) {   // the other programs
        rr.push_back("{\"network\":[\"tcp\",\"udp\"]," + actionJson(ACT_DIRECT) + "}");
        fin = ACT_DIRECT;
    }

    std::string sets;
    for (auto& s : neededRuleSets(L, n.blockAds)) {
        if (!sets.empty()) sets += ",";
        std::string path = o.srsDir + "\\" + s + ".srs";
        sets += "{\"type\":\"local\",\"tag\":" + jstr(s) + ",\"format\":\"binary\",\"path\":" + jstr(path) + "}";
    }
    std::string route = "\"route\":{\"rules\":[";
    for (size_t i = 0; i < rr.size(); ++i) { if (i) route += ","; route += rr[i]; }
    route += "],\"rule_set\":[" + sets + "],\"final\":\"" + std::string(fin == ACT_DIRECT ? "direct" : "proxy") +
             "\",\"auto_detect_interface\":true,\"default_domain_resolver\":\"local\"}";

    static const char* levels[] = { "warn", "info", "debug" };
    std::string log = std::string("\"log\":{\"level\":\"") + levels[std::max(0, std::min(n.logLevel, 2))] + "\",\"timestamp\":true}";
    return "{" + log + "," + dns + "," + inbounds + "," + outbounds + "," + route + "}";
}

} // namespace sconf
