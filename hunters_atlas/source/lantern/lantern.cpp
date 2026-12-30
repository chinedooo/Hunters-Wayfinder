// SPDX-License-Identifier: GPL-2.0-or-later
// Hunter's Atlas for Lantern Engine: a ReShade add-on that puts MikeTat1988's map into the game.
//  - map.cpp runs the map itself; this file gives it what it asks for: where the hunter is, the open menu, story flags, input, a picture;
//  - it reads the game's memory and changes nothing in it, except for lamp travel and the maps to find, which use the game's own functions;
//  - the game's controller read is passed through the map, so the map's buttons do not reach the game while it is open.
// The readers follow runtime_map.c, runtime_atlas_state.c and runtime_atlas_release.h of Hunter's Atlas (GPL-2.0-or-later).
#include <windows.h>
#include <psapi.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include "reshade_api_device.hpp"   // from the include folder of ReShade 6.8.0
#include "../native/src/runtime_atlas_state.h"
#include "../native/src/runtime_map.h"
#include "../native/src/runtime_menu_sound.h"
#include "font.h"
#include "map.h"
#include "vkmin.h"
#include "zlib.h"
using namespace reshade::api;
#include "sysv.h"
#ifdef _MSC_VER
extern "C" int32_t PadReadFromGame(int32_t, void *);      // sysv.asm; goes on to PadReadHere
#endif

