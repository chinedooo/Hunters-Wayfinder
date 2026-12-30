// The game's own title font, read from this copy of the game (menu\<language>\font.gfx) and turned into a TrueType font in memory.
// The outlines are quadratic curves in both formats, so nothing is approximated. The choice of letters and the scale are those of
// MikeTat1988's extract_native_map_font.py. Anything unexpected in the file gives an empty result, never a crash.
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <stdexcept>
#include <vector>

namespace GameFont {
using Bytes = std::vector<uint8_t>;
struct In {
    const uint8_t *b; size_t n;
    void need(size_t p, size_t k) const { if (p > n || k > n - p) throw std::runtime_error("font"); }
    uint32_t u16(size_t p) const { need(p, 2); return b[p] | b[p + 1] << 8; }
    uint32_t u32(size_t p) const { need(p, 4); return b[p] | b[p + 1] << 8 | b[p + 2] << 16 | uint32_t(b[p + 3]) << 24; }
};
struct Bits {
    const uint8_t *b; size_t n, p = 0;
    uint32_t u(int k) { uint32_t v = 0; while (k--) { if (p >= n * 8) throw std::runtime_error("font"); v = v << 1 | (b[p / 8] >> (7 - p % 8) & 1); ++p; } return v; }
    int s(int k) { const uint32_t v = u(k); return k && v >> (k - 1) & 1 ? int(int64_t(v) - (int64_t(1) << k)) : int(v); }
};
struct Point { int x, y; bool on; };
inline int Scale(int v) { return int(std::nearbyint(v / 10.0)); }
inline std::vector<std::vector<Point>> Outline(const uint8_t *b, size_t n) {
    Bits in{b, n}; const int fills = in.u(4), lines = in.u(4); std::vector<std::vector<Point>> all; int x = 0, y = 0;
    const auto add = [&](int px, int py, bool on) { if (all.empty()) all.push_back({{0, 0, true}}); all.back().push_back({Scale(px), Scale(-py), on}); };
    for (;;) {
        if (!in.u(1)) {
            const uint32_t f = in.u(5); if (!f) break;
            if (f & 1) { const int k = in.u(5); x = in.s(k); y = in.s(k); all.push_back({{Scale(x), Scale(-y), true}}); }
            if (f & 2) in.u(fills);
            if (f & 4) in.u(fills);
            if (f & 8) in.u(lines);
            if (f & 16) throw std::runtime_error("font");
        } else {
            const bool straight = in.u(1); const int k = in.u(4) + 2;
            if (straight) { if (in.u(1)) { x += in.s(k); y += in.s(k); } else if (in.u(1)) y += in.s(k); else x += in.s(k); add(x, y, true); }
            else { const int cx = x + in.s(k), cy = y + in.s(k); x = cx + in.s(k); y = cy + in.s(k); add(cx, cy, false); add(x, y, true); }
        }
    }
    for (auto &c : all) if (c.size() > 1 && c.back().on && c.back().x == c[0].x && c.back().y == c[0].y) c.pop_back();
    std::erase_if(all, [](const auto &c) { return c.size() < 2; });
    return all;
}
inline void Put16(Bytes &o, int v) { o.push_back(uint8_t(v >> 8)); o.push_back(uint8_t(v)); }
inline void Put32(Bytes &o, uint32_t v) { Put16(o, int(v >> 16)); Put16(o, int(v & 0xffff)); }

inline Bytes Convert(const Bytes &file) {
    const In all{file.data(), file.size()}; if (all.u32(0) << 8 != 0x58464700u && all.u32(0) << 8 != 0x53574600u) return {};     // GFX or FWS
    size_t p = 8; all.need(p, 1); p += (5 + 4 * (file[8] >> 3) + 7) / 8 + 4; In f{nullptr, 0};
    while (p + 2 <= file.size()) {
        const uint32_t h = all.u16(p); size_t len = h & 63; p += 2; if (len == 63) { len = all.u32(p); p += 4; }
        all.need(p, len); if (h >> 6 == 75) { f = {file.data() + p, len}; break; } p += len;                                      // DefineFont3
    }
    if (!f.b) return {};
    f.need(0, 5); const int flags = f.b[2]; const size_t name = f.b[4], count = f.u16(5 + name), base = 7 + name; const bool wide = flags & 8, codes16 = flags & 4;
    if (!(flags & 128)) return {};
    const auto offset = [&](size_t i) { return size_t(wide ? f.u32(base + i * 4) : f.u16(base + i * 2)); };
    const size_t codes = base + offset(count), metrics = codes + count * (codes16 ? 2 : 1);
    const auto metric = [&](size_t i) { return int(int16_t(f.u16(metrics + i * 2))); };
    std::map<uint32_t, size_t> letters;
    for (size_t i = 0; i < count; ++i) { f.need(codes + i, 1); const uint32_t c = codes16 ? f.u16(codes + i * 2) : f.b[codes + i]; if ((c >= 32 && c <= 0x24f) || (c >= 0x400 && c <= 0x52f) || (c >= 0x2000 && c <= 0x206f)) letters.emplace(c, i); }
    for (const char c : {'A', 'e', 'y', 'M'}) if (!letters.count(c)) return {};
    Bytes glyf, loca, hmtx, cmap; int top = 0, bottom = 0, left = 0, right = 0, widest = 1024; Put32(loca, 0); Put32(loca, 0); Put16(hmtx, 1024); Put16(hmtx, 0);
    Put16(cmap, 0); Put16(cmap, 1); Put16(cmap, 3); Put16(cmap, 10); Put32(cmap, 12); Put16(cmap, 12); Put16(cmap, 0); Put32(cmap, uint32_t(16 + 12 * letters.size())); Put32(cmap, 0); Put32(cmap, uint32_t(letters.size()));
    uint32_t id = 1;
    for (const auto &[c, i] : letters) {
        const size_t a = offset(i), b = offset(i + 1); if (b < a) return {}; f.need(base + a, b - a); const auto shape = Outline(f.b + base + a, b - a);
        if (!shape.empty()) {
            int x0 = 32767, y0 = 32767, x1 = -32768, y1 = -32768; for (const auto &k : shape) for (const auto &q : k) { x0 = std::min(x0, q.x); x1 = std::max(x1, q.x); y0 = std::min(y0, q.y); y1 = std::max(y1, q.y); }
            Put16(glyf, int(shape.size())); Put16(glyf, x0); Put16(glyf, y0); Put16(glyf, x1); Put16(glyf, y1); int end = -1; for (const auto &k : shape) Put16(glyf, end += int(k.size())); Put16(glyf, 0);
            for (const auto &k : shape) for (const auto &q : k) glyf.push_back(q.on);
            int last = 0; for (const auto &k : shape) for (const auto &q : k) { Put16(glyf, q.x - last); last = q.x; }
            last = 0; for (const auto &k : shape) for (const auto &q : k) { Put16(glyf, q.y - last); last = q.y; }
            while (glyf.size() % 4) glyf.push_back(0);
            left = std::min(left, x0); right = std::max(right, x1); bottom = std::min(bottom, y0); top = std::max(top, y1);
        }
        const int advance = std::max(1, Scale(metric(3 + i))); widest = std::max(widest, advance); Put32(loca, uint32_t(glyf.size())); Put16(hmtx, advance); Put16(hmtx, 0); Put32(cmap, c); Put32(cmap, c); Put32(cmap, id++);
    }
    Bytes head, hhea, maxp; const int up = Scale(metric(0)), down = -std::abs(Scale(metric(1))), gap = std::max(0, Scale(metric(2)));
    Put32(head, 0x10000); Put32(head, 0x10000); Put32(head, 0); Put32(head, 0x5f0f3cf5); Put16(head, 0); Put16(head, 2048); for (int i = 0; i < 4; ++i) Put32(head, 0);
    for (int v : {left, bottom, right, top, 0, 8, 2, 1, 0}) Put16(head, v);
    Put32(hhea, 0x10000); for (int v : {up, down, gap, widest, 0, 0, right, 1, 0, 0, 0, 0, 0, 0, 0, int(id)}) Put16(hhea, v);
    Put32(maxp, 0x10000); Put16(maxp, int(id)); for (int i = 0; i < 13; ++i) Put16(maxp, i == 5 ? 2 : 0);
    const std::pair<const char *, const Bytes *> tables[] = {{"cmap", &cmap}, {"glyf", &glyf}, {"head", &head}, {"hhea", &hhea}, {"hmtx", &hmtx}, {"loca", &loca}, {"maxp", &maxp}};
    Bytes out; Put32(out, 0x10000); Put16(out, 7); Put16(out, 64); Put16(out, 2); Put16(out, 48); uint32_t at = 12 + 16 * 7;
    for (const auto &[tag, t] : tables) { out.insert(out.end(), tag, tag + 4); Put32(out, 0); Put32(out, at); Put32(out, uint32_t(t->size())); at += uint32_t((t->size() + 3) & ~size_t(3)); }
    for (const auto &[tag, t] : tables) { out.insert(out.end(), t->begin(), t->end()); while (out.size() % 4) out.push_back(0); }
    return out;
}
// menu: the game's dvdroot_ps4\menu folder. Nearly every language has the same file; the first one with the letters needed is used.
inline Bytes Read(const std::filesystem::path &menu) {
    std::vector<std::filesystem::path> tries{menu / "enggb", menu / "engus"}; std::error_code e;
    for (std::filesystem::directory_iterator d(menu, e), end; !e && d != end; d.increment(e)) tries.push_back(d->path());
    for (const auto &t : tries) try {
        std::ifstream in(t / "font.gfx", std::ios::binary | std::ios::ate); if (!in) continue;
        const auto size = std::streamoff(in.tellg()); if (size < 64 || size > (64 << 20)) continue;
        Bytes b(static_cast<size_t>(size)); in.seekg(0); if (!in.read(reinterpret_cast<char *>(b.data()), size)) continue;
        if (Bytes f = Convert(b); !f.empty()) return f;
    } catch (const std::exception &) {}
    return {};
}
} // namespace GameFont
