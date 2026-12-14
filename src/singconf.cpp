// singconf.cpp - see singconf.h. Author: haos9cr. MIT License.
//
// Written for sing-box 1.12+ (typed DNS servers, rule actions; no legacy
// inbound sniffing, dns/block outbounds or geosite/geoip databases).
#include "singconf.h"
#include "links.h"
#include <cctype>
#include <cstring>
#include <algorithm>

namespace sconf {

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
    switch (l.base) {
        case BASE_BLOCKED:   addUnique(v, "geosite-ru-blocked"); addUnique(v, "geoip-ru-blocked"); break;
        case BASE_EXCEPT_RU: addUnique(v, "geosite-category-ru"); addUnique(v, "geosite-ru-available-only-inside");
                             addUnique(v, "geoip-ru"); break;
        default: break;
    }
    if (blockAds) addUnique(v, "geosite-category-ads-all");
    std::vector<std::string> gs, gi;
    collectGeo(l, gs, gi);
    for (auto& s : gs) addUnique(v, "geosite-" + s);
    for (auto& i : gi) if (i != "private") addUnique(v, "geoip-" + i);
    return v;
}

static std::string actionJson(int act) {
    if (act == ACT_BLOCK) return "\"action\":\"reject\"";
    return std::string("\"action\":\"route\",\"outbound\":\"") + (act == ACT_DIRECT ? "direct" : "proxy") + "\"";
}