namespace {
HMODULE self;
std::string dir;                     // ...\hunters_atlas
FILE *log_file;
void Say(const char *f, ...) {
    if (!log_file) return;
    SYSTEMTIME t; GetLocalTime(&t); fprintf(log_file, "%02d:%02d:%02d ", t.wHour, t.wMinute, t.wSecond);
    va_list a; va_start(a, f); vfprintf(log_file, f, a); va_end(a); fputc('\n', log_file); fflush(log_file);
}

// ---- ReShade calls, by their place in its interfaces (ReShade is built with MSVC, this file with GCC: a returned handle comes back
//      through a hidden pointer there, so the C++ declarations cannot be called directly).
template <typename R, typename... A> R V(const void *o, unsigned at, A... a) {
    return reinterpret_cast<R (*)(const void *, A...)>((*reinterpret_cast<void *const *const *>(o))[at / 8])(o, a...);
}
uint64_t Native(const void *o) { return V<uint64_t>(o, 0x00); }
void *DeviceOf(const void *o) { return V<void *>(o, 0x18); }

// ---- the game, read only
uintptr_t image;
constexpr uint64_t kImages[] = {0x800000000, 0x400000}, kDataAt = 0x50dc000, kDataSize = 0x5f70f4;
bool Read(uintptr_t at, void *out, size_t n) {
    SIZE_T got = 0;
    return at > 0xffff && ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<void *>(at), out, n, &got) && got == n;
}
uintptr_t Ptr(uintptr_t at) { uintptr_t p = 0; return at && Read(at, &p, 8) ? p : 0; }
template <size_t N> bool Same(uintptr_t at, const unsigned char (&want)[N]) { unsigned char b[N]; return Read(at, b, N) && !memcmp(b, want, N); }
const unsigned char kBuild[] = {0x55,0x48,0x89,0xe5,0x41,0x57,0x41,0x56,0x41,0x55,0x41,0x54,0x53,0x48,0x83,0xec,0x38,0x89,0x55,0xd4,0x41,0x89,0xf7,0x48,0x89,0xfb,0x4c,0x8d,0x35,0x97,0x34,0xc6,0x03,0x49,0x8b,0x0e,0x48,0x85,0xc9,0x75,0x24};
const unsigned char kFlag[] = {0x53,0x49,0x89,0xd0,0x8b,0x4f,0x1c,0x31,0xd2,0x89,0xf0,0xf7,0xf1,0x41,0x89,0xc2,0x44,0x0f,0xaf,0xd1,0x48,0x8b,0x5f,0x38};
const unsigned char kMenu[] = {0x48,0x8b,0x05,0xd6,0x6f,0xdf,0x03,0x83,0x78,0x3c,0x00};
const unsigned char kFocus[] = {0x8b,0x8b,0xe8,0x0a,0,0,0x85,0xc9,0x79,0x06,0x8b,0x8b,0xe4,0x0a,0,0};
const unsigned char kRegion[] = {0x55,0x48,0x89,0xe5,0x41,0x57,0x41,0x56,0x41,0x54,0x53,0x48,0x83,0xec,0x40,0x4c,0x8b,0x25,0x9a,0xb4,0x42,0x03,0x49,0x8b,0x04,0x24,0x48,0x89,0x45,0xd8,0x8b,0x0d};
// The game's own "which menus are open" (at 0x176b7e0, just before kMenu): it starts with whether a window is open at all.
const unsigned char kWindow[] = {0x48,0x8b,0x05,0xf1,0x6f,0xdf,0x03,0xeb,0x02,0x31,0xc0,0x31,0xc9,0x48,0x85,0xc0,0x74,0x11,0x48,0x83,0xb8,0x88,0x0a,0x00,0x00,0x00};
// The game's own "is a cutscene playing", all of it but the last return.
const unsigned char kScene[] = {0x48,0x8d,0x05,0xe1,0x05,0x22,0x04,0x48,0x8b,0x00,0x48,0x85,0xc0,0x74,0x12,0x48,0x8b,0x40,0x08,0x48,0x85,0xc0,0x74,0x0c,0x8a,0x80,0x68,0x01,0x00,0x00,0x24,0x01,0xc3};
// The game's own functions for waking up at a lamp, as MikeTat1988's runtime_atlas_state.c knows them, and "is this enemy in a fight".
const unsigned char kWarp[] = {0x55,0x48,0x89,0xe5,0x48,0x63,0xc6,0x48,0x69,0xc8,0x89,0xb5,0xf8,0x14,0x48,0x89,0xca,0x48,0xc1,0xea,0x3f,0x48,0xc1,0xe9,0x2d,0x01,0xd1,0x48,0x69,0xd0,0xad,0x8b,0xdb,0x68,0x48,0x89,0xd6,0x48,0xc1,0xee,0x3f,0x48,0xc1,0xfa,0x2c,0x01,0xf2,0x48,0x63,0xd2,0x48,0x69,0xf2,0x67,0x66,0x66,0x66,0x48,0xc1,0xfe,0x22,0x89,0xf7,0xc1};
const unsigned char kSetReturn[] = {0x55,0x48,0x89,0xe5,0x41,0x57,0x41,0x56,0x53,0x48,0x83,0xec,0x28,0x89,0xfb,0x4c,0x8b,0x35,0xba,0x6a,0xe7,0x03,0x49,0x8b,0x06,0x48,0x89,0x45,0xe0,0x4c,0x8b,0x3d,0x44,0x95,0xfe,0x03,0x48,0x8d,0x05,0x05,0x3a,0xdb,0x03,0x48,0x89,0x45,0xc8,0xc7,0x45,0xd0,0xff,0xff,0xff,0xff,0x48,0xc7,0x45,0xd8,0x00,0x00,0x00,0x00,0x48,0x8d};
const unsigned char kUseReturn[] = {0x48,0x8b,0x05,0x91,0x95,0xfe,0x03,0x40,0x88,0xb8,0x24,0x15,0x00,0x00,0xc3};
const unsigned char kBattle[] = {0x48,0x8b,0x47,0x08,0x48,0x8b,0x80,0x60,0x05,0x00,0x00,0x83,0xb8,0xc4,0x00,0x00,0x00,0x03,0x0f,0x94,0xc0,0xc3,0x66,0x2e,0x0f,0x1f,0x84,0x00,0x00,0x00,0x00,0x00};
bool flags_ok, menu_ok, window_ok, scene_ok, travel_ok;
bool FindGame() {
    if (image) return true;
    uint64_t kImage = 0;                                       // Lantern puts the game at 0x800000000; the other is the address in its file
    for (uint64_t at : kImages) if (!kImage && Same(at + 0x18db3c0, kBuild)) kImage = at;
    if (!kImage) return false;
    flags_ok = Same(kImage + 0x13cfc00, kFlag);
    menu_ok = Same(kImage + 0x176b89b, kMenu) && Same(kImage + 0x1bdf835, kFocus);
    window_ok = menu_ok && Same(kImage + 0x176b878, kWindow);
    scene_ok = Same(kImage + 0x131fa70, kScene);
    travel_ok = menu_ok && window_ok && flags_ok && Same(kImage + 0x132e050, kWarp) && Same(kImage + 0x156d110, kSetReturn) && Same(kImage + 0x156d0e0, kUseReturn) && Same(kImage + 0x125baf0, kBattle);
    image = kImage;
    Say("game found at %llx: position yes, story flags %s, pause menu %s, other menus %s, cutscenes %s, lamp travel %s", static_cast<unsigned long long>(kImage), flags_ok ? "yes" : "NO", menu_ok ? "yes" : "NO", window_ok ? "yes" : "NO", scene_ok ? "yes" : "NO", travel_ok ? "yes" : "NO");
    return true;
}
int Location(BbMapLocation *out) {
    if (!out) return 0;
    memset(out, 0, sizeof *out);
    if (!image) return 0;
    const uintptr_t world = Ptr(image + 0x553e878), chr = world ? Ptr(world + 0x60) : 0, mods = chr ? Ptr(chr + 0x3b0) : 0, at = mods ? Ptr(mods + 0x68) : 0;
    float v[3], yaw; uint32_t block;
    if (!at || !Ptr(chr + 0x288) || !Read(at + 0x1e0, v, 12) || !Read(at + 0x1d4, &yaw, 4) || !Read(chr + 0x3f8, &block, 4)) return 0;
    if (chr != Ptr(world + 0x60) || at != Ptr(mods + 0x68)) return 0;
    const unsigned area = block >> 24;
    if (area < 21 || area > 36 || !std::isfinite(yaw)) return 0;
    for (float f : v) if (!std::isfinite(f) || std::fabs(f) > 20000) return 0;
    *out = {v[0], v[1], v[2], yaw, block, 1};
    return 1;
}
int MenuOpen() {
    if (!image || !menu_ok) return 0;
    const uintptr_t menu = Ptr(image + 0x5562878); uint32_t value = 0;
    if (!menu || !Read(menu + 0x54, &value, 4)) return 0;
    return value == 2;
}
// A shop, storage, level-up, a list of answers, a yes-or-no question: any window or question of the game, the pause menu included.
bool AnyMenu() {
    if (!image || !menu_ok) return false;
    const uintptr_t menu = Ptr(image + 0x5562878), main = window_ok ? Ptr(image + 0x5562870) : 0; uint32_t pause = 0, question = 0;
    return (main && Ptr(main + 0xa88)) || (menu && ((Read(menu + 0x54, &pause, 4) && pause) || (Read(menu + 0x78, &question, 4) && question)));
}
bool Cutscene() {
    const uintptr_t player = scene_ok ? Ptr(Ptr(image + 0x5540058) + 8) : 0; unsigned char state = 0;
    return player && Read(player + 0x168, &state, 1) && (state & 1);
}
bool Busy() { return AnyMenu() || Cutscene(); }          // neither View nor M opens the map now
uint32_t ConfirmButton() {
    static const unsigned char cross[] = {0x31,0xc0,0xc3,0x90,0x90,0x90}, circle[] = {0xb8,0x01,0,0,0,0xc3};
    if (!image) return 0;
    const uintptr_t at = image + 0x1fb8730;
    if (Same(at, cross) || Same(at, kRegion)) return 0x4000;
    return Same(at, circle) ? 0x2000 : 0;
}
int MenuState(BbMapMenu *out) {
    if (!out) return 0;
    *out = {0, 0, -1};
    if (!menu_ok || !ConfirmButton()) return 0;
    const uintptr_t menu = Ptr(image + 0x5562878), main = Ptr(image + 0x5562870), list = main ? Ptr(main + 0x80) : 0;
    uint32_t status = 0, shown = 0; int shape[6] = {};
    if (!menu || !list || Ptr(list) != image + 0x539c680 || !Read(menu + 0x54, &shown, 4) || !Read(list + 0x98, &status, 4) || !Read(list + 0xae0, shape, sizeof shape)) return 0;
    if (shape[0] != 24 || shape[3] != 6 || shape[4] != 4 || shape[1] < 0 || shape[1] >= 24 || shape[2] != -1) return 0;
    if (main != Ptr(image + 0x5562870) || list != Ptr(main + 0x80)) return 0;
    *out = {1, shown == 2 && status == 1, shape[1]};
    return 1;
}
int EventFlag(uint32_t id) {
    if (!image || !flags_ok || id > 99999999u) return -1;
    const uintptr_t man = Ptr(image + 0x553b100); uint32_t bits = 0;
    if (!man || !Read(man + 0x1c, &bits, 4) || bits != 1000) return -1;
    const uintptr_t head = Ptr(man + 0x38); uintptr_t node = head ? Ptr(head + 8) : 0, found = head;
    const uint32_t group = id / bits, bit = id % bits; bool stopped = false;
    for (int depth = 0; depth < 64; ++depth) {
        unsigned char nil = 1; uint32_t key = 0;
        if (!node || !Read(node + 0x19, &nil, 1)) return -1;
        if (nil) { stopped = true; break; }
        if (!Read(node + 0x20, &key, 4)) return -1;
        if (key < group) node = Ptr(node + 0x10); else { found = node; node = Ptr(node); }
    }
    uint32_t key = 0, kind = 0; uintptr_t data = 0;
    if (!stopped || found == head || !Read(found + 0x20, &key, 4) || key != group || !Read(found + 0x28, &kind, 4)) return -1;
    if (kind == 2) data = Ptr(found + 0x30);
    else if (kind == 1) {
        uint32_t stride = 0, index = 0; const uintptr_t pool = Ptr(man + 0x28);
        if (!pool || !Read(man + 0x20, &stride, 4) || stride < 125 || stride > 4096 || !Read(found + 0x30, &index, 4)) return -1;
        const uint64_t offset = uint64_t(stride) * index; if (offset > UINT32_MAX) return -1;
        data = pool + offset;
    } else return -1;
    unsigned char value = 0;
    if (!data || !Read(data + (bit >> 3), &value, 1) || man != Ptr(image + 0x553b100)) return -1;
    return (value & (0x80u >> (bit & 7))) ? 1 : 0;
}
uintptr_t PlayerToken() { const uintptr_t w = image ? Ptr(image + 0x553e878) : 0; return w ? Ptr(w + 0x60) : 0; }

