# To do: test other ports

Hunter's Wayfinder is made for Lantern Engine. This is the list of other ways to play Bloodborne on PC that it may come to, if people want it. **None of them is supported yet.**

| Port | Runs on | Status |
| --- | --- | --- |
| [Lantern Engine](https://github.com/Awakenchan/LanternEngine) 0.9.44-beta.1 | Windows | Works, this is what it is made and tested on |
| Lantern Engine, other versions | Windows | Not tested |
| [bbport, Supermedo's version](https://github.com/Supermedo/bloodborne_pc) | Windows | Not tested. MikeTat1988's original [Hunter's Atlas](https://github.com/MikeTat1988/HuntersAtlas) supports this one |
| [bbport](https://github.com/deadinside28/bloodborne_pc) | Linux, Windows | Not tested |
| [bbhost](https://github.com/droogie/bbhost) | Windows, Linux | Not tested |
| [Nightwatch Co-op](https://github.com/vladtepes22/NightwatchCoop) | Windows, Linux through Proton | Not tested. The map has only been made for offline play |
| [shadPS4](https://github.com/shadps4-emu/shadPS4) (an emulator) | Windows, Linux, macOS | Not tested |

The add-on finds its way around the game's memory and Lantern Engine's window, so another port will probably need its own version.

## Check for each port

Copy this list for the port being tested. Use a copy of the save.

- [ ] The game starts with the add-on, and `hunters_atlas.log` shows no errors
- [ ] The map opens and closes with Back, M and the Map tile
- [ ] The hunter's position and direction are right
- [ ] Zoom, world map, cursor, levels and turning view work
- [ ] The filter list works, and items that were picked up disappear
- [ ] Gates show the right padlock
- [ ] The map stays closed over menus, shops and cutscenes
- [ ] Lamp travel: only changed in the Hunter's Dream, arrives at the right lamp, refused in fights
- [ ] Find the Maps: the purple glow shows, a map can be taken, and it is still there after a restart
- [ ] The save loads after the add-on is removed
- [ ] The frame rate is the same with and without the add-on
- [ ] Bloodborne game version and region (tested so far: 1.09, CUSA00207)
