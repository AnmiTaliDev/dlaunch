# dlaunch

Launcher for Doom source ports.

## Dependencies

- C11 compiler (GCC or Clang)
- Meson 1.0 or newer and Ninja
- pkg-config
- SDL3 3.4 or newer
- SDL3_ttf 3.2 or newer
- curl at run time, for downloads from idgames

## Build

```sh
meson setup build
meson compile -C build
sudo meson install -C build
```

To run from the build tree without installing, start `build/dlaunch` from the source checkout. Fonts are found in `assets/fonts` next to the build directory, in `share/dlaunch/fonts` of the install prefix, or in the directory set by `DLAUNCH_FONT_DIR`. License texts shown in Settings are read from the `licenses` directory next to the fonts directory.

## Portable install

A build installed with `meson install --prefix <dir>` into a directory outside `/usr`, `/opt`, `/nix`, `/app`, `/snap` and `~/.local` can be archived and run from anywhere. On first start dlaunch offers to install itself for the current user: the program goes to `~/.local/bin`, fonts and licenses to `~/.local/share/dlaunch`, and the icon and desktop entry to `~/.local/share`. The offer is not shown for package manager installs or when started from a build directory. After Skip, it stays available in Settings. Linux only.

## AppImage

Each release on GitHub includes an x86_64 AppImage. It is built on Ubuntu 22.04 with SDL3 and SDL3_ttf bundled and needs glibc 2.35 or newer. FreeType, HarfBuzz and curl are taken from the system. The install offer is not shown when running from the AppImage.

To build one locally, with SDL3, SDL3_ttf, Meson and curl installed:

```sh
packaging/appimage.sh 0.1.0 appimage
```

The script downloads linuxdeploy into the work directory and writes `dlaunch-0.1.0-x86_64.AppImage` there.

## Source ports

On first start dlaunch searches `PATH` for known ports. Other executables can be added on the Ports tab. Each port belongs to a family that decides which flags are passed.

| Family | Ports | Saves | Compatibility | Level statistics |
|---|---|---|---|---|
| GZDoom | GZDoom, UZDoom, LZDoom | `-savedir`, load with `-loadgame <file>` | no | no |
| DSDA-Doom | DSDA-Doom | `-save`, load with `-loadgame <slot>` | `-complevel` | `-levelstat` |
| Woof | Woof!, Nugget Doom | `-save`, load from the game menu | `-complevel` | `-levelstat` |
| Chocolate | Chocolate Doom, Crispy Doom | `-savedir`, load with `-loadgame <slot>` | no | no |
| Generic | any other port | port default | no | no |

All families receive `-iwad`, `-file`, `-deh`, `-warp`, `-skill`, `-fast`, `-respawn`, `-nomonsters`, `-record` and `-playdemo`. The GZDoom, DSDA-Doom and Woof families also receive `-shotdir` pointing to the `screenshots` folder of the profile.

## IWADs and mods

IWADs are searched in `DOOMWADDIR`, `DOOMWADPATH`, `$XDG_DATA_HOME/games/doom`, `/usr/local/share/games/doom`, `/usr/share/games/doom`, `/usr/local/share/doom`, `/usr/share/doom` in Steam libraries (including the ones listed in `libraryfolders.vdf`) and in `~/GOG Games`, where folders of games with Doom, Heretic, Hexen, Strife, Hacx or Chex in the name are searched up to three levels deep, and in folders added on the IWADs & mods tab. The start map list is read from the map lumps of the IWAD, of enabled WAD files and from `maps/*.wad` entries in PK3 and ZIP files.

Files dropped on the window are added to the selected profile. A dropped IWAD replaces the profile IWAD.

## Profiles

A profile can be pinned, which keeps it at the top of the list, and can have tags that the search also matches. The Sort button next to the search cycles between name, last launch and play time.

Export writes a profile to an `.ini` file with the port name, IWAD and file names, options, extra arguments and tags. Play time, saves and the pinned state are not exported. Import creates a new profile and looks the files up by name in the IWAD and mod folders and in downloads from idgames. Files that are not found are counted in the status message and shown as missing in the profile.

## Screenshots

The Media tab shows the demos and screenshots of every profile. Screenshots are read from the `screenshots` folder of the profile and from the profile folder itself, where the Chocolate family writes them. PNG and BMP files get a preview, PCX files are listed without one.

## idgames

The idgames tab searches the [idgames archive](https://www.doomworld.com/idgames/) by file name and folder. The file list (`fullsort.gz`) and the description of each file are downloaded with `curl` from public mirrors and kept in `idgames/` in the data folder. The file list is downloaded again when it is older than seven days or on Update file list. Downloaded archives are unpacked into `downloads/<name>` in the data folder, and their WAD, PK3 and DEH files can be added to the selected profile.

## Gamepad

A connected gamepad can switch tabs with LB and RB, select profiles with the D-pad, start the game with A or Start and go back with B. The full list is in Settings.

## Data

Settings and profiles are stored in `$XDG_DATA_HOME/dlaunch` (`~/.local/share/dlaunch` by default). Each profile has its own folder with `profile.ini`, `saves/`, `demos/`, `screenshots/` and the last `levelstat.txt`. The game runs with the profile folder as its working directory. The window size, position and maximized state are kept in `dlaunch.ini`.

## Acknowledgments

- [IBM Plex Sans](https://github.com/IBM/plex), [JetBrains Mono](https://github.com/JetBrains/JetBrainsMono) and [Pixelify Sans](https://github.com/eifetx/Pixelify-Sans), distributed under the SIL Open Font License 1.1.
- [SDL](https://libsdl.org) and [SDL_ttf](https://github.com/libsdl-org/SDL_ttf) under the zlib license, [FreeType](https://freetype.org) under the FreeType License and [HarfBuzz](https://github.com/harfbuzz/harfbuzz) under the Old MIT license, used through SDL_ttf.

License texts are in `assets/licenses`.

## License

GPL-3.0-or-later. See [LICENSE](LICENSE).
