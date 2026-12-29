// Unpacks zlib data (RFC 1950 and 1951), checking every length, distance and the final checksum.
#include "zlib.h"
#include <cstdint>
#include <cstring>
namespace {
struct Bits { const uint8_t* p, *end; uint64_t v = 0; int n = 0, over = 0;
    void fill() { while (n <= 56) { if (p < end) v |= uint64_t(*p++) << n; else ++over; n += 8; } }
    uint32_t get(int c) { if (n < c) fill(); const uint32_t r = uint32_t(v & ((1ull << c) - 1)); v >>= c; n -= c; return r; }
    bool past() const { return over * 8 > n; } };
struct Huff { uint16_t fast[1024]; uint16_t count[16], sym[320];
    bool make(const uint8_t* len, int n, bool partial) {
        memset(count, 0, sizeof count); for (int i = 0; i < n; ++i) ++count[len[i]];
        count[0] = 0; int left = 1; for (int i = 1; i < 16; ++i) { left = left * 2 - count[i]; if (left < 0) return false; } if (left > 0 && !partial) return false;
        uint16_t offs[16]; offs[1] = 0; for (int i = 1; i < 15; ++i) offs[i + 1] = offs[i] + count[i];
        int code = 0; uint16_t next[16] = {}; for (int i = 1; i < 16; ++i) { code = (code + (i > 1 ? count[i - 1] : 0)) << 1; next[i] = uint16_t(code); }
        memset(fast, 0, sizeof fast);
        for (int i = 0; i < n; ++i) if (const int l = len[i]) { sym[offs[l]++] = uint16_t(i); int c = next[l]++; if (l <= 10) { int r = 0; for (int b = 0; b < l; ++b) r |= ((c >> b) & 1) << (l - 1 - b); for (; r < 1024; r += 1 << l) fast[r] = uint16_t(i << 4 | l); } }
        return true; }
    int read(Bits& b) const {
        if (b.n < 16) b.fill();
        if (const uint16_t f = fast[b.v & 1023]) { b.v >>= f & 15; b.n -= f & 15; return f >> 4; }
        int code = 0, first = 0, index = 0; uint64_t v = b.v;
        for (int l = 1; l < 16; ++l) { code |= int(v & 1); v >>= 1; const int c = count[l]; if (code - c < first) { b.v >>= l; b.n -= l; return sym[index + code - first]; } index += c; first = (first + c) << 1; code <<= 1; }
        return -1; } };
const uint16_t lbase[] = {3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258}, dbase[] = {1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577};
const uint8_t lext[] = {0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0}, dext[] = {0,0,0,0,1,1,2,2,3,3,4,4,5,5,6,6,7,7,8,8,9,9,10,10,11,11,12,12,13,13};
}
int uncompress2(Bytef* out, uLongf* outSize, const Bytef* in, uLong* inSize) {
    const uint32_t cap = *outSize; uint32_t w = 0; const uLong n = *inSize;
    if (n < 6 || (in[0] & 15) != 8 || (in[0] >> 4) > 7 || (in[0] * 256 + in[1]) % 31 || in[1] & 32) return Z_DATA_ERROR;
    Bits b{in + 2, in + n}; Huff L, D; bool last;
    do {
        last = b.get(1); const int type = int(b.get(2));
        if (type == 0) {
            b.get(b.n & 7); const uint32_t len = b.get(16), inv = b.get(16); if ((len ^ inv) != 0xffff || b.past()) return Z_DATA_ERROR;
            if (len > cap - w) return Z_BUF_ERROR;
            for (uint32_t i = 0; i < len; ++i) out[w++] = uint8_t(b.get(8));
            if (b.past()) return Z_DATA_ERROR; continue;
        }
        if (type == 3) return Z_DATA_ERROR;
        uint8_t len[320];
        if (type == 1) { int i = 0; for (; i < 144; ++i) len[i] = 8; for (; i < 256; ++i) len[i] = 9; for (; i < 280; ++i) len[i] = 7; for (; i < 288; ++i) len[i] = 8; L.make(len, 288, false); memset(len, 5, 30); D.make(len, 30, true); }
        else {
            const int nl = int(b.get(5)) + 257, nd = int(b.get(5)) + 1, nc = int(b.get(4)) + 4; if (nl > 286 || nd > 30) return Z_DATA_ERROR;
            static const uint8_t order[] = {16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15}; uint8_t cl[19] = {}; for (int i = 0; i < nc; ++i) cl[order[i]] = uint8_t(b.get(3));
            Huff C; if (!C.make(cl, 19, false)) return Z_DATA_ERROR;
            for (int i = 0; i < nl + nd;) { const int s = C.read(b); if (s < 0 || b.past()) return Z_DATA_ERROR; if (s < 16) { len[i++] = uint8_t(s); continue; }
                int r; uint8_t v = 0; if (s == 16) { if (!i) return Z_DATA_ERROR; v = len[i - 1]; r = 3 + int(b.get(2)); } else r = s == 17 ? 3 + int(b.get(3)) : 11 + int(b.get(7));
                if (i + r > nl + nd) return Z_DATA_ERROR; while (r--) len[i++] = v; }
            int used = 0; for (int i = 0; i < nd; ++i) used += len[nl + i] != 0;
            if (!len[256] || !L.make(len, nl, false) || !D.make(len + nl, nd, used < 2)) return Z_DATA_ERROR;
        }
        for (;;) {
            const int s = L.read(b); if (s < 0 || b.past()) return Z_DATA_ERROR;
            if (s < 256) { if (w >= cap) return Z_BUF_ERROR; out[w++] = uint8_t(s); continue; }
            if (s == 256) break;
            if (s > 285) return Z_DATA_ERROR;
            const uint32_t l = lbase[s - 257] + b.get(lext[s - 257]); const int ds = D.read(b); if (ds < 0 || ds > 29) return Z_DATA_ERROR;
            const uint32_t d = dbase[ds] + b.get(dext[ds]); if (d > w) return Z_DATA_ERROR; if (l > cap - w) return Z_BUF_ERROR;
            for (uint32_t i = 0; i < l; ++i, ++w) out[w] = out[w - d];
        }
    } while (!last);
    b.get(b.n & 7); uint32_t sum = 0; for (int i = 0; i < 4; ++i) sum = sum << 8 | b.get(8); if (b.past()) return Z_DATA_ERROR;
    uint32_t a = 1, c = 0; for (uint32_t i = 0; i < w;) { const uint32_t e = w - i > 5552 ? i + 5552 : w; for (; i < e; ++i) c += a += out[i]; a %= 65521; c %= 65521; }
    if ((c << 16 | a) != sum) return Z_DATA_ERROR;
    *outSize = w; *inSize = uLong(n - (b.end - b.p) - (b.n / 8 - b.over)); return Z_OK;
}
int uncompress(Bytef* out, uLongf* outSize, const Bytef* in, uLong inSize) { return uncompress2(out, outSize, in, &inSize); }
