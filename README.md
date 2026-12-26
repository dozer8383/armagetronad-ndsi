# Armagetron Advanced for the Nintendo DSi

### Full disclosure, this is entirely vibecoded. If you don't like that, that's okay, I'm not sure I like it that much either

This is an unofficial, work-in-progress port of [Armagetron Advanced](https://www.armagetronad.org/),
the 3D light cycle game, to the Nintendo DSi. It is a fork of the
[upstream repository](https://gitlab.com/armagetronad/armagetronad) and not made or supported by the
Armagetron Advanced team; please report problems with the DSi version here, not there.

The original README follows [below](#armagetron-advanced).

## What works

- Local games against AI players
- Online play on the regular internet servers, with server browser and bookmarks
- Speed, rubber and brake meters on the bottom screen, and a touch keyboard for text and chat
- Sound effects

Known limits:

- **DSi mode only.** It needs the DSi's 16 MB of RAM, so it can't run on a DS or DS Lite.
- **Speed:** about 27 fps on average in the last online measurement on a real DSi, less when many
  cycles are close together.
- **Servers with custom maps don't work yet:** the DSi version can't download maps, so joining one ends
  with "Map load failure".
- No music, and simpler graphics than on the PC: no sky, no floor reflections, no texture filtering.

## Running it

Download `armagetronad-dsi.nds` from the
[releases](https://github.com/dozer8383/armagetronad-ndsi/releases), or [build it](#building-it). Copy it
to the SD card of a DSi that can run homebrew, and start it with a loader that runs it in DSi mode with
access to the SD card. Settings are saved in `/data/armagetronad` on the card.

For online play, set up your Wi-Fi in the DSi's system settings first. WPA2 networks have to be saved
in one of the advanced connections (4 to 6).

| Button | In the game |
|---|---|
| Left, L, Y | Turn left |
| Right, R, A | Turn right |
| Down, B | Brake |
| Up | Look back |
| X | Change the camera |
| Select | Player list |
| Start | Menu |

These are the defaults; they can be changed in the menu. For a fast U-turn, press two buttons for the
same direction.

## Building it

This has been tested on Arch Linux only. You need:

- [BlocksDS](https://blocksds.skylyrac.net/docs/) 2.0.2
- What the PC version needs (see [below](#developer-documentation)), including the Boost headers in
  `/usr/include/boost`
- Python 3, CMake, curl, ImageMagick 7 and FFmpeg

```sh
export BLOCKSDS=/opt/blocksds/core WONDERFUL_TOOLCHAIN=/opt/wonderful

# 1. The PC version: the DSi build uses its generated files and game data
./bootstrap.sh
mkdir -p build-host
(cd build-host && ../configure --disable-sysinstall --disable-useradd --disable-etc \
    --disable-desktop --disable-initscripts --disable-uninstall --disable-games &&
    make -j$(nproc))

# 2. Libraries for the DSi (downloads libxml2, protobuf and DSWiFi) and network messages
ds-port/tools/build_deps.sh
ds-port/tools/genproto.sh

# 3. The ROM: ds-port/game/armagetronad-dsi.nds
make -C ds-port/game DEBUG=1 -j$(nproc)
```

Keep `DEBUG=1`: only that build has been tested on a real DSi, and without it the game takes much longer
to start.

The port's own code is in `ds-port/` and in `src/render/rNDS*`; changes to shared code are inside
`#ifdef __NDS__`. [PORTING.txt](ds-port/PORTING.txt) has notes on each part, and
[HANDOFF.md](ds-port/HANDOFF.md) is the detailed working log.

The game is licensed under the GNU GPL, version 2 or later; see [COPYING.txt](COPYING.txt).

---

# Armagetron Advanced

## Easy Installation Instructions

You may have just stumbled here into this git repository by accident and just want to play the game. 
If that is the case, you do not need to bother with the source code here. 
The easiest ways to get the game running are over 
[Steam, it is called Retrocycles there](https://store.steampowered.com/app/1306180/Retrocycles/) and 
[Itch.io](https://armagetronad.itch.io/armagetronad). Grab current release downloads from [the project website](https://www.armagetronad.org/downloads.php).

There are more installation paths; check them out on [the download archive](https://download.armagetronad.org/docs/install/).

## User Documentation

All the documentation for Armagetron is now in the src/doc/ directory and in HTML.
Starting point is index.html. In source distributions, all these files are in
a homemade template format using the m4 macro language. 

In installed version, the documentation directory is usually located in /usr/local/games/armagetronad.

Better documentation is on our [Wiki](https://wiki.armagetronad.org/index.php?title=PlayingGettingStarted).

## Community

- Most of the activity nowadays is on Discord, use [this invite](https://discord.gg/dcpaauj).
- Much slower: [The Forums](https://forums3.armagetronad.net/).
- In IRC, some of the old guard are in the channel `#armagetron` on the OFTC network. Have patience there, responses can take awhile.

## Developer Documentation

### Unix Systems (Linux, *BSD, macOS)

This project uses autoconf/automake. Run `.\bootstrap.sh` to generate the scripts, then `configure` as appropriate. The most important argument is `--enable-dedicated`, which switches compilation from the default client to the dedicated server.

If you do do not mind opinionated builds, run `./batch/test_builds.sh default`, this makes server and client builds in the `build` subdirectory. Check the script for more options.

Read more on dependencies you may need [Wiki](https://wiki.armagetronad.org/index.php?title=Linux_Development).

### Windows

Too much for this readme, check the [Wiki](https://wiki.armagetronad.org/index.php?title=Windows_Development).

### IDEs

You don't need any specific IDE for development, builds can be done from the command line and you can use whatever editor you like (Exception: Windows, see above). We do have some support to make setup easier:

#### Visual Studio Code/Codium

Check the sample configuration in `.vscode.example/`, the `README.md` in there explains how to activate it.

There is also a `devcontainer` setup that includes everything needed to develop the game [in a separate git](https://gitlab.com/zmanuel/armagetron-advanced-devcontainer). Running the client is probably not possible in there, but it can serve as a playpen for AI coding agents.

## Contributing

This is an open source game, contributions are generally welcome! Read [CONTRIBUTING.md](CONTRIBUTING.md) before jumping in head first.