// ---- lamp travel: the only thing here that asks the game to do something. It uses the game's own functions, as MikeTat1988's map does.
int Health(uintptr_t chr) { const uintptr_t mods = Ptr(chr + 0x3b0), data = mods ? Ptr(mods + 0x20) : 0; int hp = 0; return data && Read(data + 0xf8, &hp, 4) ? hp : 0; }
bool Where(uintptr_t chr, float *v) { const uintptr_t mods = Ptr(chr + 0x3b0), at = mods ? Ptr(mods + 0x68) : 0; return at && Read(at + 0x1e0, v, 12); }
bool BossFight() {              // a boss's health is on the screen
    const uintptr_t menu = Ptr(image + 0x5562878); struct { int id, target, rest[3]; } bar[3];
    return menu && Read(menu + 0x1658, bar, sizeof bar) && std::any_of(bar, bar + 3, [](const auto &b) { return b.id > 0 && b.target != -1; });
}
constexpr float kChase = 40;    // metres
// 1: an enemy nearby is fighting this hunter, 0: none is, -1: cannot be read. Enemies that fight something else, or stand far off, do not count.
// A lamp has a body of its own (model 9010), and hostile hunters strike at it when it is in their way: that still counts as fighting this hunter.
int Chased() {
    const uintptr_t world = Ptr(image + 0x553e878), me = world ? Ptr(world + 0x60) : 0, list = world ? Ptr(world + 0x28) : 0;
    uint32_t blocks = 0, mine = 0; float here[3];
    if (!me || !list || !Read(world + 0x20, &blocks, 4) || blocks > 256 || !Read(me + 8, &mine, 4) || !Where(me, here)) return -1;
    std::vector<uint64_t> found; std::vector<uint32_t> lamps, others;
    for (uint32_t b = 0; b < blocks; ++b) {
        const uintptr_t block = list + 0x160 * uintptr_t(b), at = Ptr(block + 0xc0); uint32_t count = 0;
        if (!at || !Read(block + 0xb8, &count, 4) || !count || count > 2048) continue;
        found.resize(size_t(count) * 7);
        if (!Read(at, found.data(), found.size() * 8)) continue;
        for (uint32_t i = 0; i < count; ++i) {
            const uintptr_t chr = found[size_t(i) * 7]; if (!chr || chr == me) continue;
            int32_t model = 0; uint32_t self = 0; if (Read(chr + 0x74, &model, 4) && model == 9010) { if (Read(chr + 8, &self, 4)) lamps.push_back(self); continue; }
            const uintptr_t kind = Ptr(chr), control = kind == image + 0x538ebc0 ? Ptr(chr + 0x3b8) : kind == image + 0x538f310 ? Ptr(chr + 0x3c8) : 0;   // a beast or the like, or a human
            const uintptr_t mind = control ? Ptr(control + 0xb0) : 0, think = mind ? Ptr(mind + 0x560) : 0, aim = think ? Ptr(think + 0x18) : 0; uint32_t state = 0, target = 0; float v[3];
            if (!aim || !Read(think + 0xc4, &state, 4) || state != 3 || !Read(aim + 0x50, &target, 4) || Health(chr) <= 0 || !Where(chr, v)) continue;
            if (std::hypot(v[0] - here[0], v[1] - here[1], v[2] - here[2]) >= kChase) continue;
            if (target == mine) return 1;
            others.push_back(target);
        }
    }
    for (uint32_t t : others) if (std::find(lamps.begin(), lamps.end(), t) != lamps.end()) return 1;
    return 0;
}
int Blocked() {                 // as runtime_atlas_travel_blocked in lamp_travel.h
    BbMapLocation l;
    if (!travel_ok || !Location(&l) || Health(PlayerToken()) <= 0) return 4;
    if (Busy()) return 3;
    if (BossFight()) return 1;
    const int chased = Chased();
    return chased > 0 ? 2 : chased < 0 ? 4 : 0;
}
bool LampLit(const BbAtlasTravelDestination &d) {
    if (d.on_count > 8 || d.off_count > 8 || (d.unlock_flag && EventFlag(d.unlock_flag) != 1)) return false;
    for (int i = 0; i < d.on_count; ++i) if (EventFlag(d.on[i]) != 1) return false;
    for (int i = 0; i < d.off_count; ++i) if (EventFlag(d.off[i]) != 0) return false;
    return d.return_point >= 2100000 && d.return_point < 3700000;
}
struct { BbAtlasTravelDestination to; uintptr_t player; uint64_t since; } trip;     // written before trip_state says 1, or by the one who found it at 1
std::atomic<int> trip_state{0};          // as runtime_atlas_travel_status
uint32_t TripBlock() { const uint32_t p = trip.to.return_point; return (p / 100000) << 24 | (p / 10000 % 10) << 16; }
int AskTravel(const BbAtlasTravelDestination *d) {
    const int s = trip_state;
    if (!d || s == 1 || s == 2 || Blocked() || !LampLit(*d)) return 0;
    trip.to = *d; trip.player = PlayerToken(); trip.since = GetTickCount64(); trip_state.store(1, std::memory_order_release);
    return 1;
}
void Depart() {                 // where the game reads its controller, on the game's own thread
    if (trip_state.load(std::memory_order_acquire) != 1) return;
    const int why = Blocked();
    if (why || PlayerToken() != trip.player || GetTickCount64() - trip.since > 3000 || !LampLit(trip.to)) { Say("travel to %d not started (%d)", trip.to.return_point, why); trip_state = -1; return; }
    Say("travelling to %d", trip.to.return_point);
    trip.since = GetTickCount64(); trip_state = 2;
    Game<void>(image + 0x156d110, trip.to.return_point);
    Game<void>(image + 0x156d0e0, 1);
    Game<void>(image + 0x132e050, 0, trip.to.return_point);
}
#include "finds.h"
int TripState() {
    if (trip_state == 2) {
        BbMapLocation l; const uint64_t t = GetTickCount64() - trip.since;
        if (t > 2000 && Location(&l) && PlayerToken() != trip.player && l.block >> 16 == TripBlock() >> 16) { trip_state = 3; Say("arrived"); }
        else if (t > 120000) { trip_state = -2; Say("no arrival seen"); }
    }
    return trip_state;
}

// ---- the game's own menu sounds, read from this copy of the game and decoded with Lantern's ATRAC9 decoder. Set up further down.
enum Sound { MOVE, OPEN, BACK, SOUNDS };
void Play(Sound s);
std::atomic<uint64_t> opened_at{0};      // when the map last asked for its opening sound

std::atomic<bool> ready{false};
// The map is used by one thread at a time. A button press meant for the Map tile must not move the game's own menu too, so with the
// map closed the controller read waits for its turn here, a few milliseconds at most. With the map open there is nothing to wait for,
// and drawing can take most of a frame: readings are kept, and worked off before the next picture. See Route.
SRWLOCK turn = SRWLOCK_INIT;
struct Turn { Turn() { AcquireSRWLockExclusive(&turn); } ~Turn() { ReleaseSRWLockExclusive(&turn); } };
bool TurnSoon() {
    LARGE_INTEGER hz, a, b; QueryPerformanceFrequency(&hz); QueryPerformanceCounter(&a);
    while (!TryAcquireSRWLockExclusive(&turn)) { QueryPerformanceCounter(&b); if ((b.QuadPart - a.QuadPart) * 1000 > 6 * hz.QuadPart) return false; SwitchToThread(); }
    return true;
}
bool Captures() { return ready.load(std::memory_order_acquire) && Map::Open(); }
struct Reading { uint32_t buttons; uint8_t axis[6]; bool toggle; };        // axis: both sticks, then LT and RT
struct { SRWLOCK lock = SRWLOCK_INIT; Reading list[64]; unsigned count; } kept;
// Leaving a reading out must not lose a short press, or the moment the sticks are let go: only one like the last takes its place.
void Keep(Reading r) {
    const auto still = [](const Reading &x) { return std::all_of(x.axis, x.axis + 4, [](uint8_t v) { return v >= 105 && v <= 151; }); };
    AcquireSRWLockExclusive(&kept.lock);
    if (kept.count) { const Reading &last = kept.list[kept.count - 1]; if (kept.count == 64 || (last.buttons == r.buttons && still(last) == still(r) && !r.toggle)) { r.toggle |= last.toggle; --kept.count; } }
    kept.list[kept.count++] = r; ReleaseSRWLockExclusive(&kept.lock);
}
void WorkOff(bool drop) {       // with the turn held
    Reading list[64]; AcquireSRWLockExclusive(&kept.lock); const unsigned n = kept.count; std::copy_n(kept.list, n, list); kept.count = 0; ReleaseSRWLockExclusive(&kept.lock);
    if (!drop) for (unsigned i = 0; i < n; ++i) Map::Pad(list[i].buttons, list[i].axis, list[i].toggle);
}

