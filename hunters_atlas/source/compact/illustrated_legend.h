// SPDX-License-Identifier: GPL-2.0-or-later
// Changed 2026-12-28 for Hunter's Atlas for Lantern Engine (levels, lamp marks, no frame). See build/CHANGES.txt.
#pragma once

#include "bbport_atlas_style.h"
#include "bbport_map_art.h"
#include "world_map.h"
#include "imgui.h"
#include <algorithm>
#include <array>
#include <cfloat>
#include <cstdio>
#include <utility>

namespace BbMapStatic {int LevelCount();int ChosenLevel();int PlayerLevel();void ChooseLevel(int);std::array<int,3> LevelColour(int);}

// One button further along the row Auto, 1, 2, ..., -1 or 1. After the last one comes the first again.
inline void StepPassageView(int step) {
    const int count = BbMapStatic::LevelCount() + 1;
    if (count > 2) BbMapStatic::ChooseLevel((BbMapStatic::ChosenLevel() + step + count) % count);
}

inline void IllustratedPickupSymbol(ImDrawList* draw, ImVec2 center, float radius,
                              ImU32 color, int shape) {
    if (!draw || radius <= 0.0f) return;
    if (shape == 0) {
        draw->AddCircleFilled(center, radius, color, 16);
    } else if (shape == 1) {
        const ImVec2 diamond[] = {{center.x, center.y - radius},
                                  {center.x + radius, center.y},
                                  {center.x, center.y + radius},
                                  {center.x - radius, center.y}};
        draw->AddConvexPolyFilled(diamond, 4, color);
    } else if (shape == 2) {
        draw->AddRectFilled({center.x - radius, center.y - radius},
                            {center.x + radius, center.y + radius}, color,
                            radius * .35f);
    } else {
        const ImVec2 hex[] = {{center.x - radius, center.y},
                              {center.x - radius * .5f, center.y - radius},
                              {center.x + radius * .5f, center.y - radius},
                              {center.x + radius, center.y},
                              {center.x + radius * .5f, center.y + radius},
                              {center.x - radius * .5f, center.y + radius}};
        draw->AddConvexPolyFilled(hex, 6, color);
    }
}

