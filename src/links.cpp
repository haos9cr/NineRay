// links.cpp - see links.h. Author: haos9cr. MIT License.
#include "links.h"
#include <map>
#include <cctype>
#include <cstdio>
#include <iterator>
#include <cstdlib>
#include <algorithm>

namespace links {

std::string jstr(const std::string& s) {
    std::string o = "\"";
    for (unsigned char c : s) {
        switch (c) {
            case '"':  o += "\\\""; break;
            case '\\': o += "\\\\"; break;
            case '\n': o += "\\n"; break;
            case '\r': o += "\\r"; break;
            case '\t': o += "\\t"; break;
            default:
                if (c < 0x20) { char b[8]; snprintf(b, sizeof(b), "\\u%04x", c); o += b; }
                else o += (char)c;
        }
    }
    return o + "\"";
}

static std::string trim(const std::string& s) {
    size_t a = 0, b = s.size();
    while (a < b && isspace((unsigned char)s[a])) ++a;
    while (b > a && isspace((unsigned char)s[b - 1])) --b;
    return s.substr(a, b - a);
}

static std::string lowerStr(std::string s) {
    for (auto& c : s) c = (char)tolower((unsigned char)c);
    return s;
}

static int hexv(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

static std::string urlDecode(const std::string& s) {
    std::string o;
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '%' && i + 2 < s.size() && hexv(s[i + 1]) >= 0 && hexv(s[i + 2]) >= 0) {
            o += (char)(hexv(s[i + 1]) * 16 + hexv(s[i + 2]));
            i += 2;
        } else {
            o += s[i];
        }
    }
    return o;
}

static bool base64Decode(const std::string& in, std::string& out) {
    out.clear();
    int val = 0, bits = -8;
    size_t n = 0;
    for (unsigned char c : in) {
        int d;
        if (c >= 'A' && c <= 'Z') d = c - 'A';
        else if (c >= 'a' && c <= 'z') d = c - 'a' + 26;
        else if (c >= '0' && c <= '9') d = c - '0' + 52;
        else if (c == '+' || c == '-') d = 62;
        else if (c == '/' || c == '_') d = 63;
        else if (c == '=' || isspace(c)) continue;
        else return false;
        val = (val << 6) + d;
        bits += 6;
        ++n;
        if (bits >= 0) { out += (char)((val >> bits) & 0xFF); bits -= 8; }
    }
    return n >= 8;
}

static void splitTokens(const std::string& text, std::vector<std::string>& out) {
    size_t i = 0;
    while (i < text.size()) {
        while (i < text.size() && isspace((unsigned char)text[i])) ++i;
        size_t j = i;
        while (j < text.size() && !isspace((unsigned char)text[j])) ++j;
        if (j > i) {
            std::string t = text.substr(i, j - i);
            if (kindOf(t) != K_NONE) out.push_back(t);
        }
        i = j;
    }
}

std::vector<std::string> extract(const std::string& text) {
    std::vector<std::string> out;
    splitTokens(text, out);
    if (out.empty()) {
        std::string dec;
        if (base64Decode(trim(text), dec)) splitTokens(dec, out);
    }
    // drop exact duplicates, keep order
    std::vector<std::string> uniq;
    for (auto& s : out)
        if (std::find(uniq.begin(), uniq.end(), s) == uniq.end()) uniq.push_back(s);
    return uniq;
}

static std::vector<std::string> splitList(const std::string& s, char sep = ',') {
    std::vector<std::string> v;
    size_t a = 0;
    while (a <= s.size()) {
        size_t b = s.find(sep, a);
        if (b == std::string::npos) b = s.size();
        std::string t = trim(s.substr(a, b - a));
        if (!t.empty()) v.push_back(t);
        a = b + 1;
    }
    return v;
}

static std::string jarr(const std::vector<std::string>& v) {
    std::string o = "[";
    for (size_t i = 0; i < v.size(); ++i) { if (i) o += ","; o += jstr(v[i]); }
    return o + "]";
}