// ---- what is used of Lantern itself, looked up by name in bb-probe.exe's symbol table
int (*overlay_open)();                                                       // whether Lantern's own menu is open
void *(*at9_new)(); int (*at9_init)(void *, unsigned char *); int (*at9_info)(void *, int *); int (*at9_decode)(void *, const unsigned char *, short *, int *); void (*at9_free)(void *);
void FindInLantern() {
    struct { const char *name; void **to; } want[] = {{"bbgpu_overlay_captures_input", reinterpret_cast<void **>(&overlay_open)},
        {"Atrac9GetHandle", reinterpret_cast<void **>(&at9_new)}, {"Atrac9InitDecoder", reinterpret_cast<void **>(&at9_init)}, {"Atrac9GetCodecInfo", reinterpret_cast<void **>(&at9_info)},
        {"Atrac9Decode", reinterpret_cast<void **>(&at9_decode)}, {"Atrac9ReleaseHandle", reinterpret_cast<void **>(&at9_free)}};
    char path[MAX_PATH]; GetModuleFileNameA(nullptr, path, MAX_PATH);
    FILE *f = fopen(path, "rb"); if (!f) return;
    unsigned char h[0x1000]; const size_t n = fread(h, 1, sizeof h, f);
    const uint32_t pe = n == sizeof h ? *reinterpret_cast<uint32_t *>(h + 0x3c) : 0;
    if (pe && pe < 0x800) {
        const uint16_t sections = *reinterpret_cast<uint16_t *>(h + pe + 6), opt = *reinterpret_cast<uint16_t *>(h + pe + 20);
        const uint32_t table = *reinterpret_cast<uint32_t *>(h + pe + 12), count = *reinterpret_cast<uint32_t *>(h + pe + 16);
        if (table && count && count < 4000000 && !_fseeki64(f, table, SEEK_SET)) {
            std::string sym(size_t(count) * 18, 0), text(16 << 20, 0);
            if (fread(sym.data(), 18, count, f) == count) {
                const size_t len = fread(text.data(), 1, text.size() - 1, f);
                for (uint32_t i = 0; i < count; ++i) {
                    const unsigned char *s = reinterpret_cast<unsigned char *>(sym.data()) + 18 * size_t(i);
                    uint32_t zero, at, value; memcpy(&zero, s, 4); memcpy(&at, s + 4, 4); int16_t section; memcpy(&section, s + 12, 2); memcpy(&value, s + 8, 4);
                    char near_name[9] = {}; if (zero) memcpy(near_name, s, 8);
                    const char *name = zero ? near_name : at < len ? text.c_str() + at : "";
                    if (section > 0 && section <= sections) for (auto &w : want) if (!*w.to && !strcmp(name, w.name)) {
                        const uint32_t va = *reinterpret_cast<uint32_t *>(h + pe + 24 + opt + 40 * (section - 1) + 12);
                        *w.to = reinterpret_cast<void *>(reinterpret_cast<uintptr_t>(GetModuleHandleA(nullptr)) + va + value);
                    }
                    i += s[17];
                }
            }
        }
    }
    fclose(f);
    Say("Lantern's menu check: %s", overlay_open ? "found" : "not found (close the map before opening Lantern's menu)");
}
bool OverlayOpen() { return overlay_open && overlay_open(); }

// ---- controller
struct PadData { uint32_t buttons; uint8_t axis[4], trigger[2], pad[2]; float motion[10]; uint8_t touches, tpad[3]; uint32_t held; uint8_t touch[16]; uint8_t connected; };
constexpr uint32_t kTouch = 0x100000;
constexpr uint64_t kHoldMs = 350;
constexpr int kVolume = 100;                 // per cent of the game's own menu sounds; config\sound.ini can change it
uintptr_t pad_read;                          // Lantern's scePadReadState
std::atomic<bool> view_down{false};          // the controller's View (Back) button, from SDL's events
struct { uint32_t buttons; unsigned triggers; } release;
struct { bool was, waiting, passing; uint64_t since; } view;

// Tap View: opens or closes the map. Hold View: what the game gets from it (Gestures). In menus View is left alone.
bool ViewTap(PadData *p, bool open) {
    const bool down = view_down.load(std::memory_order_acquire), rising = down && !view.was; bool tap = false;
    view.was = down;
    if (rising) {
        BbMapLocation l;
        view.passing = !open && (Busy() || !Location(&l));
        view.waiting = !view.passing && !open;
        view.since = GetTickCount64();
        if (open) { tap = true; view.waiting = false; }
    } else if (!down && view.waiting) { view.waiting = false; tap = true; }
    else if (down && view.waiting && GetTickCount64() - view.since >= kHoldMs) { view.waiting = false; view.passing = true; }
    if (down && !view.passing) { p->buttons &= ~kTouch; p->touches = 0; }
    return tap;
}
void Route(PadData *p) {
    if (OverlayOpen()) { view = {}; view.was = view_down; view.passing = true; return; }
    static uint32_t passed;
    const bool before = Captures(), tap = ViewTap(p, before);
    const uint32_t raw = p->buttons; uint32_t out = 0;
    const Reading now{raw, {p->axis[0], p->axis[1], p->axis[2], p->axis[3], p->trigger[0], p->trigger[1]}, tap};
    if (before) Keep(now);
    else if (TurnSoon()) { WorkOff(false); out = Map::Pad(raw, now.axis, tap); ReleaseSRWLockExclusive(&turn); }
    else { Keep(now); out = raw & passed; }       // no new press for the game yet
    passed = out;
    if (before || Captures()) {
        release.buttons |= raw;
        for (int i = 0; i < 2; ++i) if (p->trigger[i] > 32) release.triggers |= 1u << i;
        p->buttons = 0; memset(p->axis, 128, 4); memset(p->trigger, 0, 2); p->touches = 0;
        return;
    }
    // A button or trigger that was held when the map closed reaches the game only after it has been let go. The sticks work at once,
    // so a hunter whose stick is already held walks on.
    release.buttons &= raw;
    p->buttons = out & ~release.buttons;
    for (int i = 0; i < 2; ++i) if (release.triggers & (1u << i)) { if (p->trigger[i] > 32) p->trigger[i] = 0; else release.triggers &= ~(1u << i); }
}
int32_t PadReadBoth(int32_t handle, PadData *p) {
    const int32_t r = Game<int32_t>(pad_read, handle, p);
    if (!r && p && ready.load(std::memory_order_acquire)) { Route(p); Depart(); FindWork(p->buttons); }
    return r;
}
#ifdef _MSC_VER
void *const kPadRead = reinterpret_cast<void *>(PadReadFromGame);
#else
__attribute__((sysv_abi)) int32_t PadReadFromGame(int32_t handle, PadData *p) { return PadReadBoth(handle, p); }
void *const kPadRead = reinterpret_cast<void *>(PadReadFromGame);
#endif
// Lantern's scePadReadState, from its export table; then the game's own pointer to it is redirected.
bool HookPad() {
    const uintptr_t exe = reinterpret_cast<uintptr_t>(GetModuleHandleA(nullptr));
    if (!pad_read) {
        const auto *nt = reinterpret_cast<IMAGE_NT_HEADERS *>(exe + reinterpret_cast<IMAGE_DOS_HEADER *>(exe)->e_lfanew);
        const auto *s = IMAGE_FIRST_SECTION(nt); uintptr_t name = 0;
        const auto scan = [&](const void *what, size_t n, size_t step, auto hit) {
            for (int i = 0; i < nt->FileHeader.NumberOfSections; ++i) {
                if (s[i].Characteristics & (IMAGE_SCN_MEM_EXECUTE | IMAGE_SCN_MEM_DISCARDABLE)) continue;
                const uintptr_t a = exe + s[i].VirtualAddress, size = s[i].Misc.VirtualSize;
                if (size > (64u << 20)) continue;
                for (uintptr_t p = a; p + 32 <= a + size; p += step) if (!memcmp(reinterpret_cast<void *>(p), what, n) && hit(p)) return;
            }
        };
        scan("YndgXqQVV7c", 12, 1, [&](uintptr_t p) { name = p; return true; });
        if (name) scan(&name, 8, 8, [&](uintptr_t p) {
            const uintptr_t f = *reinterpret_cast<uintptr_t *>(p + 16), label = *reinterpret_cast<uintptr_t *>(p + 8);
            char text[16]; if (!Read(label, text, 16) || memcmp(text, "scePadReadState", 16)) return false;
            pad_read = f; return true; });
        if (!pad_read) { Say("controller: Lantern's pad function was not found"); return true; }
    }
    int count = 0;
    for (uintptr_t page = image + kDataAt; page < image + kDataAt + kDataSize; page += 0x1000) {
        uint64_t words[512]; if (!Read(page, words, sizeof words)) continue;
        for (int i = 0; i < 512; ++i) if (words[i] == pad_read) {
            void **slot = reinterpret_cast<void **>(page + 8 * i); DWORD old;
            if (!VirtualProtect(slot, 8, PAGE_READWRITE, &old)) continue;
            InterlockedExchangePointer(slot, kPadRead); VirtualProtect(slot, 8, old, &old); ++count;
        }
    }
    if (count) Say("controller: connected (%d)", count);
    return count > 0;
}

