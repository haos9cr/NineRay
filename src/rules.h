// rules.h - routing lists: the text format shared by both cores (Xray and
// sing-box). Author: haos9cr. MIT License.
//
//   base = blocked | except-ru | all | direct      (what happens to the rest)
//   [proxy] / [direct] / [block]                   (section = action)
//   one rule per line; several conditions on a line = AND:
//     example.com  full:a.b  keyword:x  regexp:...  geosite:youtube  +.example.com
//     1.2.3.4  10.0.0.0/8  geoip:telegram
//     process:steam.exe  port:443  port:27000-27100,27015  tcp  udp
//   Clash lines anywhere (their own action):
//     DOMAIN-SUFFIX,t.me,PROXY   IP-CIDR,1.2.3.0/24,DIRECT,no-resolve
//     PROCESS-NAME,x.exe,DIRECT  DST-PORT,25,REJECT  NETWORK,UDP,...
//     AND,((DST-PORT,443),(NETWORK,UDP)),REJECT    MATCH,DIRECT
//
//   apps = all | except | only                     (which programs use the VPN)
//   [apps]                                         (one program per line: Telegram.exe)
//     except: the programs always go direct; only: just they use the VPN, by the
//     rules above; everything else goes direct.
#pragma once
#include <string>
#include <vector>

namespace rules {

enum Action { ACT_PROXY = 0, ACT_DIRECT, ACT_BLOCK, ACT_COUNT };
enum Base { BASE_BLOCKED = 0, BASE_EXCEPT_RU, BASE_ALL, BASE_DIRECT, BASE_COUNT };
enum AppMode { APPS_ALL = 0, APPS_EXCEPT, APPS_ONLY, APPS_COUNT };

struct Rule {
    int action = ACT_PROXY;
    std::vector<std::string> domain;    // "domain:x" "full:x" "keyword:x" "regexp:x" "geosite:x"
    std::vector<std::string> ip;        // "1.2.3.0/24", "geoip:x"
    std::vector<std::string> process;   // as written: "steam.exe" or "C:/Games/x.exe"
    std::vector<std::string> ports;     // "443", "1000-2000"
    std::string network;                // "", "tcp", "udp"
};

struct List {
    int base = BASE_BLOCKED;
    int finalAction = -1;               // MATCH,<action>: overrides what the base sends "elsewhere"
    std::vector<Rule> rules;            // evaluation order: block, direct, proxy
    std::vector<int> badLines;          // 1-based
    int appMode = APPS_ALL;
    std::vector<std::string> apps;      // program names ("Telegram.exe")
};

// The list as the editor sees it: lines kept as written, per section.
struct Doc {
    int base = BASE_BLOCKED;
    int appMode = APPS_ALL;
    std::vector<std::string> apps;
    std::vector<std::string> lines[ACT_COUNT];   // [proxy] [direct] [block]
    std::vector<std::string> other;              // MATCH lines and lines outside sections
};

void parse(const std::string& text, List& out, int defaultBase = BASE_BLOCKED);

void parseDoc(const std::string& text, Doc& out);
// Text of the file (UTF-8 with BOM, CRLF); 'header' is prepended as is (comments).
std::string writeDoc(const Doc& d, const std::string& header);
bool validRule(const std::string& line);   // one line of a section, either syntax
std::string appName(const std::string& s); // "C:\x\Foo.exe" / "process:Foo.exe" -> "Foo.exe"; "" if not a name

const char* baseKey(int base);          // "blocked", "except-ru", "all", "direct"
int baseFromKey(const std::string& k);  // -1 if unknown

// Every "geosite:x" / "geoip:x" the list refers to (lower-case names).
void collectGeo(const List& l, std::vector<std::string>& geosite, std::vector<std::string>& geoip);

} // namespace rules