std::string build(const Options& o) {
    const List& L = o.list;
    std::vector<std::string> routeRules, dnsRules;

    // --- user rules -> route rules -------------------------------------------------
    // A sing-box default rule ORs names with addresses and ANDs everything else,
    // but rule-sets are a separate "AND" field: keep each kind in its own rule.
    std::vector<std::string> proxyPlain, directPlain;   // DNS: names per resolver
    std::vector<std::string> proxySets, directSets;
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
            // name OR path isn't expressible in one default rule: names win, paths get their own rule below
            if (!names.empty()) add("\"process_name\":" + jarr(names));
            else add("\"process_path\":" + jarr(paths));
        }
        const std::string act = actionJson(r.action);
        auto emit = [&](const std::string& match) {
            std::string body = match;
            if (!cond.empty()) body += (body.empty() ? "" : ",") + cond;
            if (body.empty()) return;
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

        if (r.action == ACT_PROXY || r.action == ACT_DIRECT) {
            auto& plain = r.action == ACT_PROXY ? proxyPlain : directPlain;
            auto& sets = r.action == ACT_PROXY ? proxySets : directSets;
            if (!d.plainEmpty()) plain.push_back(d.plainJson());
            for (auto& s : d.sets) addUnique(sets, s);
        }
    }

    // --- DNS ---------------------------------------------------------------------------
    auto dnsRule = [&](const std::string& match, const char* server) {
        dnsRules.push_back("{" + match + ",\"action\":\"route\",\"server\":\"" + server + "\"}");
    };
    if (!o.serverHost.empty() && !links::isIpLiteral(o.serverHost))
        dnsRule("\"domain\":[" + jstr(o.serverHost) + "]", "local");
    const char* dnsFinal = "remote";
    auto names = [&](const std::vector<std::string>& plain, std::vector<std::string> sets, const char* server,
                     std::initializer_list<const char*> extraSets) {
        for (auto& p : plain) dnsRule(p, server);
        for (const char* s : extraSets) addUnique(sets, s);
        if (!sets.empty()) dnsRule("\"rule_set\":" + jarr(sets), server);
    };
    switch (L.base) {
        case BASE_BLOCKED:   names(proxyPlain, proxySets, "remote", { "geosite-ru-blocked" }); dnsFinal = "local"; break;
        case BASE_DIRECT:    names(proxyPlain, proxySets, "remote", {}); dnsFinal = "local"; break;
        case BASE_EXCEPT_RU: names(directPlain, directSets, "local", { "geosite-category-ru", "geosite-ru-available-only-inside" }); break;
        default:             names(directPlain, directSets, "local", {}); break;
    }
    std::string dns = "\"dns\":{\"servers\":["
        "{\"type\":\"https\",\"tag\":\"remote\",\"server\":\"1.1.1.1\",\"detour\":\"proxy\"},"
        "{\"type\":\"udp\",\"tag\":\"local\",\"server\":\"77.88.8.8\"}],"
        "\"rules\":[";
    for (size_t i = 0; i < dnsRules.size(); ++i) { if (i) dns += ","; dns += dnsRules[i]; }
    dns += "],\"final\":\"" + std::string(dnsFinal) + "\",\"strategy\":\"" + (o.ipv6 ? "prefer_ipv4" : "ipv4_only") + "\"}";

    // --- inbounds ------------------------------------------------------------------------
    std::vector<std::string> addr = { "172.19.0.1/30" };
    if (o.ipv6) addr.push_back("fdfe:dcba:9876::1/126");
    std::string inbounds = "\"inbounds\":[{\"type\":\"tun\",\"tag\":\"tun-in\",\"interface_name\":\"NineRay\","
                           "\"address\":" + jarr(addr) + ",\"auto_route\":true,\"strict_route\":" +
                           (o.leakProtect ? "true" : "false") + "}";
    if (o.socksPort > 0) {
        inbounds += ",{\"type\":\"mixed\",\"tag\":\"mixed-in\",\"listen\":\"127.0.0.1\",\"listen_port\":" + std::to_string(o.socksPort) + "}";
        inbounds += ",{\"type\":\"http\",\"tag\":\"http-in\",\"listen\":\"127.0.0.1\",\"listen_port\":" + std::to_string(o.socksPort + 1) + "}";
    }
    inbounds += "]";

    std::string outbounds = "\"outbounds\":[" + o.outbound + ",{\"type\":\"direct\",\"tag\":\"direct\"}]";

    // --- route -----------------------------------------------------------------------------
    std::vector<std::string> rr;
    rr.push_back("{\"action\":\"sniff\"}");
    rr.push_back("{\"protocol\":\"dns\",\"action\":\"hijack-dns\"}");
    rr.push_back("{\"port\":[53],\"action\":\"hijack-dns\"}");
    rr.push_back("{\"ip_is_private\":true,\"action\":\"route\",\"outbound\":\"direct\"}");
    if (o.blockAds) rr.push_back("{\"rule_set\":[\"geosite-category-ads-all\"],\"action\":\"reject\"}");
    for (auto& r : routeRules) rr.push_back(r);
    const char* fin = "proxy";
    switch (L.base) {
        case BASE_BLOCKED:
            rr.push_back("{\"rule_set\":[\"geosite-ru-blocked\"]," + actionJson(ACT_PROXY) + "}");
            rr.push_back("{\"rule_set\":[\"geoip-ru-blocked\"]," + actionJson(ACT_PROXY) + "}");
            fin = "direct";
            break;
        case BASE_EXCEPT_RU:
            rr.push_back("{\"rule_set\":[\"geosite-category-ru\",\"geosite-ru-available-only-inside\"]," + actionJson(ACT_DIRECT) + "}");
            rr.push_back("{\"rule_set\":[\"geoip-ru\"]," + actionJson(ACT_DIRECT) + "}");
            break;
        case BASE_DIRECT: fin = "direct"; break;
        default: break;
    }
    if (L.finalAction == ACT_BLOCK) rr.push_back("{\"network\":[\"tcp\",\"udp\"],\"action\":\"reject\"}");
    else if (L.finalAction >= 0) fin = L.finalAction == ACT_DIRECT ? "direct" : "proxy";

    std::string sets;
    for (auto& s : neededRuleSets(L, o.blockAds)) {
        if (!sets.empty()) sets += ",";
        std::string path = o.srsDir + "\\" + s + ".srs";
        sets += "{\"type\":\"local\",\"tag\":" + jstr(s) + ",\"format\":\"binary\",\"path\":" + jstr(path) + "}";
    }
    std::string route = "\"route\":{\"rules\":[";
    for (size_t i = 0; i < rr.size(); ++i) { if (i) route += ","; route += rr[i]; }
    route += "],\"rule_set\":[" + sets + "],\"final\":\"" + std::string(fin) +
             "\",\"auto_detect_interface\":true,\"default_domain_resolver\":\"local\"}";

    return "{\"log\":{\"level\":\"warn\",\"timestamp\":true}," + dns + "," + inbounds + "," + outbounds + "," + route + "}";
}

} // namespace sconf