// ---- keyboard and mouse: Lantern's calls into SDL3 pass through here
struct SdlEvent { uint32_t type, reserved; uint64_t time; uint32_t id; uint8_t rest[108]; };          // 128 bytes
enum : uint32_t { FOCUS_ON = 0x20e, FOCUS_OFF = 0x20f, KEY_DOWN = 0x300, KEY_UP, TEXT = 0x303, MOTION = 0x400, MOUSE_DOWN, MOUSE_UP, WHEEL,
                  PAD_AXIS = 0x650, PAD_DOWN, PAD_UP, PAD_ADDED, PAD_REMOVED };
constexpr uint32_t kKeyInsert = 0x40000049, kKeyF11 = 0x40000044;
bool (*sdl_poll)(SdlEvent *);
bool (*sdl_relative)(void *, bool);
bool (*sdl_hide)();
template <typename F> F Sdl(const char *n) { static const HMODULE m = GetModuleHandleA("SDL3.dll"); return m ? reinterpret_cast<F>(GetProcAddress(m, n)) : nullptr; }
template <typename T> T At(const SdlEvent &e, size_t o) { T v; memcpy(&v, reinterpret_cast<const char *>(&e) + o, sizeof v); return v; }

struct { SRWLOCK lock = SRWLOCK_INIT; SdlEvent event; bool waiting = false; } late;
void HandLate() {
    SdlEvent e; AcquireSRWLockExclusive(&late.lock); const bool any = late.waiting; e = late.event; late.waiting = false; ReleaseSRWLockExclusive(&late.lock);
    if (any) { Turn t; Map::Event(&e); }
}
// True: the event was the map's, and Lantern does not get it. Releases always go to Lantern too, so nothing stays pressed there.
bool Taken(const SdlEvent &e) {
    const bool window = e.type == FOCUS_ON || e.type == FOCUS_OFF, keys = e.type == KEY_DOWN || e.type == KEY_UP || e.type == TEXT;
    if (OverlayOpen() || !(window || keys || (e.type >= MOTION && e.type <= WHEEL) || (e.type >= PAD_AXIS && e.type <= PAD_REMOVED))) return false;
    const uint32_t key = At<uint32_t>(e, 28);          // of a KEY_DOWN
    if (e.type == KEY_DOWN && key == kKeyInsert && Captures()) { Turn t; Map::Frame(true); return false; }
    // A stick sends hundreds of these a second, and the thread that waits here is the one that reads the controller for everyone. All
    // the map takes from them is which button pictures to show, so they never wait: the last one is handed over with the next frame.
    if (e.type == PAD_AXIS || e.type == PAD_DOWN || e.type == PAD_UP) {
        if (e.type == PAD_DOWN || (e.type == PAD_AXIS && std::abs(int(At<int16_t>(e, 24))) > 6000)) { AcquireSRWLockExclusive(&late.lock); late.event = e; late.waiting = true; ReleaseSRWLockExclusive(&late.lock); }
        return false;
    }
    bool used; { Turn t; if (e.type == FOCUS_OFF || e.type == PAD_REMOVED) WorkOff(true); used = Map::Event(&e); }
    const bool open = Captures();
    switch (e.type) {
    case KEY_DOWN: return used || (open && key != kKeyF11);
    case MOUSE_DOWN: return used || open;
    case TEXT: case MOTION: case WHEEL: return open;
    }
    return false;
}
struct { bool freed, relative; bool hide; void *window; } mouse;
void Cursor() {       // on the window's own thread
    static const auto windows = Sdl<void **(*)(int *)>("SDL_GetWindows"); static const auto drop = Sdl<void (*)(void *)>("SDL_free");
    static const auto is_relative = Sdl<bool (*)(void *)>("SDL_GetWindowRelativeMouseMode"); static const auto show = Sdl<bool (*)()>("SDL_ShowCursor");
    const bool want = Captures() && Map::WantsMouse();
    if (want == mouse.freed || !windows || !drop || !is_relative || !show) return;
    if (want) {
        int n = 0; void **w = windows(&n); mouse.window = w && n ? w[0] : nullptr; if (w) drop(w);
        if (!mouse.window) return;
        mouse.relative = is_relative(mouse.window); mouse.hide = false;
        if (mouse.relative) sdl_relative(mouse.window, false);
        show(); mouse.freed = true;
    } else {
        mouse.freed = false;
        if (mouse.relative) sdl_relative(mouse.window, true);
        if (mouse.relative || mouse.hide) sdl_hide();
    }
}
bool Poll(SdlEvent *e) {
    for (;;) {
        const bool got = sdl_poll(e);
        if (!ready.load(std::memory_order_acquire)) return got;
        const bool taken = got && e && Taken(*e);
        Cursor();
        if (!taken) return got;
    }
}
bool Relative(void *w, bool on) { if (mouse.freed && w == mouse.window) { mouse.relative = on; return true; } return sdl_relative(w, on); }
bool Hide() { if (mouse.freed) { mouse.hide = true; return true; } return sdl_hide(); }
bool Watch(void *, SdlEvent *e) {      // called while SDL updates the controller, before anyone can read the new state
    if ((e->type == PAD_DOWN || e->type == PAD_UP) && At<uint8_t>(*e, 20) == 4) view_down.store(e->type == PAD_DOWN, std::memory_order_release);
    if (e->type == PAD_REMOVED) view_down.store(false, std::memory_order_release);
    return true;
}
bool HookSdl() {
    const uintptr_t exe = reinterpret_cast<uintptr_t>(GetModuleHandleA(nullptr));
    const auto *nt = reinterpret_cast<IMAGE_NT_HEADERS *>(exe + reinterpret_cast<IMAGE_DOS_HEADER *>(exe)->e_lfanew);
    struct { const char *name; void *mine; void **real; void **slot; } want[] = {
        {"SDL_PollEvent", reinterpret_cast<void *>(Poll), reinterpret_cast<void **>(&sdl_poll), nullptr},
        {"SDL_SetWindowRelativeMouseMode", reinterpret_cast<void *>(Relative), reinterpret_cast<void **>(&sdl_relative), nullptr},
        {"SDL_HideCursor", reinterpret_cast<void *>(Hide), reinterpret_cast<void **>(&sdl_hide), nullptr}};
    for (auto *d = reinterpret_cast<IMAGE_IMPORT_DESCRIPTOR *>(exe + nt->OptionalHeader.DataDirectory[1].VirtualAddress); d->Name; ++d) {
        if (_stricmp(reinterpret_cast<char *>(exe + d->Name), "SDL3.dll") || !d->OriginalFirstThunk) continue;
        auto *n = reinterpret_cast<uint64_t *>(exe + d->OriginalFirstThunk); auto **f = reinterpret_cast<void **>(exe + d->FirstThunk);
        for (; *n; ++n, ++f) if (!(*n >> 63)) for (auto &w : want) if (!strcmp(reinterpret_cast<char *>(exe + *n + 2), w.name)) w.slot = f;
    }
    if (!want[0].slot) { Say("keyboard and mouse: Lantern's event loop was not found; not connected"); return false; }
    for (auto &w : want) { *w.real = w.slot ? *w.slot : reinterpret_cast<void *>(GetProcAddress(GetModuleHandleA("SDL3.dll"), w.name)); if (!*w.real) return false; }
    for (auto &w : want) { DWORD old; if (!w.slot) continue; if (VirtualProtect(w.slot, 8, PAGE_READWRITE, &old)) { InterlockedExchangePointer(w.slot, w.mine); VirtualProtect(w.slot, 8, old, &old); } }
    if (const auto add = Sdl<bool (*)(bool (*)(void *, SdlEvent *), void *)>("SDL_AddEventWatch")) add(Watch, nullptr);
    Say("keyboard and mouse: connected");
    return true;
}

