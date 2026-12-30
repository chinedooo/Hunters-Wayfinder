# Hunter's Wayfinder

Hunter's Wayfinder adds a full-screen map to Bloodborne on PC. Press Back while you play to see where you are, which way you are facing and what is around you: lamps, items, NPCs, bosses, gates and ladders.

Every area has its own map, with each floor in its own colour. Zoom out to see how all the areas fit together on one world map.

It runs in [Lantern Engine](https://github.com/Awakenchan/LanternEngine). [Other ports](#to-do-other-ports) are still to be tested.

**[Download the latest release](https://github.com/chinedooo/Hunters-Wayfinder/releases/latest)**

**Based on [Hunter's Atlas](https://github.com/MikeTat1988/HuntersAtlas) by MikeTat1988. The maps were redrawn for this mod from the game's data.** The background, the icons, some data files and much of the code are his.

![The world map](images/world-map.jpg)

## Two versions: pick one

- **Hunters-Wayfinder-for-Lantern-1.0**: an area shows on the map once you have lit one of its lamps
- **Hunters-Wayfinder-for-Lantern-1.0-Find-the-Maps**: each area's map lies somewhere in the area, off the main path, and glows purple. Find it and press A to take it. Until then the area is only a dark smudge. If you beat the area's main boss first, its map opens too

![A map to find, glowing purple](images/map-to-find.jpg)

Everything else is the same in both. In this repository, the second version is the first one plus the files in [`find-the-maps`](find-the-maps).

## What it does

- Opens the full map with the **Back** button, **M**, or a **Map** tile in the pause menu
- Shows your position and direction, lamps, ladders and gates
- **Gates:** a red padlock marks the ones that are still closed, a green open padlock the ones you have opened
- **Filter list:** tick what you want to see. Lamps, boss lamps, bosses, NPCs, hostile hunters, Chime Maidens (in Yahar'gul), enemies with one-time drops, weapons and attire, keys and badges, runes, blood gems, bloodstones, Insight, Coldblood, vials and bullets, consumables, ritual materials, notes, gates and ladders. Items you have picked up disappear by themselves, and so do the Chime Maidens you kill, until you rest or die
- **World map:** zoom out and the area flows into a map of the whole world. Places where you have not lit a lamp yet are only dark, blurry smudges without names. Arrows show where passages lead. Point at an unlocked place and zoom in to open it
- **Rotating map:** press **X** and the map turns with you, so the way you face is always up. Names and icons stay upright, and the compass marks north
- **Cursor:** move it with the left stick onto anything on the map to see what it is
- **Levels:** each area has two to five, and lighter floors are higher. The map follows the level you are on, or pick one with left and right on the D-pad
- Stays out of the way: Back and M don't open the map over menus, shops or cutscenes
- Uses the game's own menu sounds and title font, read from your copy of the game
- Works in SDR and HDR

**Lamp travel is optional and off by default.** You can only turn it on or off in the Hunter's Dream, so it's a choice you make before you set out. When it's on, point at any lamp you have lit, press A and confirm. You also wake up there if you die.

**You can't travel:**

- During a boss fight
- While an enemy within 40 metres is fighting you. Defeat it or get away from it, and you can travel again
- To a lamp where a hostile hunter is waiting. Once they are gone, you can travel there again
- To a lamp you haven't lit, or one that can't be used at that point in the story
- While you are dead, or while a menu, shop, question or cutscene is open

If you try, the map tells you why. The game's own lamps always work as usual.

The map changes no game files. It only reads the game's memory, with two exceptions that call the game's own functions: lamp travel, and taking a map in the Find the Maps version, which is noted in your save.

## Pictures

**Finding a map**

![Finding a map](images/map-found.jpg)

**Central Yharnam**

![Central Yharnam](images/central-yharnam.jpg)

**Forbidden Woods**

![Forbidden Woods](images/forbidden-woods.jpg)

**Filter list**

![Filter list](images/filter-list.jpg)

**Levels**

![Levels](images/levels.jpg)

**Open and closed gates**

![Open and closed gates](images/gates.jpg)

**Cursor**

![Cursor](images/cursor.jpg)

**Rotating map**

![Rotating map](images/turning-view.jpg)

**Chime Maidens**

![Chime Maidens](images/chime-maidens.jpg)

**Lamp travel**

![Lamp travel](images/lamp-travel.jpg)

## You need

- Bloodborne 1.09 (CUSA00207)
- Lantern Engine. Made and tested on 0.9.44-beta.1; other versions are untested
- Offline play. This was not made or tested for online play

## Install

1. [Download](https://github.com/chinedooo/Hunters-Wayfinder/releases/latest) one of the two zips and extract it. Put the two extracted folders, **hunters_atlas** and **hunters_atlas_lantern**, into your Lantern Engine folder.
1. Optional: in **hunters_atlas_lantern**, double-click **Check installation.cmd**. It checks that everything was put in the right place.
1. Copy this line:

   ```
   VK_INSTANCE_LAYERS=VK_LAYER_reshade VK_ADD_LAYER_PATH=..\hunters_atlas_lantern RESHADE_BASE_PATH_OVERRIDE=..\hunters_atlas_lantern
   ```

1. Start Lantern Engine and go to **Settings > Diagnostics > Log, capture and extra variables**. Click into the **Extra variables** box and paste the line that you copied in step 3. If something is already there, keep it and add the line after a space. Then start the game.

After step 1, it should look like this:

```
Lantern Engine folder
├─ Lantern Engine.exe
├─ hunters_atlas
└─ hunters_atlas_lantern
```

**To uninstall:** remove the line from Extra variables, then delete the two folders.

**Your save:** Find the Maps stores the maps you have found in your save. Removing the mod is safe: your save keeps working without it, and your maps are still there if you install it again.

## Controls

- **Back** or **M**: open or close the map. Hold Back for Gestures
- **Left stick** or mouse: point at something to see its name
- **Right stick** or mouse drag: move the map
- **LT / RT**, mouse wheel or - and +: zoom. All the way out is the world map
- **Y** or Home: centre on you
- **D-pad up / down** or the up and down arrow keys: move in the filter list. **A**, Enter or a click ticks or unticks
- **Lamp travel**: in the Hunter's Dream, go up past the top of the filter list to "Lamp travel" and press A, or click it
- **D-pad left / right** or the left and right arrow keys: step through Auto and the levels of the area, where 1 is the lowest. Auto follows the level you are on
- **X** or R: switch between north up and your hunter's direction up
- **B** or Esc: close

## To do: other ports

Hunter's Wayfinder only supports Lantern Engine so far. These are the other ports I plan to test:

| Port | Runs on | Status |
| --- | --- | --- |
| [Lantern Engine](https://github.com/Awakenchan/LanternEngine) 0.9.44-beta.1 | Windows | Works, this is what it is made and tested on |
| [bbport, Supermedo's version](https://github.com/Supermedo/bloodborne_pc) | Windows | Not tested. MikeTat1988's original [Hunter's Atlas](https://github.com/MikeTat1988/HuntersAtlas) supports this one |
| [bbport](https://github.com/deadinside28/bloodborne_pc) | Linux, Windows | Not tested |
| [bloodborne-pc-vulkan](https://github.com/lapothecary/bloodborne-pc-vulkan) by lapothecary | Windows, Linux | Not tested |
| [bbhost](https://github.com/droogie/bbhost) | Windows, Linux | Not tested |
| [Nightwatch Co-op](https://github.com/vladtepes22/NightwatchCoop) | Windows, Linux through Proton | Not tested. The map has only been made for offline play |

[What I check on each port](TODO.md)

## Known limits

- Lamps and items added or moved by other mods may be missing from the map or in the wrong place
- NPCs are marked at every place they can be. The map does not know where they are in your story
- After you open a page of the pause menu (Inventory, Gear, System), the Map tile is gone until you open the pause menu again
- A Lantern Engine update could stop the map from working until this is updated
- If the map doesn't open, look in hunters_atlas\hunters_atlas.log

## Virus scan

0 of 66 scanners on VirusTotal flagged either zip on 29 December 2026: [normal version](https://www.virustotal.com/gui/file/a3257db7b5988a07dfed1cd849e1a18bc9342e6ce925e6888e8eedd8e4999db5), [Find the Maps](https://www.virustotal.com/gui/file/b24608f5f9ae94b102092ce15c963d08e13f607d3c39494a956e22f5282e95f1).

## Building

You only need this if you want to change the code: the built add-on is in the release, and in `hunters_atlas_lantern`. GitHub builds it from this source and checks that both are the same file. To build it, run `hunters_atlas/source/build/build-msvc.cmd` with Microsoft's compiler (Visual Studio 2022, 64-bit). [build.yml](.github/workflows/build.yml) shows the headers it needs and how GitHub runs it. `build.sh` builds it with GCC instead. The files and folders still carry the name of the original, `hunters_atlas`.

- `hunters_atlas/source/lantern`: the ReShade add-on that runs the map in Lantern Engine
- `hunters_atlas/source/compact`, `atlas2` and `native`: MikeTat1988's code with our changes. Each changed file says so at its top
- `hunters_atlas/source/build`: the build script, detailed notes and a patch with every change to his files

[What each version added](CHANGELOG.md)

## Credits

- **MikeTat1988 and contributors**: made [Hunter's Atlas](https://github.com/MikeTat1988/HuntersAtlas), which this mod is based on. The background, the icons, some data files and much of the code are from it. The maps were redrawn for this mod from the game's data
- **Filipe Ramos (u/Dibilowas)**: the look of the redrawn maps and the layout of the world map are inspired by the "Bloodborne World Map"
- **Supermedo and contributors**: [bbport](https://github.com/Supermedo/bloodborne_pc), the port Hunter's Atlas was first made for
- **Awaken**: [Lantern Engine](https://github.com/Awakenchan/LanternEngine)
- **crosire**: [ReShade](https://reshade.me)
- **Omar Cornut and contributors**: [Dear ImGui](https://github.com/ocornut/imgui)

**Licence:** the code is GPL-2.0-or-later, see [LICENSE](LICENSE).
