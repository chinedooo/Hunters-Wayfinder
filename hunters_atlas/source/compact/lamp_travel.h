// SPDX-License-Identifier: GPL-2.0-or-later
// Added 2026-12-29 for Hunter's Atlas for Lantern Engine: lamp travel as a choice, made in the Hunter's Dream.
#pragma once

#include "bbport_atlas_style.h"
#include "map_filter.h"
#include "world_map.h"
#include "imgui.h"
#include <algorithm>

extern "C" {
int runtime_atlas_travel_supported(void);
// Why the hunter cannot travel now: 0 nothing, 1 a boss fight, 2 enemies are after the hunter, 3 a menu of the game is open, 4 unknown.
int runtime_atlas_travel_blocked(void);
}

namespace BbTravel {
inline bool on = false;             // lamp_travel in settings.ini
inline float refused = 0;           // 1 just after a try outside the Dream, then fading: the note lights up
inline bool Offered() { return runtime_atlas_travel_supported() != 0; }
inline bool Active() { return on && Offered(); }
inline bool InDream(bool valid, unsigned block) { return valid && block >> 16 == 0x1500; }
inline const char* Why(int blocked) {
    switch (blocked) {
    case 0: return nullptr;
    case 1: return "Not during a boss fight.";
    case 2: return "Not while enemies are after you.";
    case 3: return "Close the game's menu first.";
    default: return "You can't travel right now.";
    }
}

// The button that does something, as it looks on the controller, or the key. Returns its width.
inline float Key(ImDrawList* draw, ImFont* font, ImVec2 left, float scale, const char* key, bool round, ImU32 tone) {
    const float size = 9.5f * scale;
    const auto text = font->CalcTextSizeA(size, FLT_MAX, 0, key);
    if (round) {
        const float r = 7 * scale; const ImVec2 c(left.x + r, left.y);
        draw->AddCircleFilled(c, r, IM_COL32(24, 30, 22, 255), 24); draw->AddCircle(c, r, tone, 24, 1.3f * scale);
        draw->AddText(font, size, ImVec2(c.x - text.x * .5f, c.y - text.y * .5f), tone, key);
        return 2 * r;
    }
    const float w = text.x + 8 * scale;
    draw->AddRect(ImVec2(left.x, left.y - 7 * scale), ImVec2(left.x + w, left.y + 7 * scale), tone, 2 * scale, 0, .8f * scale);
    draw->AddText(font, size, ImVec2(left.x + 4 * scale, left.y - text.y * .5f), tone, key);
    return w;
}

// The box under the compass, with its note. True when it was clicked.
inline bool Switch(ImDrawList* draw, ImFont* font, const BbAtlasStyle::Layout& layout, float scale, bool live) {
    if (!Offered()) return false;
    constexpr float x = 46, y = 168;
    const auto point = [&](float px, float py) { const auto p = layout.At(px, py); return ImVec2(p.x, p.z); };
    const float k = live ? 1.f : .55f;
    const ImVec2 lo = point(x - 6, y - 11), hi = point(x + 150, y + 11), mouse = ImGui::GetIO().MousePos;
    const bool over = mouse.x >= lo.x && mouse.x < hi.x && mouse.y >= lo.y && mouse.y < hi.y;
    const bool here = BbFilter::row_shown && BbFilter::row < 0;
    if (over || here) draw->AddRectFilled(lo, hi, here ? IM_COL32(105, 83, 47, 170) : IM_COL32(58, 53, 43, 150), 2 * scale);
    if (here) draw->AddRect(lo, hi, IM_COL32(236, 208, 146, 230), 2 * scale, 0, 1.1f * scale);
    draw->AddRectFilled(point(x, y - 6.5f), point(x + 13, y + 6.5f), IM_COL32(16, 17, 17, 220), 1.5f * scale);
    draw->AddRect(point(x, y - 6.5f), point(x + 13, y + 6.5f), BbWorld::Fade(IM_COL32(186, 170, 130, 255), k), 1.5f * scale, 0, scale);
    if (on) {
        const ImVec2 mark[] = {point(x + 2.8f, y + .3f), point(x + 5.5f, y + 3.2f), point(x + 10.4f, y - 3.3f)};
        draw->AddPolyline(mark, 3, BbWorld::Fade(IM_COL32(244, 222, 160, 255), k), 0, 2 * scale);
    }
    const auto text = [&](const char* s, float px, float py, float size, ImU32 colour) { BbWorld::Text(draw, font, size * scale, point(px, py - size * .58f), colour, s, 1.f, scale); };
    text("Lamp travel", x + 22, y, 15, BbWorld::Fade(IM_COL32(224, 218, 202, 255), on || live ? k : .5f));
    refused = std::max(0.f, refused - ImGui::GetIO().DeltaTime * .6f);
    const auto mix = [&](int a, int b) { return int(a + (b - a) * refused); };
    const ImU32 note = IM_COL32(mix(174, 255), mix(169, 214), mix(155, 130), 255);
    text("Can only be turned on or off", x, y + 23, 11.5f, note);
    text("in the Hunter's Dream.", x, y + 38, 11.5f, note);
    return over && ImGui::IsMouseClicked(ImGuiMouseButton_Left);
}
}
