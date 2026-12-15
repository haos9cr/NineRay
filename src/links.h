// links.h - share links -> outbound JSON.
//   vless://      -> Xray (outboundJson)
//   hysteria2://, hy2:// -> sing-box (hy2OutboundJson)
// Author: haos9cr. MIT License.
#pragma once
#include <string>
#include <vector>

namespace links {

struct Vless {
    std::string uuid, host;
    int port = 0;
    std::string encryption = "none", flow;
    std::string security = "none";            // none | tls | reality
    std::string sni, fp, alpn, pbk, sid, spx, pqv;
    bool insecure = false;
    std::string type = "tcp";                 // tcp | raw | ws | grpc | xhttp | httpupgrade
    std::string path, hostHeader, serviceName, mode, headerType, extra, authority;
    std::string name;                         // #fragment, UTF-8
};

enum Kind { K_NONE = 0, K_VLESS, K_HY2 };
Kind kindOf(const std::string& link);

struct Hy2 {
    std::string password, host;
    int port = 443;
    std::vector<std::string> hopPorts;        // sing-box "start:end" ranges (port hopping)
    std::string obfs, obfsPassword, sni, alpn, pinSha256;
    bool insecure = false;
    int upMbps = 0, downMbps = 0;
    std::string name;
};

bool parseHy2(const std::string& link, Hy2& h, std::string& err);
// sing-box outbound object (tag "proxy").
// upMbps/downMbps: both > 0 switches to Brutal congestion control; hopSec: port hopping interval.
std::string hy2OutboundJson(const Hy2& h, int upMbps = 0, int downMbps = 0, int hopSec = 30);
std::string summary(const Hy2& h);

// Pulls every supported link out of pasted text (one per line or separated by
// spaces). A base64-encoded subscription body is decoded first.
std::vector<std::string> extract(const std::string& text);
bool base64Decode(const std::string& in, std::string& out);   // standard or URL-safe, padding optional

bool parse(const std::string& link, Vless& v, std::string& err);

// Outbound object (tag "proxy") for the Xray config. 'domainStrategy' makes Xray
// resolve the server name with its own DNS module (see xrayconf.cpp: the system
// resolver would loop back into the tunnel).
std::string outboundJson(const Vless& v, const char* domainStrategy = "UseIP",
                         const char* dialerProxy = nullptr, bool mux = false);

// True when 'host' is a literal IPv4/IPv6 address.
bool isIpLiteral(const std::string& host);

// "VLESS - Reality - TCP" (middle-dot separated)
std::string summary(const Vless& v);

// JSON string literal (quoted, escaped).
std::string jstr(const std::string& s);

} // namespace links
