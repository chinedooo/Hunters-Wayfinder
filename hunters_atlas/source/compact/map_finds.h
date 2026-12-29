// SPDX-License-Identifier: GPL-2.0-or-later
// Maps that lie in the world as something to find (maps/map_pickups.json). Without that file every map opens at its lamp, as before.
#pragma once
#include "../native/src/runtime_atlas_state.h"
#include "../native/src/runtime_map.h"
#include <nlohmann/json.hpp>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>
namespace BbFinds {
struct Item { std::string place, name; unsigned flag = 0, block = 0; float x = 0, y = 0, z = 0; std::vector<unsigned> bosses; };
inline std::vector<Item> items;
inline void Load(const std::filesystem::path& maps) {
    items.clear(); std::ifstream f(maps / "map_pickups.json"); if (!f) return;
    try {
        nlohmann::json j; f >> j; if (j.at("schema") != 1 || j.at("maps").size() > 32) throw std::runtime_error("schema");
        for (const auto& m : j["maps"]) {
            Item i; i.place = m.at("place"); i.name = m.at("name"); i.flag = m.at("flag"); i.block = m.at("block"); i.x = m.at("pos").at(0); i.y = m["pos"].at(1); i.z = m["pos"].at(2); i.bosses = m.at("boss_flags").get<std::vector<unsigned>>();
            if (i.flag < 50000000 || i.flag > 59999999 || i.bosses.size() > 8 || i.name.size() > 90 || !(std::abs(i.x) < 1e4f && std::abs(i.y) < 1e4f && std::abs(i.z) < 1e4f)) throw std::runtime_error(i.place);
            items.push_back(std::move(i));
        }
    } catch (const std::exception& e) { items.clear(); std::printf("Maps to find: not available (%s)\n", e.what()); }
}
inline bool Hidden(const std::string& place) { return std::any_of(items.begin(), items.end(), [&](const Item& i) { return i.place == place; }); }
// Found, or no longer needed because the area's main boss is beaten.
inline bool Have(const std::string& place) {
    for (const auto& i : items) if (i.place == place) { if (runtime_atlas_flag(i.flag) == 1) return true; for (const unsigned b : i.bosses) if (runtime_atlas_flag(b) == 1) return true; }
    return false;
}
}
