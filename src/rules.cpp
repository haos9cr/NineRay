// rules.cpp - see rules.h. Author: haos9cr. MIT License.
#include "rules.h"
#include <cctype>
#include <cstring>
#include <algorithm>

namespace rules {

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

static std::string upperStr(std::string s) {
    for (auto& c : s) c = (char)toupper((unsigned char)c);
    return s;
}

static bool startsWith(const std::string& s, const char* p) {
    size_t n = strlen(p);
    return s.size() >= n && s.compare(0, n, p) == 0;
}

static std::vector<std::string> split(const std::string& s, char sep) {
    std::vector<std::string> v;
    size_t a = 0;
    while (a <= s.size()) {
        size_t b = s.find(sep, a);
        if (b == std::string::npos) b = s.size();
        v.push_back(trim(s.substr(a, b - a)));
        a = b + 1;
    }
    return v;
}

const char* baseKey(int b) {
    switch (b) {
        case BASE_EXCEPT_RU: return "except-ru";
        case BASE_ALL:       return "all";
        case BASE_DIRECT:    return "direct";
        default:             return "blocked";
    }
}

int baseFromKey(const std::string& k) {
    std::string l = lowerStr(trim(k));
    if (l == "blocked") return BASE_BLOCKED;
    if (l == "except-ru" || l == "except_ru" || l == "exceptru") return BASE_EXCEPT_RU;
    if (l == "all" || l == "proxy") return BASE_ALL;
    if (l == "direct") return BASE_DIRECT;
    return -1;
}

// --- single conditions ---------------------------------------------------------
static bool looksLikeIp(const std::string& s) {
    if (s.empty()) return false;
    bool colon = s.find(':') != std::string::npos;
    for (char c : s) {
        bool ok = isdigit((unsigned char)c) || c == '.' || c == '/' || c == ':' || (colon && isxdigit((unsigned char)c));
        if (!ok) return false;
    }
    if (colon) return true;
    std::string a = s.substr(0, s.find('/'));
    return std::count(a.begin(), a.end(), '.') == 3;
}

static bool validPorts(const std::string& s, std::vector<std::string>& out) {
    std::vector<std::string> parts = split(s, ',');
    std::vector<std::string> got;
    for (auto p : parts) {
        if (p.empty()) return false;
        std::replace(p.begin(), p.end(), ':', '-');
        size_t d = p.find('-');
        auto num = [](const std::string& x) {
            if (x.empty() || x.size() > 5) return -1;
            for (char c : x) if (!isdigit((unsigned char)c)) return -1;
            int v = atoi(x.c_str());
            return (v >= 0 && v <= 65535) ? v : -1;
        };
        if (d == std::string::npos) { if (num(p) < 0) return false; }
        else {
            int a = num(p.substr(0, d)), b = num(p.substr(d + 1));
            if (a < 0 || b < 0 || a > b) return false;
        }
        got.push_back(p);
    }
    out.insert(out.end(), got.begin(), got.end());
    return !got.empty();
}

static bool plainDomain(std::string d, std::string& out) {
    d = lowerStr(d);
    size_t sch = d.find("://");
    if (sch != std::string::npos) d = d.substr(sch + 3);
    d = d.substr(0, d.find('/'));
    if (startsWith(d, "+.")) d = d.substr(2);
    if (startsWith(d, "*.")) d = d.substr(2);
    if (!d.empty() && d[0] == '.') d = d.substr(1);
    if (d.empty() || d.find('.') == std::string::npos || d.back() == '.') return false;
    for (char c : d)
        if (!(isalnum((unsigned char)c) || c == '.' || c == '-' || c == '_' || (unsigned char)c >= 0x80)) return false;
    out = d;
    return true;
}

// One whitespace-separated token of our own syntax.
static bool addToken(const std::string& tok, Rule& r) {
    std::string l = lowerStr(tok);
    if (l == "tcp" || l == "udp") { if (!r.network.empty() && r.network != l) return false; r.network = l; return true; }
    if (startsWith(l, "network:")) {
        std::string n = l.substr(8);
        if (n != "tcp" && n != "udp") return false;
        r.network = n;
        return true;
    }
    if (startsWith(l, "port:")) return validPorts(l.substr(5), r.ports);
    if (startsWith(l, "process:")) {
        std::string p = trim(tok.substr(8));
        if (p.empty()) return false;
        std::replace(p.begin(), p.end(), '\\', '/');
        r.process.push_back(p);
        return true;
    }
    if (startsWith(l, "geoip:"))   { if (l.size() <= 6) return false; r.ip.push_back(l); return true; }
    if (startsWith(l, "geosite:")) { if (l.size() <= 8) return false; r.domain.push_back(l); return true; }
    if (startsWith(l, "regexp:"))  { if (tok.size() <= 7) return false; r.domain.push_back("regexp:" + tok.substr(7)); return true; }
    if (startsWith(l, "domain:") || startsWith(l, "full:") || startsWith(l, "keyword:")) {
        size_t c = l.find(':');
        if (c + 1 >= l.size()) return false;
        r.domain.push_back(l);
        return true;
    }
    if (looksLikeIp(l)) { r.ip.push_back(l); return true; }
    std::string d;
    if (!plainDomain(tok, d)) return false;
    r.domain.push_back("domain:" + d);
    return true;
}

// --- Clash ---------------------------------------------------------------------
static int clashAction(const std::string& a) {
    std::string u = upperStr(trim(a));
    if (u == "DIRECT") return ACT_DIRECT;
    if (startsWith(u, "REJECT") || u == "BLOCK" || u == "DROP") return ACT_BLOCK;
    return ACT_PROXY;   // PROXY or any policy-group name
}

static bool clashCond(const std::string& typeIn, const std::string& valueIn, Rule& r) {
    std::string type = upperStr(trim(typeIn)), value = trim(valueIn);
    if (value.empty()) return false;
    std::string d;
    if (type == "DOMAIN")         { if (!plainDomain(value, d)) return false; r.domain.push_back("full:" + d); return true; }
    if (type == "DOMAIN-SUFFIX")  { if (!plainDomain(value, d)) return false; r.domain.push_back("domain:" + d); return true; }
    if (type == "DOMAIN-KEYWORD") { r.domain.push_back("keyword:" + lowerStr(value)); return true; }
    if (type == "DOMAIN-REGEX")   { r.domain.push_back("regexp:" + value); return true; }
    if (type == "GEOSITE")        { r.domain.push_back("geosite:" + lowerStr(value)); return true; }
    if (type == "GEOIP")          { r.ip.push_back("geoip:" + lowerStr(value)); return true; }
    if (type == "IP-CIDR" || type == "IP-CIDR6") { if (!looksLikeIp(value)) return false; r.ip.push_back(lowerStr(value)); return true; }
    if (type == "DST-PORT")       return validPorts(value, r.ports);
    if (type == "NETWORK")        { std::string n = lowerStr(value); if (n != "tcp" && n != "udp") return false; r.network = n; return true; }
    if (type == "PROCESS-NAME" || type == "PROCESS-PATH") {
        std::replace(value.begin(), value.end(), '\\', '/');
        r.process.push_back(value);
        return true;
    }
    return false;
}

static bool isClashType(const std::string& t) {
    static const char* types[] = { "DOMAIN", "DOMAIN-SUFFIX", "DOMAIN-KEYWORD", "DOMAIN-REGEX", "GEOSITE", "GEOIP",
                                   "IP-CIDR", "IP-CIDR6", "DST-PORT", "NETWORK", "PROCESS-NAME", "PROCESS-PATH",
                                   "MATCH", "FINAL", "AND", "OR", "NOT", "RULE-SET", "SRC-IP-CIDR", "SRC-PORT",
                                   "IP-SUFFIX", "IP-ASN", "DOMAIN-WILDCARD", "IN-PORT", "UID" };
    std::string u = upperStr(trim(t));
    for (const char* x : types) if (u == x) return true;
    return false;
}

// Returns false for lines we can't express. 'section' is the action of the
// surrounding [section], used when the line has no action of its own.
static bool parseClash(const std::string& line, int section, List& out) {
    std::string type = upperStr(trim(line.substr(0, line.find(','))));
    std::string rest = trim(line.substr(line.find(',') + 1));
    if (type == "MATCH" || type == "FINAL") {
        out.finalAction = clashAction(rest);
        return true;
    }
    Rule r;
    std::string actionStr;
    if (type == "AND") {
        // AND,((T,v),(T,v)),ACTION
        if (rest.size() < 4 || rest[0] != '(') return false;
        int depth = 0;
        size_t end = std::string::npos;
        for (size_t i = 0; i < rest.size(); ++i) {
            if (rest[i] == '(') ++depth;
            else if (rest[i] == ')' && --depth == 0) { end = i; break; }
        }
        if (end == std::string::npos) return false;
        std::string inner = rest.substr(1, end - 1);   // (T,v),(T,v)
        size_t p = 0;
        int n = 0;
        while (p < inner.size()) {
            size_t a = inner.find('(', p);
            if (a == std::string::npos) break;
            size_t b = inner.find(')', a);
            if (b == std::string::npos) return false;
            std::string item = inner.substr(a + 1, b - a - 1);
            size_t c = item.find(',');
            if (c == std::string::npos || !clashCond(item.substr(0, c), item.substr(c + 1), r)) return false;
            ++n;
            p = b + 1;
        }
        if (n == 0) return false;
        std::string tail = trim(rest.substr(end + 1));
        if (!tail.empty() && tail[0] == ',') actionStr = trim(tail.substr(1));
    } else {
        std::vector<std::string> f = split(rest, ',');
        if (f.empty() || f[0].empty()) return false;
        if (!clashCond(type, f[0], r)) return false;
        if (f.size() >= 2) actionStr = f[1];
    }
    if (!actionStr.empty()) actionStr = trim(actionStr.substr(0, actionStr.find(',')));
    if (actionStr.empty() || lowerStr(actionStr) == "no-resolve") {
        if (section < 0) return false;
        r.action = section;
    } else {
        r.action = clashAction(actionStr);
    }
    out.rules.push_back(r);
    return true;
}

// --- file ----------------------------------------------------------------------
static bool simple(const Rule& r) {
    if (!r.ports.empty() || !r.network.empty()) return false;
    int kinds = (r.domain.empty() ? 0 : 1) + (r.ip.empty() ? 0 : 1) + (r.process.empty() ? 0 : 1);
    return kinds == 1;
}

void parse(const std::string& textIn, List& out, int defaultBase) {
    out = List();
    out.base = defaultBase;
    std::string text = textIn;
    if (startsWith(text, "\xEF\xBB\xBF")) text = text.substr(3);
    int section = -1;
    std::vector<Rule> parsed;
    size_t pos = 0;
    int lineNo = 0;
    List tmp;
    while (pos <= text.size()) {
        size_t e = text.find('\n', pos);
        if (e == std::string::npos) e = text.size();
        std::string line = text.substr(pos, e - pos);
        pos = e + 1;
        ++lineNo;
        // comments: '#' at the start or after whitespace (regexps may contain '#')
        for (size_t i = 0; i < line.size(); ++i)
            if (line[i] == '#' && (i == 0 || isspace((unsigned char)line[i - 1]))) { line = line.substr(0, i); break; }
        line = trim(line);
        if (startsWith(line, "- ")) line = trim(line.substr(2));        // YAML list item
        if (line.size() >= 2 && (line[0] == '\'' || line[0] == '"') && line.back() == line[0])
            line = line.substr(1, line.size() - 2);
        if (line.empty()) { if (e >= text.size()) break; continue; }

        std::string l = lowerStr(line);
        if (startsWith(l, "base") && (l.find('=') != std::string::npos || l.find(':') != std::string::npos)) {
            size_t sep = l.find_first_of("=:");
            if (trim(l.substr(0, sep)) == "base") {
                int b = baseFromKey(l.substr(sep + 1));
                if (b >= 0) out.base = b; else out.badLines.push_back(lineNo);
                if (e >= text.size()) break;
                continue;
            }
        }
        if (l.front() == '[' && l.back() == ']') {
            std::string sec = trim(l.substr(1, l.size() - 2));
            if (sec == "proxy") section = ACT_PROXY;
            else if (sec == "direct") section = ACT_DIRECT;
            else if (sec == "block" || sec == "reject") section = ACT_BLOCK;
            else { section = -1; out.badLines.push_back(lineNo); }
            if (e >= text.size()) break;
            continue;
        }
        size_t comma = line.find(',');
        if (comma != std::string::npos && isClashType(line.substr(0, comma))) {
            if (!parseClash(line, section, tmp)) out.badLines.push_back(lineNo);
        } else if (section < 0) {
            out.badLines.push_back(lineNo);
        } else {
            Rule r;
            r.action = section;
            bool ok = true;
            size_t i = 0;
            while (ok && i < line.size()) {
                while (i < line.size() && isspace((unsigned char)line[i])) ++i;
                size_t j = i;
                while (j < line.size() && !isspace((unsigned char)line[j])) ++j;
                if (j > i) ok = addToken(line.substr(i, j - i), r);
                i = j;
            }
            if (ok) tmp.rules.push_back(r); else out.badLines.push_back(lineNo);
        }
        if (e >= text.size()) break;
    }
    if (tmp.finalAction >= 0) out.finalAction = tmp.finalAction;

    // Merge one-condition rules of the same action and kind; keep the rest as they are.
    const int order[] = { ACT_BLOCK, ACT_DIRECT, ACT_PROXY };
    for (int act : order) {
        Rule dom, ip, proc;
        dom.action = ip.action = proc.action = act;
        std::vector<Rule> complex;
        for (auto& r : tmp.rules) {
            if (r.action != act) continue;
            if (simple(r)) {
                for (auto& x : r.domain) if (std::find(dom.domain.begin(), dom.domain.end(), x) == dom.domain.end()) dom.domain.push_back(x);
                for (auto& x : r.ip) if (std::find(ip.ip.begin(), ip.ip.end(), x) == ip.ip.end()) ip.ip.push_back(x);
                for (auto& x : r.process) if (std::find(proc.process.begin(), proc.process.end(), x) == proc.process.end()) proc.process.push_back(x);
            } else {
                complex.push_back(r);
            }
        }
        for (auto& r : complex) out.rules.push_back(r);
        if (!dom.domain.empty()) out.rules.push_back(dom);
        if (!ip.ip.empty()) out.rules.push_back(ip);
        if (!proc.process.empty()) out.rules.push_back(proc);
    }
}

void collectGeo(const List& l, std::vector<std::string>& geosite, std::vector<std::string>& geoip) {
    auto add = [](std::vector<std::string>& v, const std::string& s) {
        if (std::find(v.begin(), v.end(), s) == v.end()) v.push_back(s);
    };
    for (auto& r : l.rules) {
        for (auto& d : r.domain) if (startsWith(d, "geosite:")) add(geosite, d.substr(8));
        for (auto& i : r.ip) if (startsWith(i, "geoip:")) add(geoip, i.substr(6));
    }
}

} // namespace rules
