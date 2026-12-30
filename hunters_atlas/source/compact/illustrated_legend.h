// SPDX-License-Identifier: GPL-2.0-or-later
// Changed 2026-12-28 for Hunter's Atlas for Lantern Engine (levels, lamp marks, no frame). See build/CHANGES.txt.
#pragma once

#include "bbport_atlas_style.h"
#include "bbport_map_art.h"
#include "map_filter.h"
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

inline void IllustratedPickupSymbol(ImDrawList* draw, ImVec2 center, float radius, ImU32 color, int shape) {
    BbFilter::Symbol(draw, center, radius, color, shape);
}

// The list beside the map: what it shows, each with a box to tick, and the levels. near_part: 1 beside an area,
// 0 beside the world map, which only has lamps. True when a box was clicked.
inline bool IllustratedLegend(ImDrawList* draw, ImFont* font,
                        const BbAtlasStyle::Layout& layout, float scale,
                        bool controller, float near_part = 1.0f) {
    if (!draw) return false;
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

    constexpr float first_y = 128, row_h = 17.5f, box_x = panel_x + 2, icon_x = panel_x + 29, text_x = panel_x + 44;
    const ImGuiIO& io = ImGui::GetIO();
    bool changed = false;
    const int rows = near_part > .5f ? BbFilter::kCount : BbFilter::kOnWorld;
    for (int i = 0, line = 0; i < BbFilter::kCount; ++i) {
        if (!BbFilter::Listed(i)) continue;
        const bool world_too = i < BbFilter::kOnWorld;
        if (!world_too && near_part <= 0.0f) break;
        auto& kind = BbFilter::kinds[i];
        const float y = first_y + line++ * row_h;
        const auto tone = [&](ImU32 c) { return BbWorld::Fade(world_too ? c : faded(c), kind.on ? 1.0f : .5f); };
        const auto bounds = rect(panel_x - 4, y - row_h * .5f, panel_w + 8, row_h);
        const bool over = i < rows && io.MousePos.x >= bounds.first.x && io.MousePos.x < bounds.second.x &&
                          io.MousePos.y >= bounds.first.y && io.MousePos.y < bounds.second.y;
        const bool here = i < rows && BbFilter::row_shown && i == BbFilter::row;
        if (over || here)
            draw->AddRectFilled(bounds.first, bounds.second, here ? IM_COL32(105, 83, 47, 170) : IM_COL32(58, 53, 43, 150), 2 * scale);
        if (here) draw->AddRect(bounds.first, bounds.second, IM_COL32(236, 208, 146, 230), 2 * scale, 0, 1.1f * scale);
        const auto box = rect(box_x, y - 5.5f, 11, 11);
        const ImU32 edge = world_too ? IM_COL32(186, 170, 130, 255) : faded(IM_COL32(186, 170, 130, 255));
        draw->AddRectFilled(box.first, box.second, world_too ? IM_COL32(16, 17, 17, 220) : faded(IM_COL32(16, 17, 17, 220)), 1.5f * scale);
        draw->AddRect(box.first, box.second, edge, 1.5f * scale, 0, 1.0f * scale);
        if (kind.on) {
            const ImU32 tick = world_too ? IM_COL32(244, 222, 160, 255) : faded(IM_COL32(244, 222, 160, 255));
            const ImVec2 mark[] = {point(box_x + 2.4f, y + .2f), point(box_x + 4.7f, y + 2.7f), point(box_x + 8.9f, y - 2.8f)};
            draw->AddPolyline(mark, 3, tick, 0, 1.8f * scale);
        }
        if (kind.icon) {
            BbMapArt::DrawIcon(draw, kind.icon, point(icon_x, y), (world_too ? 25.0f : 19.0f) * scale, 0.0f,
                               tone(world_too ? IM_COL32_WHITE : IM_COL32(226, 216, 192, 255)));
        } else {
            BbFilter::Symbol(draw, point(icon_x, y), 5.0f * scale, tone(kind.colour), kind.shape);
        }
        text(kind.label, text_x, y - 7.5f, 12.8f, tone(white));
        if (over) {
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) { kind.on = !kind.on; changed = true; }
        }
    }
    if (near_part <= 0.0f) return changed;

    constexpr float level_y = 484.0f;
    text("Levels", panel_x + 2, level_y, 13.5f, paper);

    // Auto, then every level of this area from the lowest to the highest, each in its own colour.
    constexpr float control_x = panel_x + 2;
    constexpr float control_y = level_y + 23;
    constexpr float control_w = panel_w - 2;
    constexpr float control_h = 28;
    constexpr float gap = 2;
    constexpr float auto_w = 38;
    const int count = BbMapStatic::LevelCount(), chosen = BbMapStatic::ChosenLevel(),
              player = BbMapStatic::PlayerLevel();
    const float level_w = (control_w - auto_w - count * gap) / std::max(1, count);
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
    text(line, panel_x + 2, control_y + 42, 10.5f, player ? paper : dim);
    text("Lighter floors are higher.", panel_x + 2, control_y + 57, 10.5f, muted);
    text(controller ? "D-pad up/down: move, A: tick" : "Up/down arrow: move, Enter: tick", panel_x + 2, control_y + 78, 10.5f, dim);
    text(controller ? "D-pad left/right: change level" : "Left/right arrow: change level", panel_x + 2, control_y + 93, 10.5f, dim);
    return changed;
}