// ---- sounds, second part: loading and playing
// What the game's own pause menu plays for moving, OK and back, and how loud it plays it (measured in the game).
struct { const char *name; float gain; std::vector<short> pcm; void *stream; } sounds[SOUNDS] = {{"CURSOL_SELECT", .13f, {}, nullptr}, {"menu_open", .207f, {}, nullptr}, {"menu_close", .30f, {}, nullptr}};
std::atomic<bool> sounds_ready{false};
struct AudioSpec { uint32_t format; int channels, rate; };
void Play(Sound which) {
    if (!sounds_ready.load(std::memory_order_acquire)) return;
    static const auto clear = Sdl<bool (*)(void *)>("SDL_ClearAudioStream"); static const auto put = Sdl<bool (*)(void *, const void *, int)>("SDL_PutAudioStreamData");
    auto &s = sounds[which]; clear(s.stream); put(s.stream, s.pcm.data(), int(s.pcm.size() * 2));
}
// The bank is an FSB5 file: a header for each sound, their names, then the data. Anything unexpected in it means no sound.
bool Decode(const std::vector<unsigned char> &b, const char *name, std::vector<short> *out) {
    const auto u32 = [&](size_t at) { uint32_t v = 0; if (at + 4 <= b.size()) memcpy(&v, &b[at], 4); return v; };
    const size_t count = u32(8), names = 60 + size_t(u32(12)), data = names + u32(16), end = data + u32(20);
    if (b.size() < 60 || memcmp(b.data(), "FSB5", 4) || u32(4) != 1 || u32(24) != 13 || count > 4096 || end > b.size() || data < names + 4 * count) return false;
    for (size_t i = 0, pos = 60; i < count; ++i) {
        if (pos + 8 > names) return false;
        const uint64_t mode = u32(pos) | uint64_t(u32(pos + 4)) << 32; unsigned char config[4] = {}; size_t next = pos + 8;
        for (bool more = mode & 1; more;) {
            if (next + 4 > names) return false;
            const uint32_t f = u32(next), kind = f >> 25, size = (f >> 1) & 0xffffff; more = f & 1;
            if (next + 4 + size > names) return false;
            if (kind == 9 && size == 8) memcpy(config, &b[next + 8], 4);
            next += 4 + size;
        }
        pos = next;
        const size_t label = names + u32(names + 4 * i), length = strlen(name) + 1;
        if (label + length > data || memcmp(&b[label], name, length)) continue;
        const size_t frames = (mode >> 34) & 0x3fffffff; size_t at = data + (((mode >> 7) & 0x7ffffff) << 5);
        if (config[0] != 0xfe || ((mode >> 5) & 3) || ((mode >> 1) & 15) != 9 || !frames || frames > 96000) return false;       // one channel at 48000 Hz
        void *d = at9_new(); if (!d) return false;
        int info[32] = {}; bool ok = !at9_init(d, config) && !at9_info(d, info) && info[0] == 1 && info[2] == 48000 && info[5] > 0 && info[5] <= 256 && info[3] > 0 && info[3] <= 4096 && info[4] > 0;
        out->clear(); size_t skipped = 0;
        for (int frame = 1; ok && out->size() < frames; ++frame) {        // info: 3 = bytes in a group of frames, 4 = frames in a group; a group can end in padding
            unsigned char in[4096] = {}; short pcm[2048] = {}; int used = 0;
            const size_t from = at + skipped;
            if (from >= end) { ok = false; break; }
            memcpy(in, &b[from], std::min(sizeof in, end - from));
            ok = !at9_decode(d, in, pcm, &used) && used > 0 && used <= 4096;
            if (ok) { out->insert(out->end(), pcm, pcm + info[5]); skipped += used; if (frame % info[4] == 0) { at += info[3]; skipped = 0; } }
        }
        at9_free(d); if (ok) out->resize(frames);
        return ok;
    }
    return false;
}
DWORD WINAPI LoadSounds(void *) {
    const std::string folder = dir.substr(0, dir.find_last_of('\\')) + "\\game\\dvdroot_ps4\\sound\\"; std::string bank = folder + "sprj_main_eng.fsb";
    if (GetFileAttributesA(bank.c_str()) == INVALID_FILE_ATTRIBUTES) {        // every language's bank has the same menu sounds
        WIN32_FIND_DATAA f; const HANDLE h = FindFirstFileA((folder + "sprj_main_*.fsb").c_str(), &f);
        if (h == INVALID_HANDLE_VALUE) { Say("sounds: the game's sound bank was not found; no sounds"); return 0; }
        bank = folder + f.cFileName; FindClose(h);
    }
    std::vector<unsigned char> b;
    if (FILE *f = fopen(bank.c_str(), "rb")) { fseek(f, 0, SEEK_END); const long n = ftell(f); rewind(f); if (n > 60 && n < (64 << 20)) { b.resize(n); if (fread(b.data(), 1, n, f) != size_t(n)) b.clear(); } fclose(f); }
    int volume = kVolume;
    if (FILE *f = fopen((dir + "\\config\\sound.ini").c_str(), "r")) { char line[128]; int v; while (fgets(line, sizeof line, f)) if (sscanf(line, " volume = %d", &v) == 1) volume = std::clamp(v, 0, 400); fclose(f); }
    if (!volume) { Say("sounds: off (volume=0 in config\\sound.ini)"); return 0; }
    const auto open = Sdl<void *(*)(uint32_t, const AudioSpec *, void *, void *)>("SDL_OpenAudioDeviceStream"); const auto gain = Sdl<bool (*)(void *, float)>("SDL_SetAudioStreamGain");
    const auto resume = Sdl<bool (*)(void *)>("SDL_ResumeAudioStreamDevice"); const AudioSpec spec{0x8010, 1, 48000};                // 16-bit
    if (!open || !gain || !resume || !Sdl<void *>("SDL_ClearAudioStream") || !Sdl<void *>("SDL_PutAudioStreamData")) { Say("sounds: SDL's audio calls were not found; no sounds"); return 0; }
    for (auto &s : sounds) {
        if (!Decode(b, s.name, &s.pcm)) { Say("sounds: %s could not be read; no sounds", s.name); return 0; }
        s.stream = open(0xffffffff /* the usual output */, &spec, nullptr, nullptr);
        if (!s.stream || !gain(s.stream, s.gain * volume / 100.f) || !resume(s.stream)) { Say("sounds: no audio output; no sounds"); return 0; }
    }
    sounds_ready.store(true, std::memory_order_release); Say("sounds: ready, volume %d", volume);
    return 0;
}
// Once the game itself is playing sound. Opening with M and closing are silent in the map, so those two are added here.
void Sounds(bool open, bool overlay) {
    static bool asked, was; static unsigned frame;
    if (!asked && ++frame > 300 && frame % 30 == 0) {
        const auto init = Sdl<uint32_t (*)(uint32_t)>("SDL_WasInit");
        if (!at9_new || !at9_init || !at9_info || !at9_decode || !at9_free || !init) { asked = true; Say("sounds: Lantern's decoder was not found; no sounds"); }
        else if (init(0x10)) { asked = true; if (const HANDLE h = CreateThread(nullptr, 0, LoadSounds, nullptr, 0, nullptr)) CloseHandle(h); }
    }
    if (open != was && !overlay) { if (!open) Play(BACK); else if (GetTickCount64() - opened_at > 250) Play(OPEN); }
    was = open;
}

