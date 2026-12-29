# Hunter's Atlas for Lantern Engine

**[Hunter's Atlas](https://github.com/MikeTat1988/HuntersAtlas) was made by MikeTat1988.** This folder is an add-on that puts his map into current versions of Lantern Engine. It is not an official version, and problems with it should not be reported to him.

The rest of this repository is his, unchanged apart from a note at the top of the main README. What each version added is in [CHANGELOG.md](CHANGELOG.md); every version also has a tag (`lantern-v...`).

## What is in here

| Folder | What it is |
| --- | --- |
| `hunters_atlas` | The maps, pictures and settings, and in `source` the code |
| `hunters_atlas/source/lantern` | New: the ReShade add-on that runs the map in Lantern Engine |
| `hunters_atlas/source/compact`, `atlas2`, `native` | MikeTat1988's code with our changes. Each changed file says so at its top |
| `hunters_atlas/source/build` | The build script, the detailed notes and a patch with every change to his files |
| `hunters_atlas_lantern` | What ReShade loads, with instructions in `READ ME FIRST.txt` |

The built add-on, `hunters_atlas.addon64`, is not in the repository. Build it with `hunters_atlas/source/build/build.sh` (GCC, MinGW-w64) and put it into `hunters_atlas_lantern`.

## You need

- Bloodborne 1.09 (CUSA00207)
- Lantern Engine. Made and tested on 0.9.44-beta.1
- [ReShade 6.9.1 with full add-on support](https://reshade.me)
- Offline play. This was not made or tested for online play

## Credits

- **MikeTat1988 and contributors**: [Hunter's Atlas](https://github.com/MikeTat1988/HuntersAtlas), the maps, the art and the code
- **Filipe Ramos (u/Dibilowas)**: the "Bloodborne World Map", which the look of the redrawn maps and the layout of the world map are modelled on
- **Supermedo and contributors**: [bbport](https://github.com/Supermedo/bloodborne_pc)
- **Awaken**: [Lantern Engine](https://github.com/Awakenchan/LanternEngine)
- **crosire**: [ReShade](https://reshade.me)
- **Omar Cornut and contributors**: [Dear ImGui](https://github.com/ocornut/imgui)

**AI disclosure:** the add-on, the changes to the map, the redrawn maps and these texts were made with an AI (Claude, by Anthropic).

**Licence:** the code is GPL-2.0-or-later, see [LICENSE](../LICENSE). The maps and pictures are MikeTat1988's.
