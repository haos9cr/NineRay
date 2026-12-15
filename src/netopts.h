// netopts.h - connection options shared by both config builders.
// Author: haos9cr. MIT License.
#pragma once

namespace netopts {

enum Fragment { FRAG_OFF = 0, FRAG_SERVER, FRAG_ALL };
enum LogLevel { LOG_WARN = 0, LOG_INFO, LOG_DEBUG };

struct Opts {
    bool tun = true;            // false: plain local proxy (system proxy mode)
    bool ipv6 = true;
    bool leakProtect = true;
    bool blockAds = false;
    bool fakeip = false;
    bool mux = false;           // Xray VLESS without Vision only
    int fragment = FRAG_OFF;    // TLS ClientHello fragmentation
    int mtu = 0;                // 0 = core default
    int stack = 0;              // sing-box TUN stack: 0 mixed, 1 system, 2 gvisor
    int dnsRemote = 0;          // index into kRemoteDns
    int dnsDirect = 0;          // index into kDirectDns
    int hy2Up = 0, hy2Down = 0; // Mbit/s; both set = Brutal, otherwise BBR
    int hy2Hop = 30;            // port hopping interval, seconds
    int logLevel = LOG_WARN;
    int socksPort = 10808;      // SOCKS5/mixed; HTTP on +1
};

struct DnsServer {
    const char* ip;     // address the query goes to
    bool doh;           // DNS over HTTPS (https://ip/dns-query) or plain UDP
};

// Resolver for names that go through the server: always DoH, sent through the proxy.
static const DnsServer kRemoteDns[] = {
    { "1.1.1.1", true },        // Cloudflare
    { "8.8.8.8", true },        // Google
    { "9.9.9.9", true },        // Quad9
    { "94.140.14.14", true },   // AdGuard
};
static const int kRemoteDnsCount = 4;

// Resolver for names that go direct. Different addresses from the remote list,
// so routing can tell the two apart.
static const DnsServer kDirectDns[] = {
    { "77.88.8.8", false },     // Yandex
    { "1.0.0.1", true },        // Cloudflare
    { "8.8.4.4", true },        // Google
    { "94.140.15.15", true },   // AdGuard
};
static const int kDirectDnsCount = 4;

inline const DnsServer& remoteDns(const Opts& o) {
    return kRemoteDns[(o.dnsRemote >= 0 && o.dnsRemote < kRemoteDnsCount) ? o.dnsRemote : 0];
}
inline const DnsServer& directDns(const Opts& o) {
    return kDirectDns[(o.dnsDirect >= 0 && o.dnsDirect < kDirectDnsCount) ? o.dnsDirect : 0];
}

} // namespace netopts