// ---- drawing: the map goes into its own picture, which HuntersAtlas.fx puts over the frame (so HDR is handled there)
#define X(r, n, a) PFN_##n n;
VK_FUNCS(X)
#undef X
VkH device, queue, instance; void *rs_device, *runtime;
VkN pool, fences[3]; VkH buffers[3]; unsigned slot;
resource picture; resource_view target, sampled; uint32_t width, height;
enum { NOT_YET, RUNNING, FAILED } state;

// MikeTat1988's download keeps these two in a folder called reference.
std::string Data(const char *what) { const std::string in = dir + "\\reference\\" + what; return GetFileAttributesA(in.c_str()) != INVALID_FILE_ATTRIBUTES ? in : dir + "\\" + what; }
bool Vulkan(void *rs_queue) {
    const HMODULE vk = GetModuleHandleA("vulkan-1.dll"); if (!vk) return false;
#define X(r, n, a) if (!(n = reinterpret_cast<PFN_##n>(GetProcAddress(vk, #n)))) { Say("Vulkan: no " #n); return false; }
    VK_FUNCS(X)
#undef X
    rs_device = DeviceOf(rs_queue); device = reinterpret_cast<VkH>(Native(rs_device)); queue = reinterpret_cast<VkH>(Native(rs_queue));
    uint32_t vendor = 0, id = 0;
    V<bool>(rs_device, 0x140, device_properties::vendor_id, static_cast<void *>(&vendor)); V<bool>(rs_device, 0x140, device_properties::device_id, static_cast<void *>(&id));
    // The map needs an instance only to look functions up and to ask for the card's memory types: one of its own serves for that.
    const VkAppInfo app{0, nullptr, "Hunter's Atlas", 1, "Hunter's Atlas", 1, (1u << 22) | (3u << 12)}; const VkInstCI ci{1, nullptr, 0, &app, 0, nullptr, 0, nullptr};
    if (vkCreateInstance(&ci, nullptr, &instance)) { Say("Vulkan: no instance"); return false; }
    VkH cards[16]; uint32_t n = 16, family = ~0u; VkH card = nullptr;
    if (vkEnumeratePhysicalDevices(instance, &n, cards) < 0) return false;
    for (uint32_t i = 0; i < n && !card; ++i) { uint32_t p[512]; vkGetPhysicalDeviceProperties(cards[i], p); if (p[2] == vendor && p[3] == id) card = cards[i]; }
    if (!card) { Say("Vulkan: the game's graphics card (%04x:%04x) was not found", vendor, id); return false; }
    VkQFam q[16]; n = 16; vkGetPhysicalDeviceQueueFamilyProperties(card, &n, q);
    for (uint32_t i = 0; i < n; ++i) if (q[i].flags & 1) { family = i; break; }        // Lantern takes the first graphics family too
    VkH check = nullptr; if (family != ~0u) vkGetDeviceQueue(device, family, 0, &check);
    if (check != queue) { Say("Vulkan: the picture is not shown from the graphics queue"); return false; }
    const VkPoolCI pc{39, nullptr, 2, family}; const VkFenceCI fc{8, nullptr, 1};
    if (vkCreateCommandPool(device, &pc, nullptr, &pool)) return false;
    const VkCbAI ai{40, nullptr, pool, 0, 3}; if (vkAllocateCommandBuffers(device, &ai, buffers)) return false;
    for (VkN &f : fences) if (vkCreateFence(device, &fc, nullptr, &f)) return false;

    const Map::Card use{instance, card, device, queue, family, app.api, 37 /* R8G8B8A8_UNORM */, 3};
    const auto font = GameFont::Read(dir.substr(0, dir.find_last_of('\\')) + "\\game\\dvdroot_ps4\\menu"); if (font.empty()) Say("the game's title font was not found; using a plain one");
    if (!Map::Start(use, font, (Data("art") + "\\fallback.ttf").c_str())) { Say("the map did not start"); return false; }
    return true;
}
void FreePicture() {
    if (!picture.handle || !rs_device) return;
    vkDeviceWaitIdle(device);
    if (runtime) V<void>(runtime, 0x170, "HUNTERS_ATLAS", resource_view{0}, resource_view{0});
    V<void>(rs_device, 0x60, target); V<void>(rs_device, 0x60, sampled); V<void>(rs_device, 0x48, picture);
    picture = {0}; target = sampled = {0}; width = height = 0;
}
bool Picture() {
    uint32_t w = 0, h = 0; V<void>(runtime, 0x58, &w, &h);
    if (picture.handle && w == width && h == height) return true;
    FreePicture(); if (!w || !h) return false;
    const resource_desc d(w, h, 1, 1, format::r8g8b8a8_unorm, 1, memory_heap::default_, resource_usage::render_target | resource_usage::shader_resource);
    const resource_view_desc v(format::r8g8b8a8_unorm);
    if (!V<bool>(rs_device, 0x40, &d, static_cast<const void *>(nullptr), resource_usage::shader_resource, &picture, static_cast<void **>(nullptr))) { Say("no picture for the map"); return false; }
    if (!V<bool>(rs_device, 0x58, picture, resource_usage::render_target, &v, &target) || !V<bool>(rs_device, 0x58, picture, resource_usage::shader_resource, &v, &sampled)) { Say("no view of the map's picture"); return false; }
    V<void>(runtime, 0x170, "HUNTERS_ATLAS", sampled, sampled);
    width = w; height = h; Say("picture %ux%u", w, h);
    return true;
}
bool Draw() {
    if (!Picture()) return false;
    slot = (slot + 1) % 3; VkH cb = buffers[slot];
    if (vkWaitForFences(device, 1, &fences[slot], 1, 1000000000ull)) return false;
    const VkCbBI bi{42, nullptr, 1, nullptr}; if (vkBeginCommandBuffer(cb, &bi)) return false;
    VkImgBar b{45, nullptr, 0x20, 0x180, 0, 2, ~0u, ~0u, picture.handle, {1, 0, 1, 0, 1}};
    vkCmdPipelineBarrier(cb, 0x80 | 0x400, 0x400, 0, 0, nullptr, 0, nullptr, 1, &b);
    const VkRAtt a{1000044001, nullptr, target.handle, 2, 0, 0, 0, 1 /* clear */, 0, {0, 0, 0, 0}};
    const VkRInfo ri{1000044000, nullptr, 0, 0, 0, width, height, 1, 0, 1, &a, nullptr, nullptr};
    vkCmdBeginRendering(cb, &ri); { Turn t; WorkOff(false); Map::Draw(cb, width, height); } vkCmdEndRendering(cb);
    b.sa = 0x100; b.da = 0x20; b.ol = 2; b.nl = 5; vkCmdPipelineBarrier(cb, 0x400, 0x80, 0, 0, nullptr, 0, nullptr, 1, &b);
    if (vkEndCommandBuffer(cb)) return false;
    const VkSubmit s{4, nullptr, 0, nullptr, nullptr, 1, &cb, 0, nullptr};
    vkResetFences(device, 1, &fences[slot]);
    if (const int32_t e = vkQueueSubmit(queue, 1, &s, fences[slot])) { Say("Vulkan: submit failed (%d); the map is off", e); state = FAILED; ready = false; return false; }
    return true;
}
void Show(bool on) {
    struct { uint64_t handle; } t{0}; V<void *>(runtime, 0x180, static_cast<void *>(&t), "HuntersAtlas.fx", "HuntersAtlas");
    if (t.handle && V<bool>(runtime, 0x1b8, t.handle) != on) V<void>(runtime, 0x1c0, t.handle, on);
    static bool said; if (on && !t.handle && !said) { said = true; Say("HuntersAtlas.fx is not loaded: the map cannot be shown"); }
}
// Lantern presents under the lock every use of the queue is made under, so the map's own work can go to the queue here.
void OnPresent(void *rs_queue, void *, const void *, const void *, uint32_t, const void *) {
    if (state == FAILED || !runtime) return;
    static bool pad_done; static unsigned frame; ++frame;
    if (state == NOT_YET) {
        if (!FindGame()) { if (frame == 600) Say("the game was not recognised yet"); return; }
        state = FAILED;
        if (!Vulkan(rs_queue) || !Picture()) { Show(false); return; }
        FindInLantern(); if (!HookSdl()) return;
        { int n = 0; Map::Finds(&n); Say("maps to find: %d", n); if (n) if (const HANDLE h = CreateThread(nullptr, 0, LoadGlow, nullptr, 0, nullptr)) CloseHandle(h); }
        state = RUNNING; ready.store(true, std::memory_order_release); Say("running");
    }
    if (!pad_done && frame % 30 == 0) pad_done = HookPad();
    const bool menu = OverlayOpen(); if (!menu) HandLate(); { Turn t; WorkOff(menu); Map::Frame(menu); }
    Sounds(Captures(), menu);
    find_busy = OverlayOpen() || Map::GameBusy(); const bool hud = Hud(), on = (Map::Shown() || hud) && Draw();
    static bool was = true; if (on || was) Show(on); 
    if (on != was) Say(on ? "shown" : "hidden");
    was = on;
}
void OnRuntime(void *r) { if (!runtime) runtime = r; }
void OnRuntimeGone(void *r) { if (r == runtime) { FreePicture(); runtime = nullptr; } }     // also when the picture's size changes
// The game is closing. ReShade has already let go of the device here, so nothing on it may be used any more: the driver frees it all.
void OnDeviceGone(void *d) {
    if (d != rs_device || !d) return;
    ready.store(false, std::memory_order_release); state = FAILED; rs_device = nullptr; Say("closed");
}
void Environment() {
    const auto set = [](const char *n, const std::string &v) { _putenv_s(n, v.c_str()); };
    set("BB_ATLAS_ENABLED", "1"); set("BB_ATLAS2_ENABLED", "1"); set("BB_ATLAS2_ASYNC_LOAD", "1");
    set("BB_ATLAS2_INDEX_SHA256", "97690a4275c56fea3f1a378d53cb756906f3bc3265d2ac22c59667e4afddb745");
    set("BB_ATLAS2_DIR", dir + "\\maps-baked"); set("BB_MAP_DIR", Data("maps")); set("BB_MAP_ART_DIR", Data("art")); set("BB_MAP_CATALOG", Data("maps") + "\\catalog.json");
    set("BB_MAP_CONFIG", dir + "\\config\\settings.ini");
    set("BB_MAP_TRAVEL_ENABLED", "0"); set("BB_MAP_ITEMS_ENABLED", "1"); set("BB_MAP_FOG_ENABLED", "0"); set("BB_MAP_NPC_MODE", "new_dialogue");
    set("BB_MAP_ITEM_CATEGORIES", "healing,insight,equipment,echoes");
    set("BB_ATLAS_FEATURES", "{\"atlas_fog_enabled\":false,\"atlas_item_echoes\":true,\"atlas_item_equipment\":true,\"atlas_item_healing\":true,\"atlas_item_insight\":true,\"atlas_items_enabled\":true,\"atlas_npc_mode\":\"new_dialogue\",\"atlas_travel_enabled\":false}");
}
HMODULE ReShade() {
    HMODULE m[1024]; DWORD n = 0; K32EnumProcessModules(GetCurrentProcess(), m, sizeof m, &n);
    for (DWORD i = 0; i < n / sizeof(HMODULE) && i < 1024; ++i) if (GetProcAddress(m[i], "ReShadeRegisterAddon") && GetProcAddress(m[i], "ReShadeRegisterEventForAddon")) return m[i];
    return nullptr;
}
} // namespace