Kind kindOf(const std::string& link) {
    std::string l = lowerStr(link.substr(0, 12));
    if (l.compare(0, 8, "vless://") == 0) return K_VLESS;
    if (l.compare(0, 12, "hysteria2://") == 0 || l.compare(0, 6, "hy2://") == 0) return K_HY2;
    return K_NONE;
}

static bool parsePortSpec(const std::string& spec, int& first, std::vector<std::string>& ranges) {
    // "443", "443,20000-30000", "20000-30000"
    bool multi = spec.find(',') != std::string::npos || spec.find('-') != std::string::npos;
    first = 0;
    for (auto& part : splitList(spec, ',')) {
        size_t d = part.find('-');
        if (d == std::string::npos) d = part.find(':');
        char* e1 = nullptr; char* e2 = nullptr;
        if (d == std::string::npos) {
            long p = strtol(part.c_str(), &e1, 10);
            if (*e1 || p < 1 || p > 65535) return false;
            if (!first) first = (int)p;
            if (multi) ranges.push_back(std::to_string(p) + ":" + std::to_string(p));
        } else {
            std::string a = part.substr(0, d), b = part.substr(d + 1);
            long pa = strtol(a.c_str(), &e1, 10), pb = strtol(b.c_str(), &e2, 10);
            if (*e1 || *e2 || pa < 1 || pb > 65535 || pa > pb) return false;
            if (!first) first = (int)pa;
            ranges.push_back(std::to_string(pa) + ":" + std::to_string(pb));
        }
    }
    return first != 0;
}

bool parseHy2(const std::string& linkIn, Hy2& h, std::string& err) {
    h = Hy2();
    std::string link = trim(linkIn);
    if (kindOf(link) != K_HY2) { err = "not a hysteria2:// link"; return false; }
    std::string rest = link.substr(link.find("://") + 3);
    size_t hash = rest.find('#');
    if (hash != std::string::npos) { h.name = trim(urlDecode(rest.substr(hash + 1))); rest = rest.substr(0, hash); }
    std::string query;
    size_t q = rest.find('?');
    if (q != std::string::npos) { query = rest.substr(q + 1); rest = rest.substr(0, q); }
    while (!rest.empty() && rest.back() == '/') rest.pop_back();
    size_t at = rest.rfind('@');
    if (at == std::string::npos) { err = "missing password"; return false; }
    h.password = urlDecode(rest.substr(0, at));
    std::string hp = rest.substr(at + 1), portSpec;
    if (!hp.empty() && hp[0] == '[') {
        size_t rb = hp.find(']');
        if (rb == std::string::npos) { err = "bad IPv6 address"; return false; }
        h.host = hp.substr(1, rb - 1);
        if (rb + 1 < hp.size() && hp[rb + 1] == ':') portSpec = hp.substr(rb + 2);
    } else {
        size_t c = hp.find(':');
        h.host = hp.substr(0, c);
        if (c != std::string::npos) portSpec = hp.substr(c + 1);
    }
    if (h.host.empty()) { err = "missing server address"; return false; }
    if (h.password.empty()) { err = "missing password"; return false; }
    if (portSpec.empty()) portSpec = "443";
    if (!parsePortSpec(portSpec, h.port, h.hopPorts)) { err = "bad port"; return false; }

    std::map<std::string, std::string> p;
    for (auto& kv : splitList(query, '&')) {
        size_t e = kv.find('=');
        p[lowerStr(urlDecode(e == std::string::npos ? kv : kv.substr(0, e)))] =
            e == std::string::npos ? "" : urlDecode(kv.substr(e + 1));
    }
    auto get = [&](const char* k) { auto it = p.find(k); return it == p.end() ? std::string() : it->second; };
    h.obfs = lowerStr(get("obfs"));
    h.obfsPassword = get("obfs-password");
    h.sni = get("sni");
    if (h.sni.empty()) h.sni = get("peer");
    h.alpn = get("alpn");
    h.pinSha256 = get("pinsha256");
    std::string ins = lowerStr(get("insecure"));
    h.insecure = ins == "1" || ins == "true";
    std::string mport = get("mport");
    if (!mport.empty()) {
        int dummy = 0;
        std::vector<std::string> r;
        if (parsePortSpec(mport, dummy, r)) {
            for (auto& x : r) if (std::find(h.hopPorts.begin(), h.hopPorts.end(), x) == h.hopPorts.end()) h.hopPorts.push_back(x);
            std::string self = std::to_string(h.port) + ":" + std::to_string(h.port);
            if (std::find(h.hopPorts.begin(), h.hopPorts.end(), self) == h.hopPorts.end()) h.hopPorts.push_back(self);
        }
    }
    h.upMbps = atoi(get("upmbps").c_str());
    h.downMbps = atoi(get("downmbps").c_str());
    if (!h.obfs.empty() && h.obfs != "salamander") { err = "unsupported obfs: " + h.obfs; return false; }
    if (h.obfs == "salamander" && h.obfsPassword.empty()) { err = "salamander without obfs-password"; return false; }
    return true;
}

