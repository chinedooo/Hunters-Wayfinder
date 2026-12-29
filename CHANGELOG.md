# What each version added

Up to 1.0 this was called "Hunter's Atlas for Lantern Engine". Each version has a tag, such as `v0.7`.

The add-on by version, newest first. More detail is in `hunters_atlas/source/build/CHANGES.txt`.

## 1.0, second download: Find the Maps

- In this version an area's map is not opened by its lamp. It lies somewhere in the area, off the main path, and glows purple. There are 16 to find.
- Taking a map saves the game. The find is kept in the save, in a record the game itself does not use.
- Beating an area's main boss also opens its map, so an old save keeps the areas it has finished.

## 1.0: Safer lamp travel

- ReShade is included, so there is nothing else to download.
- The add-on file carries its name and version, and GitHub builds it from the source here.
- Travel is refused to a lamp where a hostile hunter of the story waits: the Grand Cathedral (the Bloody Crow or Eileen) and the Tomb of Oedon (Henryk).
- The block during a fight also holds while an enemy strikes at the lamp instead of the hunter.
- The game's own lamps are never blocked by the map.

## 0.10: Padlocks on gates

- A red padlock marks a gate that is still closed, a green open padlock one that has been opened.
- Pointing at a gate says which it is. The state is read from the game's own records.

## 0.9: Optional lamp travel

- Travel to any lit lamp from the map. It is off by default.
- It can only be turned on or off in the Hunter's Dream, so it is a choice made in advance and not a way out of trouble.
- It is refused during boss fights and while enemies are after the hunter.
- No game files are changed; it calls the game's own functions.

## 0.8: Chime Maidens

- The Chime Maidens of Yahar'gul have their own row in the list, shown only beside Yahar'gul.
- A maiden the hunter has killed disappears from the map until the hunter rests or dies.
- A stick that is held while the map closes works in the game at once.

## 0.7: Filter list

- Tick what the map should show: lamps, bosses, NPCs, hostile hunters, one-time drops, weapons and attire, keys, runes, blood gems, notes, gates, ladders and more.
- D-pad up and down move in the list, A ticks. The choice is remembered.
- Every item in the 16 areas is on the map, and disappears once it has been picked up.

## 0.6: Smooth zoom and a world map

- Zooming is one smooth movement. Zoom out far enough and the area flows into a map of the whole world.
- Arrows with "To: ..." show where passages lead. Zoom in on an unlocked place to open it.
- Places without a lit lamp are dark, blurry smudges without names.
- Lamps are purple and boss lamps red.

## 0.5: Maps that line up with the game

- Floors now reach the real walls and ledges. Before, they stopped up to about a metre short, which made the hunter's marker look off the map.
- Floors that are not connected on foot stay apart, even where one can drop down.
- Rooms that do not exist were removed, such as a rough stand-in in Yahar'gul.
- The small line under the title is hidden when it would only repeat the title.

## 0.4: Redrawn maps with clear levels

- All 16 areas are drawn anew: flat colours, straight walls, real curves in the woods, and lines across stairs and ramps.
- Each area has two to five levels, and lighter floors are higher. Auto follows the level the hunter is on.
- The look is inspired by the "Bloodborne World Map" by Filipe Ramos (u/Dibilowas). The shapes come from the game's own data.

## 0.3: A cursor, cleaned-up maps and the game's own font

- Cursor: move it with the left stick onto a pickup, lamp, ladder, gate or NPC to see its name.
- Left and right on the D-pad change the level, in the order Auto, Lower, Upper.
- Moving the map with the right stick is about three times as fast.
- The maps are included. Floor the hunter cannot reach (treetops, roofs, deep water) was taken out.
- The title font is read from the player's own copy of the game instead of being shipped.

## 0.2: Level control on the D-pad, and no map over menus

- The D-pad or the arrow keys step through the passage views, so the level can be picked without a mouse.
- The map no longer opens over menus, shops, questions or cutscenes, and closes when one of them starts.

## 0.1: Hunter's Atlas in Lantern Engine, with a rotating map

The first version. A small ReShade add-on runs MikeTat1988's map inside current versions of Lantern Engine, so no special launcher is needed.
- The map opens with a controller button, M, or a Map tile in the pause menu.
- Rotating map: press X (or R) to put the way the hunter faces at the top. Names and icons stay upright and the compass marks north.
- The maps were not included yet; they came from MikeTat1988's own download.