// ---- what the map calls (declared in ../native/src and ../compact/lamp_travel.h)
extern "C" {
int runtime_map_location(BbMapLocation *out) { return Location(out); }
int runtime_map_menu_open(void) { return MenuOpen(); }
int runtime_map_menu_state(BbMapMenu *out) { return MenuState(out); }
uint32_t runtime_map_confirm_button(void) { return ConfirmButton(); }
int runtime_atlas_flag(uint32_t id) { return EventFlag(id); }
uintptr_t runtime_atlas_player_token(void) { return PlayerToken(); }
int runtime_atlas_travel_request(const BbAtlasTravelDestination *d) { return AskTravel(d); }
int runtime_atlas_travel_status(void) { return TripState(); }
int runtime_atlas_travel_supported(void) { return travel_ok; }
int runtime_atlas_travel_blocked(void) {      // asked for every picture while the question is up
    static int last; static uint64_t at; const uint64_t now = GetTickCount64();
    if (!at || now - at > 150) { last = Blocked(); at = now; }
    return last;
}
void runtime_audio_menu_event(int select) { if (select) opened_at = GetTickCount64(); Play(select ? OPEN : MOVE); }
void runtime_audio_menu_stats(BbMenuSoundStats *out) { if (out) *out = {}; }
}

#ifdef _MSC_VER
extern "C" int32_t PadReadHere(int32_t handle, void *p) { return PadReadBoth(handle, static_cast<PadData *>(p)); }
#endif
bool Map::GameBusy() { return Busy(); }

extern "C" __declspec(dllexport) const char *NAME = "Hunter's Wayfinder";
extern "C" __declspec(dllexport) const char *DESCRIPTION = "Full map for Bloodborne in Lantern Engine, with optional lamp travel. Based on Hunter's Atlas by MikeTat1988.";

BOOL WINAPI DllMain(HINSTANCE h, DWORD reason, void *) {
    if (reason != DLL_PROCESS_ATTACH) return TRUE;
    self = h; DisableThreadLibraryCalls(h);
    const HMODULE rs = ReShade(); if (!rs) return FALSE;
    char path[MAX_PATH]; GetModuleFileNameA(h, path, MAX_PATH); std::string p = path;            // ...\hunters_atlas_lantern\hunters_atlas.addon64
    p.resize(p.find_last_of('\\')); p.resize(p.find_last_of('\\')); dir = p + "\\hunters_atlas";
    log_file = fopen((dir + "\\hunters_atlas.log").c_str(), "w");
    for (const std::string &need : {dir + "\\maps-baked\\atlas2-index.json", Data("maps") + "\\atlas.json", Data("art") + "\\icons.bbra"})
        if (GetFileAttributesA(need.c_str()) == INVALID_FILE_ATTRIBUTES) { Say("missing: %s", need.c_str()); return FALSE; }
    if (!reinterpret_cast<bool (*)(void *, uint32_t)>(GetProcAddress(rs, "ReShadeRegisterAddon"))(h, 20)) return FALSE;
    Environment();
    HMODULE keep; GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_PIN | GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, reinterpret_cast<LPCSTR>(&DllMain), &keep);   // Lantern keeps calling in here
    const auto on = reinterpret_cast<void (*)(void *, uint32_t, void *)>(GetProcAddress(rs, "ReShadeRegisterEventForAddon"));
    on(h, 1, reinterpret_cast<void *>(OnDeviceGone)); on(h, 9, reinterpret_cast<void *>(OnRuntime)); on(h, 10, reinterpret_cast<void *>(OnRuntimeGone)); on(h, 74, reinterpret_cast<void *>(OnPresent));
    Say("loaded");
    return TRUE;
}
