// SPDX-License-Identifier: GPL-2.0-or-later
// Changed 2026-12-29 for Hunter's Atlas for Lantern Engine (the filter list, bosses, people, enemies, notes and opened gates). See build/CHANGES.txt.
#pragma once
#include "../../src/runtime_atlas_state.h"
#include <nlohmann/json.hpp>
#include <filesystem>
#include <string>
#include <vector>

namespace BbMapFeatures {
struct Destination {
    std::string id, area, name;
    float x=0,y=0,z=0;
    BbAtlasTravelDestination native{};
    bool available=false;
    bool discovered=false;
    bool occupied=false;        // a hunter of the story waits there: the game offers no way to this lamp until that is over
    nlohmann::json occupied_rule;
};
struct Pickup {
    float x=0,y=0,z=0;
    std::string category,label;
};
void Init(const std::filesystem::path& directory);
void Refresh(bool location_valid);
const std::vector<Destination>& Destinations();
std::vector<int> Available();
bool TravelEnabled();
bool ItemsEnabled();
bool ItemCategoryEnabled(const char* category);
bool FogEnabled();
const std::string& Error();
bool Revealed(const std::string& area,float x,float y,float z);
// Authored reveal-rule flag decisions, evaluated once outside static tile loops.
std::vector<bool> StaticRegionVisibility(const std::string& area);
bool NpcVisible(const std::string& area,int entity);
std::vector<Pickup> Pickups(const std::string& area);
// Whether the gate at this place was opened: 1 yes, 0 no, -1 not known.
int GateOpened(const std::string& area,float x,float y,float z);
// Bosses, people, hunters, enemies with something to take, and notes.
struct Spot {float x=0,y=0,z=0;std::string kind,label;bool done=false;};
std::vector<Spot> Spots(const std::string& area);
}
