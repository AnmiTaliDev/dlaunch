# dlaunch

Launcher for Doom source ports.

## Dependencies

- C11 compiler (GCC or Clang)
- CMake 3.20 or newer
- SDL3 3.2 or newer
- SDL3_ttf 3.2 or newer

## Build

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
sudo cmake --install build
```

To run from the build tree without installing, start `build/dlaunch` from the source checkout. Fonts are found in `assets/fonts` next to the build directory, in `share/dlaunch/fonts` of the install prefix, or in the directory set by `DLAUNCH_FONT_DIR`. License texts shown in Settings are read from the `licenses` directory next to the fonts directory.

## Source ports

On first start dlaunch searches `PATH` for known ports. Other executables can be added on the Ports tab. Each port belongs to a family that decides which flags are passed.

| Family | Ports | Saves | Compatibility | Level statistics |
|---|---|---|---|---|
| GZDoom | GZDoom, UZDoom, LZDoom | `-savedir`, load with `-loadgame <file>` | no | no |
| DSDA-Doom | DSDA-Doom | `-save`, load with `-loadgame <slot>` | `-complevel` | `-levelstat` |
| Woof | Woof!, Nugget Doom | `-save`, load from the game menu | `-complevel` | `-levelstat` |
| Chocolate | Chocolate Doom, Crispy Doom | `-savedir`, load with `-loadgame <slot>` | no | no |
| Generic | any other port | port default | no | no |

All families receive `-iwad`, `-file`, `-deh`, `-warp`, `-skill`, `-fast`, `-respawn`, `-nomonsters`, `-record` and `-playdemo`.

## IWADs and mods

IWADs are searched in `DOOMWADDIR`, `DOOMWADPATH`, `$XDG_DATA_HOME/games/doom`, `/usr/local/share/games/doom`, `/usr/share/games/doom`, `/usr/local/share/doom`, `/usr/share/doom` and in folders added on the IWADs & mods tab. The start map list is read from the map lumps of the IWAD, of enabled WAD files and from `maps/*.wad` entries in PK3 and ZIP files.

Files dropped on the window are added to the selected profile. A dropped IWAD replaces the profile IWAD.

## Data

Settings and profiles are stored in `$XDG_DATA_HOME/dlaunch` (`~/.local/share/dlaunch` by default). Each profile has its own folder with `profile.ini`, `saves/`, `demos/` and the last `levelstat.txt`. The game runs with the profile folder as its working directory.

## Acknowledgments

- [IBM Plex Sans](https://github.com/IBM/plex), [JetBrains Mono](https://github.com/JetBrains/JetBrainsMono) and [Pixelify Sans](https://github.com/eifetx/Pixelify-Sans), distributed under the SIL Open Font License 1.1.
- [SDL](https://libsdl.org) and [SDL_ttf](https://github.com/libsdl-org/SDL_ttf) under the zlib license, [FreeType](https://freetype.org) under the FreeType License and [HarfBuzz](https://github.com/harfbuzz/harfbuzz) under the Old MIT license, used through SDL_ttf.

License texts are in `assets/licenses`.

## License

GPL-3.0-or-later. See [LICENSE](LICENSE).
