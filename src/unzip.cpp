// unzip.cpp - minimal zip extractor (stored + deflate) with its own inflate,
// so updates need no external tool. Only what the core archives use:
// no encryption, no zip64 multi-disk. CRC-32 of every file is checked.
// Author: haos9cr. MIT License.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>
#include "platform.h"

namespace {

// ---------------------------------------------------------------- inflate (RFC 1951)
struct Bits {
    const uint8_t* p;
    size_t n, pos = 0;
    uint32_t buf = 0;
    int cnt = 0;
    bool err = false;
    int need(int k) {
        while (cnt < k) {
            if (pos >= n) { err = true; return 0; }
            buf |= (uint32_t)p[pos++] << cnt;
            cnt += 8;
        }
        int v = (int)(buf & ((1u << k) - 1));
        buf >>= k;
        cnt -= k;
        return v;
    }
};

struct Huff {
    short count[16];
    short sym[320];
};

static bool build(Huff& h, const short* len, int n) {
    memset(h.count, 0, sizeof(h.count));
    for (int i = 0; i < n; ++i) h.count[len[i]]++;
    if (h.count[0] == n) return true;   // empty code (allowed for distances)
    int left = 1;
    for (int l = 1; l < 16; ++l) { left <<= 1; left -= h.count[l]; if (left < 0) return false; }
    short offs[16];
    offs[1] = 0;
    for (int l = 1; l < 15; ++l) offs[l + 1] = offs[l] + h.count[l];
    for (int i = 0; i < n; ++i) if (len[i]) h.sym[offs[len[i]]++] = (short)i;
    return true;
}

static int decode(Bits& b, const Huff& h) {
    int code = 0, first = 0, index = 0;
    for (int l = 1; l < 16; ++l) {
        code |= b.need(1);
        if (b.err) return -1;
        int c = h.count[l];
        if (code - c < first) return h.sym[index + (code - first)];
        index += c;
        first += c;
        first <<= 1;
        code <<= 1;
    }
    return -1;
}

static const short kLBase[29] = {3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258};
static const short kLExt[29]  = {0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0};
static const short kDBase[30] = {1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577};
static const short kDExt[30]  = {0,0,0,0,1,1,2,2,3,3,4,4,5,5,6,6,7,7,8,8,9,9,10,10,11,11,12,12,13,13};

static bool codes(Bits& b, std::vector<uint8_t>& out, const Huff& lc, const Huff& dc, size_t limit) {
    for (;;) {
        int s = decode(b, lc);
        if (s < 0) return false;
        if (s < 256) {
            if (out.size() >= limit) return false;
            out.push_back((uint8_t)s);
        } else if (s == 256) {
            return true;
        } else {
            s -= 257;
            if (s >= 29) return false;
            size_t len = (size_t)kLBase[s] + b.need(kLExt[s]);
            int d = decode(b, dc);
            if (d < 0 || d >= 30) return false;
            size_t dist = (size_t)kDBase[d] + b.need(kDExt[d]);
            if (b.err || dist > out.size() || out.size() + len > limit) return false;
            size_t from = out.size() - dist;
            for (size_t i = 0; i < len; ++i) out.push_back(out[from + i]);
        }
    }
}

static bool inflate(const uint8_t* src, size_t n, std::vector<uint8_t>& out, size_t expect) {
    Bits b{src, n};
    out.clear();
    out.reserve(expect);
    const size_t limit = expect;   // never grow past the size the archive declares
    int last;
    do {
        last = b.need(1);
        int type = b.need(2);
        if (b.err) return false;
        if (type == 0) {
            b.buf = 0; b.cnt = 0;   // drop to byte boundary
            if (b.pos + 4 > n) return false;
            unsigned len = src[b.pos] | (src[b.pos + 1] << 8);
            unsigned nlen = src[b.pos + 2] | (src[b.pos + 3] << 8);
            b.pos += 4;
            if (len != (~nlen & 0xFFFF) || b.pos + len > n || out.size() + len > limit) return false;
            out.insert(out.end(), src + b.pos, src + b.pos + len);
            b.pos += len;
        } else if (type == 1) {
            static Huff fl, fd;
            static bool ready = false;
            if (!ready) {
                short len[288];
                int i = 0;
                for (; i < 144; ++i) len[i] = 8;
                for (; i < 256; ++i) len[i] = 9;
                for (; i < 280; ++i) len[i] = 7;
                for (; i < 288; ++i) len[i] = 8;
                build(fl, len, 288);
                for (i = 0; i < 30; ++i) len[i] = 5;
                build(fd, len, 30);
                ready = true;
            }
            if (!codes(b, out, fl, fd, limit)) return false;
        } else if (type == 2) {
            static const uint8_t ord[19] = {16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15};
            int nlen = b.need(5) + 257, ndist = b.need(5) + 1, ncode = b.need(4) + 4;
            if (b.err || nlen > 286 || ndist > 30) return false;
            short len[320] = {};
            for (int i = 0; i < ncode; ++i) len[ord[i]] = (short)b.need(3);
            Huff lc, dc;
            if (!build(lc, len, 19)) return false;
            int idx = 0;
            while (idx < nlen + ndist) {
                int s = decode(b, lc);
                if (s < 0) return false;
                if (s < 16) { len[idx++] = (short)s; continue; }
                short v = 0;
                int rep;
                if (s == 16) { if (idx == 0) return false; v = len[idx - 1]; rep = 3 + b.need(2); }
                else if (s == 17) rep = 3 + b.need(3);
                else rep = 11 + b.need(7);
                if (b.err || idx + rep > nlen + ndist) return false;
                while (rep--) len[idx++] = v;
            }
            if (len[256] == 0) return false;
            memset(&lc, 0, sizeof(lc));
            if (!build(lc, len, nlen) || !build(dc, len + nlen, ndist)) return false;
            if (!codes(b, out, lc, dc, limit)) return false;
        } else {
            return false;
        }
    } while (!last);
    return out.size() == expect;
}

// ---------------------------------------------------------------- CRC-32
static uint32_t crc32(const uint8_t* p, size_t n) {
    static uint32_t t[256];
    static bool init = false;
    if (!init) {
        for (uint32_t i = 0; i < 256; ++i) {
            uint32_t c = i;
            for (int k = 0; k < 8; ++k) c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
            t[i] = c;
        }
        init = true;
    }
    uint32_t c = 0xFFFFFFFFu;
    for (size_t i = 0; i < n; ++i) c = t[(c ^ p[i]) & 0xFF] ^ (c >> 8);
    return c ^ 0xFFFFFFFFu;
}

static uint16_t u16(const uint8_t* p) { return (uint16_t)(p[0] | (p[1] << 8)); }
static uint32_t u32(const uint8_t* p) { return p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32_t)p[3] << 24); }