std::string hy2OutboundJson(const Hy2& h, int upMbps, int downMbps, int hopSec) {
    std::string o = "{\"type\":\"hysteria2\",\"tag\":\"proxy\",\"server\":" + jstr(h.host) +
                    ",\"server_port\":" + std::to_string(h.port);
    if (!h.hopPorts.empty())
        o += ",\"server_ports\":" + jarr(h.hopPorts) + ",\"hop_interval\":\"" + std::to_string(hopSec > 0 ? hopSec : 30) + "s\"";
    o += ",\"password\":" + jstr(h.password);
    if (h.obfs == "salamander") o += ",\"obfs\":{\"type\":\"salamander\",\"password\":" + jstr(h.obfsPassword) + "}";
    int up = upMbps > 0 ? upMbps : h.upMbps, down = downMbps > 0 ? downMbps : h.downMbps;
    if (up > 0 && down > 0) o += ",\"up_mbps\":" + std::to_string(up) + ",\"down_mbps\":" + std::to_string(down);
    std::string sni = h.sni.empty() && !isIpLiteral(h.host) ? h.host : h.sni;
    o += ",\"tls\":{\"enabled\":true";
    if (!sni.empty()) o += ",\"server_name\":" + jstr(sni);
    if (h.insecure) o += ",\"insecure\":true";
    if (!h.alpn.empty()) o += ",\"alpn\":" + jarr(splitList(h.alpn));
    o += "}";
    if (!isIpLiteral(h.host)) o += ",\"domain_resolver\":\"local\"";
    return o + "}";
}

std::string summary(const Hy2& h) {
    std::string s = "Hysteria2";
    const char* dot = " \xC2\xB7 ";
    if (h.obfs == "salamander") s += std::string(dot) + "Salamander";
    if (!h.hopPorts.empty()) s += std::string(dot) + "Port hopping";
    return s;
}

