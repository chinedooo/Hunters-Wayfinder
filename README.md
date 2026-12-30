# Hunter's Wayfinder

A full map for Bloodborne on PC. Lantern Engine is the first version supported; [other ports](#to-do-other-ports) are still to be tested.

**[Download the latest release](https://github.com/chinedooo/Hunters-Wayfinder/releases/latest)**. It is complete: ReShade is included.

**Based on [Hunter's Atlas](https://github.com/MikeTat1988/HuntersAtlas) by MikeTat1988. The maps were redrawn for this mod from the game's data.** The background, the icons, some data files and much of the code are his.

This add-on runs in current versions of Lantern Engine and can turn the map to match the way your hunter is facing. On the redrawn maps, every level has its own colour, stairs and ramps are marked, and places you can't reach are gone. Zoom out, and they join into one world map.

![The world map](images/world-map.jpg)

## Two versions: pick one

- **Hunters-Wayfinder-for-Lantern-1.0**: an area shows on the map once you have lit one of its lamps
- **Hunters-Wayfinder-for-Lantern-1.0-Find-the-Maps**: each area's map lies somewhere in the area, off the main path, and glows purple. Find it and press A to take it. Until then the area is only a dark smudge. If you beat the area's main boss first, its map opens too

![Find the Maps: a map glows purple](images/map-to-find.jpg)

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

**When it won't let you travel**, so it can't be used to escape:

- **Boss fights:** while a boss's health bar is on the screen
- **Enemies after you:** while an enemy within 40 metres is fighting you. Enemies that haven't noticed you, that are fighting something else, or that are further away don't count. Kill it or get away from it, and you can travel again
- **A hostile hunter waiting at the lamp:** the Grand Cathedral while the Bloody Crow or a hostile Eileen is there, and the Tomb of Oedon while Henryk is there. Otherwise you would arrive in the middle of a fight you can't leave. Once they are gone, the lamp works again
- **A lamp you can't use:** one you haven't lit, or one that is out of use at that point in the story
- **Not in control:** while you are dead, or while a menu, shop, question or cutscene of the game is open

The map tells you why when you try. The game's own lamps are never blocked by the map.

The map changes no game files. It only reads the game's memory, with two exceptions that call the game's own functions: lamp travel, and taking a map in the Find the Maps version, which is noted in your save.

## Pictures

**Find the Maps: a map taken**

![Find the Maps: a map taken](images/map-found.jpg)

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
- [ReShade](https://reshade.me) 6.9.1 is included, unmodified. You don't need to download it
- Offline play. This was not made or tested for online play

## Install

Close the game and Lantern Engine first.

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

**To remove it:** clear the Extra variables line, then delete the two folders.

**Your save:** Removing the mod does not harm your save, and that includes Find the Maps. A map you find is only a small mark in the save that the game itself never uses. Tested on Lantern Engine: a save with found maps loaded and saved normally without the mod, and the finds were still there when the mod was put back.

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
- In the pause menu, use the Map tile: Back and M only open the map while you are playing. If one of the game's menus opens while the map is up, the map closes
- A Lantern Engine update could stop the map from working until this is updated
- If the map doesn't open, look in hunters_atlas\hunters_atlas.log
- If the game doesn't start, clear the Extra variables line

## If your antivirus warns you

Some virus scanners may flag `hunters_atlas.addon64`. On VirusTotal the same file was scanned twice: the first time no scanner flagged it, the second time only Microsoft's did, as "Wacatac.C!ml" ([current result](https://www.virustotal.com/gui/file/041b83e03eb4acb21f66b08ee5b2be8fb37f7d1503cf3a337e432109f852e675)). Windows' own antivirus found nothing on my PC.

I believe this is a false alarm. To show the map, the add-on reads the running game's memory and connects itself to Lantern's controller and keyboard functions. Scanners can find that suspicious, and the file is new and has no paid signature.

You don't have to take my word for it:

- All of the source code is here, and GitHub builds the add-on from it. The [build log](https://github.com/chinedooo/Hunters-Wayfinder/actions/workflows/build.yml) is public
- With the same version of the compiler and the same headers you get the same file, byte for byte. See [Building](#building)
- To check that your download was built here, use the [GitHub CLI](https://cli.github.com): `gh attestation verify hunters_atlas.addon64 --repo chinedooo/Hunters-Wayfinder`

## Building

You only need this if you want to change the code: the built add-on is in the release, and in `hunters_atlas_lantern`. GitHub builds it from this source and checks that both are the same file. To build it, run `hunters_atlas/source/build/build-msvc.cmd` with Microsoft's compiler (Visual Studio 2022, 64-bit). [build.yml](.github/workflows/build.yml) shows the headers it needs and how GitHub runs it. `build.sh` builds it with GCC instead, but more scanners flag files made that way. The files and folders still carry the name of the original, `hunters_atlas`.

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