// Reject absolute paths, drive letters and ".." so an archive can't write outside destDir.
static bool safeName(std::wstring& name) {
    for (auto& c : name) if (c == L'/') c = L'\\';
    if (name.empty() || name[0] == L'\\' || name.find(L':') != std::wstring::npos) return false;
    size_t s = 0;
    while (s <= name.size()) {
        size_t e = name.find(L'\\', s);
        if (e == std::wstring::npos) e = name.size();
        std::wstring part = name.substr(s, e - s);
        if (part == L"..") return false;
        s = e + 1;
    }
    return true;
}

}   // namespace

namespace plat {

bool extractZip(const std::wstring& zip, const std::wstring& destDir) {
    std::string data;
    if (!readFile(zip, data) || data.size() < 22) return false;
    const uint8_t* d = (const uint8_t*)data.data();
    size_t n = data.size();

    // End of central directory: last 22..(22+65535) bytes.
    size_t eocd = std::string::npos;
    size_t stop = n > 22 + 65535 ? n - 22 - 65535 : 0;
    for (size_t i = n - 22 + 1; i-- > stop;) {
        if (u32(d + i) == 0x06054b50) { eocd = i; break; }
    }
    if (eocd == std::string::npos) return false;
    uint32_t entries = u16(d + eocd + 10);
    uint32_t cdOff = u32(d + eocd + 16);
    if (cdOff >= n || !ensureDir(destDir)) return false;

    size_t p = cdOff;
    std::vector<uint8_t> buf;
    for (uint32_t e = 0; e < entries; ++e) {
        if (p + 46 > n || u32(d + p) != 0x02014b50) return false;
        uint16_t flags = u16(d + p + 8), method = u16(d + p + 10);
        uint32_t crc = u32(d + p + 16), csize = u32(d + p + 20), usize = u32(d + p + 24);
        uint16_t nameLen = u16(d + p + 28), extraLen = u16(d + p + 30), commLen = u16(d + p + 32);
        uint32_t lho = u32(d + p + 42);
        if (p + 46 + nameLen > n) return false;
        std::string rawName((const char*)d + p + 46, nameLen);
        p += 46 + (size_t)nameLen + extraLen + commLen;

        if (flags & 1) return false;                                   // encrypted
        if (csize == 0xFFFFFFFFu || usize == 0xFFFFFFFFu) return false; // zip64: not used by cores
        std::wstring name = (flags & 0x800) ? fromUtf8(rawName)
                                            : std::wstring(rawName.begin(), rawName.end());
        if (!safeName(name)) return false;
        bool isDir = !name.empty() && name.back() == L'\\';
        std::wstring out = join(destDir, name);
        if (isDir) { ensureDir(out); continue; }
        size_t slash = out.find_last_of(L'\\');
        if (slash != std::wstring::npos) ensureDir(out.substr(0, slash));

        if (lho + 30 > n || u32(d + lho) != 0x04034b50) return false;
        size_t dataOff = lho + 30 + (size_t)u16(d + lho + 26) + u16(d + lho + 28);
        if (dataOff + csize > n) return false;
        const uint8_t* src = d + dataOff;
        if (method == 0) {
            if (csize != usize) return false;
            buf.assign(src, src + csize);
        } else if (method == 8) {
            if (!inflate(src, csize, buf, usize)) return false;
        } else {
            return false;
        }
        if (crc32(buf.data(), buf.size()) != crc) return false;
        if (!writeFile(out, std::string((const char*)buf.data(), buf.size()))) return false;
    }
    return true;
}

}   // namespace plat
