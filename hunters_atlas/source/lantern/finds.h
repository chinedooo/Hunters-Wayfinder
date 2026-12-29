// SPDX-License-Identifier: GPL-2.0-or-later
// The maps that lie in the world (only with maps/map_pickups.json): a purple glow, the prompt, the note in the save. Included by lantern.cpp, inside its namespace.
// The glow is the game's own item glow, read from this copy of the game and tinted in memory; no file of the game is changed.
constexpr int32_t kPurple = 900290, kWhite = 900201;                                 // the first is a number the game has no effect for
std::vector<unsigned char> glow_data; std::atomic<bool> glow_ready{false};
uint32_t Le(const std::vector<unsigned char> &b, size_t at) { uint32_t v = 0; if (at + 4 <= b.size()) memcpy(&v, &b[at], 4); return v; }
DWORD WINAPI LoadGlow(void *) {
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
    std::vector<unsigned char> in, all; const std::string name = dir.substr(0, dir.find_last_of('\\')) + "\\game\\dvdroot_ps4\\sfx\\frpg_sfxbnd_commoneffects.ffxbnd.dcx";
    if (FILE *f = fopen(name.c_str(), "rb")) { fseek(f, 0, SEEK_END); const long n = ftell(f); if (n > 0x60 && n < 100 << 20) { in.resize(n); fseek(f, 0, SEEK_SET); if (fread(in.data(), 1, n, f) != size_t(n)) in.clear(); } fclose(f); }
    const auto big = [&](size_t at) { return __builtin_bswap32(Le(in, at)); };
    if (in.size() > 0x60 && !memcmp(in.data(), "DCX", 4) && !memcmp(&in[0x18], "DCS", 4) && !memcmp(&in[0x28], "DFLT", 4) && !memcmp(&in[0x44], "DCA", 4)) {
        const uint32_t whole = big(0x1c), packed = big(0x20); const size_t from = 0x44 + big(0x48);
        if (whole < 400u << 20 && from < in.size() && packed <= in.size() - from) { all.resize(whole); uLongf got = whole; uLong used = packed; if (uncompress2(all.data(), &got, &in[from], &used) != Z_OK || got != whole) all.clear(); }
    }
    in = {};
    std::vector<unsigned char> e;
    if (all.size() > 64 && !memcmp(all.data(), "BND4", 4)) for (uint32_t i = 0, n = Le(all, 12), step = Le(all, 32); i < n && i < 20000 && step >= 36; ++i) {
        const size_t q = 64 + size_t(i) * step; const uint32_t size = Le(all, q + 8), off = Le(all, q + 24);
        if (off < all.size() && size <= all.size() - off && size == 114392 && !memcmp(&all[off], "FXR", 4) && Le(all, off + 0x38) == uint32_t(kWhite)) { e.assign(&all[off], &all[off] + size); break; }
    }
    int n = 0; for (size_t o = 0x11700; o < 0x119b0 && o + 16 <= e.size(); o += 16) {
        float c[4]; memcpy(c, &e[o], 16); if (c[0] != 1 || !(c[1] > .5f && c[1] <= 1 && c[2] > .5f && c[2] <= 1 && c[3] >= 0 && c[3] <= 1)) break;
        c[0] = .55f; c[1] *= .12f; c[2] = 1; memcpy(&e[o], c, 16); ++n; }
    if (n == 43) { glow_data = std::move(e); glow_ready.store(true, std::memory_order_release); Say("maps to find: purple glow ready"); } else Say("maps to find: the item glow was not as expected (%d); using the plain one", n);
    return 0;
}
bool AddGlow() {                                                                     // hands the game the raw effect the way its own loader does; no if it already has it
    static const unsigned char want[] = {0x55,0x48,0x89,0xe5,0x41,0x57,0x41,0x56,0x41,0x55,0x41,0x54,0x53,0x48,0x81,0xec,0x78,0x01,0x00,0x00,0x41,0x89,0xcf,0x49,0x89,0xd4,0x41,0x89,0xf5}, give[] = {0x55,0x48,0x89,0xe5};
    if (!glow_ready.load(std::memory_order_acquire)) return false;
    const uintptr_t f = image + 0xf295d0, m = Ptr(image + 0x5540370), a = m ? Ptr(m + 0x70) : 0, b = a ? Ptr(a + 0x18) : 0, c = b ? Ptr(b + 8) : 0, p = c ? Ptr(c + 8) : 0, q = p ? Ptr(p + 0x178) : 0, r = q ? Ptr(q + 0x30) : 0, store = r ? Ptr(r + 0x108) : 0, heap = Ptr(image + 0x56c8290);
    if (!store || !heap || !Same(f, want) || !Same(image + 0x2ba1b80, give)) return false;
    static unsigned char *raw;                                                       // stays with the game once it has taken it
    if (!raw) raw = reinterpret_cast<unsigned char *>(reinterpret_cast<SYSV uintptr_t (*)(uintptr_t, size_t, int)>(image + 0x2ba1b80)(heap, glow_data.size() + 64, 16)); if (!raw) return false;
    memcpy(raw, glow_data.data(), glow_data.size());
    if (!reinterpret_cast<SYSV bool (*)(uintptr_t, uint32_t, void *, int)>(f)(store, kPurple, raw, int(glow_data.size()))) return false;
    raw = nullptr; Say("maps to find: purple glow given to the game"); return true;
}
alignas(16) unsigned char find_fx[0x400]; int find_lit = -1; std::atomic<int> find_near{-1}, find_done{-1}; std::atomic<bool> find_busy{true}; std::atomic<uint64_t> find_told{0}; std::atomic<int> find_reset{0};
bool GlowOn() { return *reinterpret_cast<uint64_t *>(find_fx + 8) != 0; }
void GlowOff() {
    if (GlowOn()) { reinterpret_cast<SYSV void (*)(void *, int, int)>(image + 0x28517b0)(find_fx, 1, 0); reinterpret_cast<SYSV void (*)(void *)>(image + 0x2851810)(find_fx); }
    if (*reinterpret_cast<uint64_t *>(find_fx)) reinterpret_cast<SYSV void (*)(void *)>(image + 0x2851450)(find_fx);
    memset(find_fx, 0, sizeof find_fx); find_lit = -1;
}
bool GlowAt(const Map::Find &w, int32_t id) {
    static const unsigned char want[] = {0x55,0x48,0x89,0xe5,0x41,0x57,0x41,0x56,0x41,0x55,0x41,0x54,0x53,0x48,0x81,0xec,0x88,0x02,0x00,0x00}, end1[] = {0x48,0x8d,0x05,0x09,0xaa,0xa8,0x02,0x48,0x83,0xc0,0x10,0x48,0x89,0x07}, end2[] = {0x48,0x8b,0x7f,0x08}, end3[] = {0x55,0x48,0x89,0xe5};
    const uintptr_t mgr = Ptr(image + 0x5540370); if (!mgr || !Same(image + 0x1f786e0, want) || !Same(image + 0x2851450, end1) || !Same(image + 0x28517b0, end2) || !Same(image + 0x2851810, end3)) return false;
    GlowOff(); alignas(16) float at[8] = {w.x, w.y, w.z, 1, 0, 0, 0, 1}; alignas(16) static uint64_t none[8];
    reinterpret_cast<SYSV void (*)(void *, uint64_t, const int32_t *, const float *, const void *, int)>(image + 0x1f786e0)(find_fx, mgr, &id, at, none, 8); return GlowOn();
}
bool SetFlag(uint32_t id, int v) {
    static const unsigned char want[] = {0x41,0x89,0xd0,0x8b,0x4f,0x1c,0x31,0xd2,0x89,0xf0,0xf7,0xf1,0x41,0x89,0xc1,0x44}; const uintptr_t man = Ptr(image + 0x553b100);
    if (!man || !Same(image + 0x13cfcc0, want)) return false; reinterpret_cast<SYSV void (*)(uintptr_t, uint32_t, int)>(image + 0x13cfcc0)(man, id, v); return EventFlag(id) == v;
}
bool SaveNow() {                                                                     // the game's own "SaveRequest": it saves at its next chance, as after picking up an item
    static const unsigned char want[] = {0x55,0x48,0x89,0xe5,0x48,0x8d,0x05,0x1d,0x43,0x20,0x04,0x48,0x83,0x38,0x00}; unsigned char can = 0; const uintptr_t g = Ptr(image + 0x5556678);
    if (!Same(image + 0x1336da0, want) || !Ptr(image + 0x553b0c8) || !g || !Read(g + 0x1578, &can, 1) || !can) return false;
    reinterpret_cast<SYSV void (*)()>(image + 0x1336da0)(); return true;
}
bool HaveMap(const Map::Find *w, int n, const char *place) {
    for (int i = 0; i < n; ++i) if (!strcmp(w[i].place, place)) { if (EventFlag(w[i].flag) == 1) return true; for (int k = 0; k < w[i].boss_count; ++k) if (EventFlag(w[i].bosses[k]) == 1) return true; }
    return false;
}
void FindWork(uint32_t buttons) {                                                    // on the game's own thread, at every read of the controller
    int n = 0; const Map::Find *w = Map::Finds(&n); if (!n) return;
    static uint32_t before; const bool press = (buttons & ~before) & 0x4000; before = buttons;
    static uint64_t next, since, retry; static uintptr_t who; const uint64_t now = GetTickCount64(); if (!press && now < next) return; next = now + 100;
    const uintptr_t me = PlayerToken(); if (me != who) { who = me; since = now; retry = 0; find_near = -1; }
    BbMapLocation l; if (!me || now - since < 1500 || !Location(&l)) { find_near = -1; return; }
    if (const int r = find_reset.exchange(0)) for (int i = 0; i < n; ++i) if (r < 0 || r == i + 1) SetFlag(w[i].flag, 0);
    int best = -1; float least = 0;                                                  // the nearest one of this area that is still wanted
    for (int i = 0; i < n; ++i) { if (w[i].block != l.block || EventFlag(w[i].flag) != 0 || HaveMap(w, n, w[i].place)) continue;
        const float d = __builtin_hypotf(l.x - w[i].x, l.z - w[i].z) + 4 * __builtin_fabsf(l.y - w[i].y); if (best < 0 || d < least) best = i, least = d; }
    if (find_lit >= 0 && !GlowOn()) { GlowOff(); retry = 0; }                        // the game has unloaded it with the area
    if (find_lit >= 0 && find_lit != best) GlowOff();
    if (best >= 0 && find_lit < 0 && now >= retry && least < 90) {                   // the game only takes an effect that is near enough to be seen
        static int told = -1; AddGlow(); const bool purple = GlowAt(w[best], kPurple), lit = purple || GlowAt(w[best], kWhite); if (lit) find_lit = best;
        retry = now + 500; if (lit && told != best) { told = best; Say("maps to find: %s, glow %s, from %.0f m", w[best].name, purple ? "purple" : "plain", least); } }
    const float dx = best < 0 ? 99 : l.x - w[best].x, dy = best < 0 ? 99 : l.y - w[best].y, dz = best < 0 ? 99 : l.z - w[best].z;
    find_near = best >= 0 && dx * dx + dz * dz < 1.8f * 1.8f && dy < 1.5f && dy > -1.5f && !Map::Shown() && !find_busy ? best : -1;
    if (find_near >= 0 && press) {
        const bool noted = SetFlag(w[best].flag, 1); find_near = -1;
        if (noted) { const bool saved = SaveNow(); GlowOff(); find_done = best; find_told = now; Say("maps to find: %s found%s", w[best].name, saved ? "" : " (the game cannot save right now)"); }
        else Say("maps to find: %s could not be noted in the save", w[best].name);
    }
}
bool Hud() {
    int n = 0; const Map::Find *w = Map::Finds(&n); if (!n) return false;
    const uint64_t t = find_told; const float s = t ? (GetTickCount64() - t) / 1000.f : 99; const int near_ = find_busy ? -1 : find_near.load(), done = s < 5 && !find_busy ? find_done.load() : -1;
    return Map::Hud(near_ >= 0, done >= 0 ? w[done].name : nullptr, s);
}