bool parse(const std::string& linkIn, Vless& v, std::string& err) {
    v = Vless();
    std::string link = trim(linkIn);
    if (lowerStr(link.substr(0, 8)) != "vless://") { err = "not a vless:// link"; return false; }
    std::string rest = link.substr(8);

    size_t hash = rest.find('#');
    if (hash != std::string::npos) {
        v.name = trim(urlDecode(rest.substr(hash + 1)));
        rest = rest.substr(0, hash);
    }
    std::string query;
    size_t q = rest.find('?');
    if (q != std::string::npos) { query = rest.substr(q + 1); rest = rest.substr(0, q); }
    while (!rest.empty() && rest.back() == '/') rest.pop_back();

    size_t at = rest.rfind('@');
    if (at == std::string::npos) { err = "missing user id"; return false; }
    v.uuid = trim(urlDecode(rest.substr(0, at)));
    std::string hp = rest.substr(at + 1);
    std::string portStr;
    if (!hp.empty() && hp[0] == '[') {
        size_t rb = hp.find(']');
        if (rb == std::string::npos) { err = "bad IPv6 address"; return false; }
        v.host = hp.substr(1, rb - 1);
        if (rb + 1 < hp.size() && hp[rb + 1] == ':') portStr = hp.substr(rb + 2);
    } else {
        size_t c = hp.rfind(':');
        if (c == std::string::npos) { err = "missing port"; return false; }
        v.host = hp.substr(0, c);
        portStr = hp.substr(c + 1);
    }
    char* end = nullptr;
    long port = strtol(portStr.c_str(), &end, 10);
    if (portStr.empty() || (end && *end) || port < 1 || port > 65535) { err = "bad port"; return false; }
    v.port = (int)port;
    if (v.uuid.empty()) { err = "missing user id"; return false; }
    if (v.host.empty()) { err = "missing server address"; return false; }

    std::map<std::string, std::string> p;
    for (auto& kv : splitList(query, '&')) {
        size_t e = kv.find('=');
        std::string k = lowerStr(urlDecode(e == std::string::npos ? kv : kv.substr(0, e)));
        std::string val = e == std::string::npos ? "" : urlDecode(kv.substr(e + 1));
        p[k] = val;
    }
    auto get = [&](const char* k) { auto it = p.find(k); return it == p.end() ? std::string() : it->second; };

    if (!get("encryption").empty()) v.encryption = get("encryption");
    v.flow = get("flow");
    v.security = lowerStr(get("security"));
    if (v.security.empty()) v.security = "none";
    v.sni = get("sni");
    if (v.sni.empty()) v.sni = get("peer");
    v.fp = get("fp");
    v.alpn = get("alpn");
    v.pbk = get("pbk");
    v.sid = get("sid");
    v.spx = get("spx");
    v.pqv = get("pqv");
    std::string ins = get("allowinsecure");
    if (ins.empty()) ins = get("insecure");
    v.insecure = ins == "1" || lowerStr(ins) == "true";
    v.type = lowerStr(get("type"));
    if (v.type.empty()) v.type = "tcp";
    if (v.type == "splithttp") v.type = "xhttp";
    v.path = get("path");
    v.hostHeader = get("host");
    v.serviceName = get("servicename");
    v.authority = get("authority");
    v.mode = get("mode");
    v.headerType = lowerStr(get("headertype"));
    v.extra = trim(get("extra"));

    if (v.security != "none" && v.security != "tls" && v.security != "reality") {
        err = "unsupported security: " + v.security;
        return false;
    }
    if (v.security == "reality" && v.pbk.empty()) { err = "reality link without public key (pbk)"; return false; }
    static const char* nets[] = { "tcp", "raw", "ws", "grpc", "xhttp", "httpupgrade" };
    if (std::find(std::begin(nets), std::end(nets), v.type) == std::end(nets)) {
        err = "unsupported transport: " + v.type;
        return false;
    }
    if (!v.extra.empty() && (v.extra.front() != '{' || v.extra.back() != '}')) v.extra.clear();
    return true;
}

bool isIpLiteral(const std::string& h) {
    if (h.empty()) return false;
    if (h.find(':') != std::string::npos) return true;
    for (char c : h) if (!(isdigit((unsigned char)c) || c == '.')) return false;
    return true;
}

