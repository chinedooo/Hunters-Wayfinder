// SPDX-License-Identifier: GPL-2.0-or-later
// Hunter's Atlas for Lantern Engine: what lantern.cpp asks of the map (map.cpp).
// Only Shown, Open and WantsMouse may be called at any time; everything else by one thread at a time.
#pragma once
#include <vector>
#include <cstdint>

namespace Map {
struct Card { void *instance, *card, *device, *queue; uint32_t family, api, format, pictures; };
bool Start(const Card &card, const std::vector<unsigned char> &font, const char *plain);
void Frame(bool covered);                                               // once per picture; covered: Lantern's own menu is open
void Draw(void *commands, uint32_t width, uint32_t height);
bool Event(const void *sdl_event);                                      // true: the map used it
uint32_t Pad(uint32_t buttons, const uint8_t axis[6], bool toggle);     // axis: both sticks, then LT and RT. toggle: open or close the map. Returns the buttons left for the game
struct Find { uint32_t flag, block; float x, y, z; const char *name, *place; uint32_t bosses[8]; int boss_count; };
const Find *Finds(int *n);              // the maps that lie in the world; none in the edition that opens them at the lamps
bool Hud(bool prompt, const char *found, float since);
bool Shown();                                                           // the map or its tile in the pause menu is on the screen
bool Open();                                                            // the map takes the controller and the keyboard
bool WantsMouse();
bool GameBusy();                                                        // answered by lantern.cpp: a menu of the game is open, whichever it is, or a cutscene is playing
} // namespace Map