// The key beside the map, without a frame. near_part: 1 beside an area, 0 beside the world map, which only has lamps.
inline void IllustratedLegend(ImDrawList* draw, ImFont* font,
                        const BbAtlasStyle::Layout& layout, float scale,
                        bool controller, float near_part = 1.0f) {
    if (!draw) return;
    if (!font) font = ImGui::GetFont();
    if (scale <= 0.0f) scale = layout.scale;

    constexpr float panel_x = 1078.0f;
    constexpr float panel_w = 180.0f;
    const auto faded = [&](ImU32 colour) { return BbWorld::Fade(colour, near_part); };
    const ImU32 white = IM_COL32(224, 218, 202, 255);
    const ImU32 rule = faded(IM_COL32(153, 133, 94, 95));
    const ImU32 paper = faded(white);
    const ImU32 muted = faded(IM_COL32(174, 169, 155, 255));
    const ImU32 dim = faded(IM_COL32(146, 143, 131, 255));

    auto point = [&](float x, float y) {
        const auto p = layout.At(x, y);
        return ImVec2(p.x, p.z);
    };
    auto rect = [&](float x, float y, float w, float h) {
        const ImVec2 a = point(x, y);
        const ImVec2 b = point(x + w, y + h);
        return std::pair<ImVec2, ImVec2>{a, b};
    };
    auto text = [&](const char* value, float x, float y, float size,
                    ImU32 color) {
        BbWorld::Text(draw, font, size * scale, point(x, y), color, value, 1.0f, scale);
    };

    constexpr float icon_x = panel_x + 26, text_x = panel_x + 48;
    BbMapArt::DrawIcon(draw, "lamp-lit", point(icon_x, 146), 42.0f * scale);
    text("Lamp", text_x, 137, 15.5f, white);
    BbMapArt::DrawIcon(draw, "lamp-boss", point(icon_x, 187), 42.0f * scale);
    text("Boss Lamp", text_x, 178, 15.5f, white);
    if (near_part <= 0.0f) return;

    struct NavEntry {
        const char* icon;
        const char* label;
    };
    constexpr NavEntry navigation[] = {
        {"ladder", "Ladder"},
        {"gate", "Gate / door"},
        {"talk", "NPC"},
    };
    for (int i = 0; i < 3; ++i) {
        const float y = 233.0f + i * 32.0f;
        BbMapArt::DrawIcon(draw, navigation[i].icon, point(icon_x, y), 25.0f * scale,
                           0.0f, faded(IM_COL32(226, 216, 192, 255)));
        text(navigation[i].label, text_x, y - 8, 13.5f, paper);
    }
    struct Pickup {
        const char* label;
        ImU32 color;
        int shape;
    };
    constexpr Pickup pickups[] = {
        {"Blood vials", IM_COL32(230, 81, 76, 255), 0},
        {"Insight", IM_COL32(189, 121, 234, 255), 1},
        {"Equipment", IM_COL32(93, 172, 242, 255), 2},
        {"Coldblood", IM_COL32(235, 193, 79, 255), 3},
    };
    for (int i = 0; i < 4; ++i) {
        const float y = 340.0f + i * 28.0f;
        draw->AddCircleFilled(point(icon_x, y), 7.0f * scale, faded(IM_COL32(12, 13, 14, 190)), 20);
        IllustratedPickupSymbol(draw, point(icon_x, y), 4.8f * scale, faded(pickups[i].color), pickups[i].shape);
        text(pickups[i].label, text_x, y - 8, 13.5f, paper);
    }

    constexpr float level_y = 474.0f;
    text("Levels", panel_x + 14, level_y, 13.5f, paper);

    // Auto, then every level of this area from the lowest to the highest, each in its own colour.
    constexpr float control_x = panel_x + 14;
    constexpr float control_y = level_y + 23;
    constexpr float control_w = panel_w - 26;
    constexpr float control_h = 28;
    constexpr float gap = 2;
    constexpr float auto_w = 38;
    const int count = BbMapStatic::LevelCount(), chosen = BbMapStatic::ChosenLevel(),
              player = BbMapStatic::PlayerLevel();
    const float level_w = (control_w - auto_w - count * gap) / std::max(1, count);
    const ImGuiIO& io = ImGui::GetIO();
    for (int i = 0; i <= count; ++i) {
        const float x = i ? control_x + auto_w + gap + (i - 1) * (level_w + gap) : control_x;
        const float w = i ? level_w : auto_w;
        const auto bounds = rect(x, control_y, w, control_h);
        const bool hovered = io.MousePos.x >= bounds.first.x &&
                             io.MousePos.x <= bounds.second.x &&
                             io.MousePos.y >= bounds.first.y &&
                             io.MousePos.y <= bounds.second.y;
        if (hovered) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        const bool active = i == chosen;
        ImU32 fill = active ? IM_COL32(105, 83, 47, 245)
                            : (hovered ? IM_COL32(58, 53, 43, 245)
                                       : IM_COL32(34, 35, 32, 245));
        ImU32 color = active || hovered ? paper : muted;
        if (i) {
            const auto c = BbMapStatic::LevelColour(i);
            const bool back = chosen && !active && !hovered;   // as on the map, the others step back
            const int part = back ? 40 : 100;
            fill = IM_COL32(c[0] * part / 100, c[1] * part / 100, c[2] * part / 100, 255);
            color = back ? muted : (c[0] * 3 + c[1] * 6 + c[2] > 1050 ? faded(IM_COL32(20, 18, 16, 255)) : paper);
        }
        draw->AddRectFilled(bounds.first, bounds.second, faded(fill), 2.0f * scale);
        draw->AddRect(bounds.first, bounds.second,
                      active ? faded(IM_COL32(236, 208, 146, 255)) : rule,
                      2.0f * scale, ImDrawFlags_RoundCornersAll,
                      (active ? 1.6f : 0.75f) * scale);
        char label[8] = "Auto";
        if (i) std::snprintf(label, sizeof label, "%d", i);
        const float size = i ? 12.5f : 10.5f;
        const float label_width = font->CalcTextSizeA(size * scale, FLT_MAX,
                                                       0.0f, label).x;
        draw->AddText(font, size * scale, point(x + (w - label_width / scale) * .5f, control_y + (i ? 6 : 7)), color, label);
        if (i && i == player)   // the level the hunter stands on
            draw->AddTriangleFilled(point(x + w * .5f - 4, control_y + control_h + 7),
                                    point(x + w * .5f + 4, control_y + control_h + 7),
                                    point(x + w * .5f, control_y + control_h + 2), paper);
        if (hovered && near_part > .5f && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) BbMapStatic::ChooseLevel(i);
    }
    char line[64] = "1 is the lowest level.";
    if (player) std::snprintf(line, sizeof line, "You are on level %d.", player);
    text(line, panel_x + 14, control_y + 42, 10.5f, player ? paper : dim);
    text("Lighter floors are higher.", panel_x + 14, control_y + 60, 10.5f, muted);
    text("Steps mark stairs and ramps.", panel_x + 14, control_y + 76, 10.5f, muted);
    text(controller ? "D-pad left/right: change level" : "Left/right arrow: change level", panel_x + 14, control_y + 98,
         10.5f, dim);
}