std::string outboundJson(const Vless& v, const char* domainStrategy, const char* dialerProxy, bool mux) {
    std::string user = "{\"id\":" + jstr(v.uuid) + ",\"encryption\":" + jstr(v.encryption.empty() ? "none" : v.encryption);
    if (!v.flow.empty()) user += ",\"flow\":" + jstr(v.flow);
    user += ",\"level\":0}";

    std::string ss = "{\"network\":" + jstr(v.type) + ",\"security\":" + jstr(v.security);
    std::string fp = v.fp.empty() ? "chrome" : v.fp;
    if (v.security == "tls") {
        ss += ",\"tlsSettings\":{\"fingerprint\":" + jstr(fp);
        if (!v.sni.empty()) ss += ",\"serverName\":" + jstr(v.sni);
        if (!v.alpn.empty()) ss += ",\"alpn\":" + jarr(splitList(v.alpn));
        if (v.insecure) ss += ",\"allowInsecure\":true";
        ss += "}";
    } else if (v.security == "reality") {
        ss += ",\"realitySettings\":{\"fingerprint\":" + jstr(fp) + ",\"publicKey\":" + jstr(v.pbk);
        if (!v.sni.empty()) ss += ",\"serverName\":" + jstr(v.sni);
        if (!v.sid.empty()) ss += ",\"shortId\":" + jstr(v.sid);
        if (!v.spx.empty()) ss += ",\"spiderX\":" + jstr(v.spx);
        if (!v.pqv.empty()) ss += ",\"mldsa65Verify\":" + jstr(v.pqv);
        ss += "}";
    }

    if (v.type == "ws") {
        ss += ",\"wsSettings\":{\"path\":" + jstr(v.path.empty() ? "/" : v.path);
        if (!v.hostHeader.empty()) ss += ",\"host\":" + jstr(v.hostHeader);
        ss += "}";
    } else if (v.type == "httpupgrade") {
        ss += ",\"httpupgradeSettings\":{\"path\":" + jstr(v.path.empty() ? "/" : v.path);
        if (!v.hostHeader.empty()) ss += ",\"host\":" + jstr(v.hostHeader);
        ss += "}";
    } else if (v.type == "grpc") {
        ss += ",\"grpcSettings\":{\"serviceName\":" + jstr(v.serviceName.empty() ? v.path : v.serviceName);
        if (lowerStr(v.mode) == "multi") ss += ",\"multiMode\":true";
        if (!v.authority.empty()) ss += ",\"authority\":" + jstr(v.authority);
        ss += "}";
    } else if (v.type == "xhttp") {
        ss += ",\"xhttpSettings\":{\"path\":" + jstr(v.path.empty() ? "/" : v.path);
        if (!v.hostHeader.empty()) ss += ",\"host\":" + jstr(v.hostHeader);
        ss += ",\"mode\":" + jstr(v.mode.empty() ? "auto" : v.mode);
        if (!v.extra.empty()) ss += ",\"extra\":" + v.extra;
        ss += "}";
    } else if ((v.type == "tcp" || v.type == "raw") && v.headerType == "http") {
        std::vector<std::string> paths = splitList(v.path.empty() ? "/" : v.path);
        std::vector<std::string> hosts = splitList(v.hostHeader);
        std::string req = "{\"path\":" + jarr(paths);
        if (!hosts.empty()) req += ",\"headers\":{\"Host\":" + jarr(hosts) + "}";
        req += "}";
        ss += std::string(",\"") + (v.type == "raw" ? "rawSettings" : "tcpSettings") +
              "\":{\"header\":{\"type\":\"http\",\"request\":" + req + "}}";
    }
    std::string sock;
    if (domainStrategy && *domainStrategy && !isIpLiteral(v.host)) sock += "\"domainStrategy\":" + jstr(domainStrategy);
    if (dialerProxy && *dialerProxy) sock += std::string(sock.empty() ? "" : ",") + "\"dialerProxy\":" + jstr(dialerProxy);
    if (!sock.empty()) ss += ",\"sockopt\":{" + sock + "}";
    ss += "}";

    std::string o = "{\"tag\":\"proxy\",\"protocol\":\"vless\",\"settings\":{\"vnext\":[{\"address\":" + jstr(v.host) +
                    ",\"port\":" + std::to_string(v.port) + ",\"users\":[" + user + "]}]},\"streamSettings\":" + ss;
    // Mux can't carry XTLS Vision; QUIC (UDP 443) is refused so browsers fall back to TCP.
    if (mux && v.flow.empty())
        o += ",\"mux\":{\"enabled\":true,\"concurrency\":8,\"xudpConcurrency\":16,\"xudpProxyUDP443\":\"reject\"}";
    return o + "}";
}

std::string summary(const Vless& v) {
    std::string s = "VLESS";
    const char* dot = " \xC2\xB7 ";
    if (v.security == "reality") s += std::string(dot) + "Reality";
    else if (v.security == "tls") s += std::string(dot) + "TLS";
    std::string t = v.type;
    if (t == "tcp" || t == "raw") t = "TCP";
    else if (t == "ws") t = "WS";
    else if (t == "grpc") t = "gRPC";
    else if (t == "xhttp") t = "XHTTP";
    else if (t == "httpupgrade") t = "HTTPUpgrade";
    s += std::string(dot) + t;
    if (v.flow.find("vision") != std::string::npos) s += std::string(dot) + "Vision";
    return s;
}

} // namespace links
