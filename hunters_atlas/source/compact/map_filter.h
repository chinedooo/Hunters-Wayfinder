// SPDX-License-Identifier: GPL-2.0-or-later
// Added 2026-12-29 for Hunter's Atlas for Lantern Engine: what the map shows, chosen from the list beside it.
#pragma once

#include "imgui.h"
#include <algorithm>
#include <cmath>
#include <iterator>
#include <string>

namespace BbFilter {
struct Kind {
    const char* key;    // as in features.json and in settings.ini
    const char* label;
    const char* icon;   // a drawing from the icon sheet, or
    ImU32 colour;       // a small symbol of this colour
    int shape;
    bool on;
    const char* area = nullptr; // only listed beside this area
};
enum Shape { Dot, Diamond, Square, Hexagon, Up, Down, Cross, Plus, Star, Skull, Page, Bell };
inline Kind kinds[] = {
    {"lamps", "Lamp", "lamp-lit", 0, -1, true},
    {"boss_lamps", "Boss Lamp", "lamp-boss", 0, -1, true},
    {"bosses", "Bosses", nullptr, IM_COL32(222, 74, 66, 255), Skull, false},
    {"people", "NPCs", "talk", 0, -1, false},
    {"hunters", "Hostile hunters", nullptr, IM_COL32(240, 120, 70, 255), Cross, false},
    {"maidens", "Chime Maidens", nullptr, IM_COL32(236, 150, 150, 255), Bell, false, "m28_00_00_00"},
    {"loot", "One-time drops", nullptr, IM_COL32(214, 150, 110, 255), Down, false},
    {"gear", "Weapons and attire", nullptr, IM_COL32(93, 172, 242, 255), Square, true},
    {"keys", "Keys and badges", nullptr, IM_COL32(246, 226, 130, 255), Star, true},
    {"runes", "Runes", nullptr, IM_COL32(92, 214, 196, 255), Up, true},
    {"gems", "Blood gems", nullptr, IM_COL32(236, 92, 150, 255), Hexagon, true},
    {"bloodstones", "Bloodstones", nullptr, IM_COL32(200, 96, 70, 255), Diamond, false},
    {"insight", "Insight", nullptr, IM_COL32(189, 121, 234, 255), Diamond, true},
    {"coldblood", "Coldblood", nullptr, IM_COL32(235, 193, 79, 255), Hexagon, true},
    {"supplies", "Vials and bullets", nullptr, IM_COL32(230, 81, 76, 255), Dot, true},
    {"consumables", "Consumables", nullptr, IM_COL32(140, 200, 110, 255), Dot, false},
    {"ritual", "Ritual materials", nullptr, IM_COL32(160, 150, 235, 255), Plus, false},
    {"notes", "Notes", nullptr, IM_COL32(232, 224, 200, 255), Page, false},
    {"gates", "Gates and doors", "gate", 0, -1, true},
    {"ladders", "Ladders", "ladder", 0, -1, true},
};
inline constexpr int kCount = int(std::size(kinds));
inline constexpr int kOnWorld = 2;   // the first rows also work on the world map
inline int row = 0;                  // the row the D-pad is on; -1 is lamp travel, above the list
inline bool row_shown = false;       // once it has been used

inline std::string area;             // the one the map shows
inline bool Listed(int i) { return !kinds[i].area || area == kinds[i].area; }
inline void Beside(const std::string& id) {
    area = id;
    while (row > 0 && !Listed(row)) --row;
}

inline const Kind* Find(const std::string& key) {
    for (const auto& k : kinds) if (key == k.key) return &k;
    return nullptr;
}
inline bool On(const std::string& key) { const auto* k = Find(key); return k && k->on; }
inline void Step(int by, bool world, bool travel) {
    const int rows = world ? kOnWorld : kCount, first = travel ? -1 : 0;
    if (!row_shown) { row_shown = true; row = std::min(row, rows - 1); return; } // the first press shows where it is
    row = std::min(row, rows - 1);
    do { row += by; if (row >= rows) row = first; else if (row < first) row = rows - 1; } while (row >= 0 && !Listed(row));
}

inline void Symbol(ImDrawList* draw, ImVec2 c, float r, ImU32 colour, int shape) {
    if (!draw || r <= 0) return;
    const auto at = [&](float x, float y) { return ImVec2(c.x + x * r, c.y + y * r); };
    const ImU32 hole = IM_COL32(14, 15, 16, (colour >> IM_COL32_A_SHIFT) & 255);
    switch (shape) {
    case Dot: draw->AddCircleFilled(c, r, colour, 16); break;
    case Diamond: draw->AddQuadFilled(at(0, -1.1f), at(1.1f, 0), at(0, 1.1f), at(-1.1f, 0), colour); break;
    case Square: draw->AddRectFilled(at(-.9f, -.9f), at(.9f, .9f), colour, r * .3f); break;
    case Hexagon: draw->AddCircleFilled(c, r * 1.1f, colour, 6); break;
    case Up: draw->AddTriangleFilled(at(0, -1.15f), at(1.1f, .85f), at(-1.1f, .85f), colour); break;
    case Down: draw->AddTriangleFilled(at(-1.1f, -.85f), at(1.1f, -.85f), at(0, 1.15f), colour); break;
    case Cross:
        draw->AddLine(at(-.9f, -.9f), at(.9f, .9f), colour, r * .6f);
        draw->AddLine(at(.9f, -.9f), at(-.9f, .9f), colour, r * .6f);
        break;
    case Plus:
        draw->AddRectFilled(at(-.36f, -1.1f), at(.36f, 1.1f), colour);
        draw->AddRectFilled(at(-1.1f, -.36f), at(1.1f, .36f), colour);
        break;
    case Star:
        for (int i = 0; i < 5; ++i) {
            const float a = i * 1.2566371f - 1.5707963f;
            const auto p = [&](float t, float d) { return at(std::cos(t) * d, std::sin(t) * d); };
            draw->AddTriangleFilled(p(a, 1.3f), p(a + .6283185f, .62f), p(a - .6283185f, .62f), colour);
        }
        draw->AddCircleFilled(c, r * .64f, colour, 10);
        break;
    case Skull:
        draw->AddCircleFilled(at(0, -.2f), r, colour, 18);
        draw->AddRectFilled(at(-.55f, .3f), at(.55f, 1.15f), colour, r * .2f);
        draw->AddCircleFilled(at(-.42f, -.1f), r * .27f, hole, 10);
        draw->AddCircleFilled(at(.42f, -.1f), r * .27f, hole, 10);
        break;
    case Page:
        draw->AddRectFilled(at(-.8f, -1.05f), at(.8f, 1.05f), colour, r * .1f);
        for (float y : {-.5f, 0.f, .5f}) draw->AddLine(at(-.5f, y), at(.5f, y), hole, r * .16f);
        break;
    case Bell:
        draw->AddCircleFilled(at(0, -.35f), r * .72f, colour, 18);
        draw->AddQuadFilled(at(-.72f, -.35f), at(.72f, -.35f), at(1.05f, .72f), at(-1.05f, .72f), colour);
        draw->AddCircleFilled(at(0, .95f), r * .3f, colour, 10);
        break;
    default: draw->AddCircleFilled(c, r, colour, 16);
    }
}
}
