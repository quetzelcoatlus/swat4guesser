# swat4guesser

Renders pictures from SWAT 4 map files and turns them into a browser guessing game: you see a frame, pick the map and
drop a pin where it was taken.

- **`s4g`**: a C program that reads the game's own packages (`.s4m`, `.usx`, `.utx`, `.u`) and renders them with OpenGL.
- **The web game**: plain HTML, CSS and JavaScript, with an optional online leaderboard.

**No SWAT 4 content is included.** You need your own copy of the game. The game frames are not included either, because
they are made from that content; you generate them yourself with the steps below.

## Quick start

Everything from the sources to a running game, with a new random set of frames. You need the tools listed under
[Requirements](#requirements). Run this from the folder with this README, with the path to your own copy of SWAT 4.

Windows (PowerShell):

```powershell
$env:Path = "C:\msys64\ucrt64\bin;$env:Path"         # only if your compiler comes from MSYS2
$env:S4G_CONTENT = "D:\Games\SWAT 4\Content"         # your copy of the game

cmake -S . -B build -G Ninja                         # compile the renderer
cmake --build build
node tools/build_game.mjs --seed (Get-Random)        # render all maps, 5 to 10 minutes
node tools/serve.mjs                                 # start the web game
```

Linux:

```sh
export S4G_CONTENT="/path/to/SWAT 4/Content"         # your copy of the game

cmake -S . -B build -G Ninja                         # compile the renderer
cmake --build build
node tools/build_game.mjs --seed $RANDOM             # render all maps
node tools/serve.mjs                                 # start the web game
```

Then open <http://localhost:8080>. Ctrl+C stops the server. To play again later, only the last command is needed.

The rest of this file explains each step and its options.

## Requirements

- Windows or Linux, with OpenGL 3.3. macOS has not been tried.
- A C11 compiler, CMake 3.20 or newer, and a build tool such as Ninja or Make. It does not matter where they come from.
- [Node.js](https://nodejs.org) 22.13 or newer, for the scripts in `tools/`. There are no npm packages to install.
- The files of an installed copy of SWAT 4.

Tested with GCC 16 from MSYS2 (UCRT64) on Windows 11, and with GCC 13 on Ubuntu 24.04 (under WSL, with software
rendering). Visual Studio and Clang have not been tried.

GLFW, glad and stb are included in `third_party/`. On Linux, GLFW also needs the X11 and Wayland development packages.

## 1. Compile

If you do not have the tools yet, these are two ways to get them:

```sh
# Ubuntu or Debian
sudo apt install gcc cmake ninja-build pkg-config xorg-dev libwayland-dev libxkbcommon-dev

# Windows, in the UCRT64 terminal of MSYS2 (https://www.msys2.org)
pacman -S --needed mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-cmake mingw-w64-ucrt-x86_64-ninja
```

Then, from the folder with this README:

```sh
cmake -S . -B build -G Ninja
cmake --build build
```

Leave out `-G Ninja` to use the default build tool of your system. The scripts expect the program at `build/s4g`, or
`build/s4g.exe` on Windows. To check that OpenGL works, without any game files:

```sh
build/s4g --smoke --out smoke.png
```

The result is a picture in one plain colour. On Linux without a screen, start the program through `xvfb-run -a`.

## 2. Point it at your game

The program needs the `Content` folder of your SWAT 4 installation, the one that contains `Maps`, `StaticMeshes`,
`Textures`, `System` and `Classes`. It only reads from it.

- `s4g` takes the folder with `--content`.
- The scripts in `tools/` read it from the `S4G_CONTENT` environment variable. If that is not set, they look for
  `SWAT4/Content` inside this folder, which git ignores.

Change the path to match your installation:

```sh
# Windows PowerShell
$env:S4G_CONTENT = "D:\Games\SWAT 4\Content"

# Linux
export S4G_CONTENT="/path/to/SWAT 4/Content"
```

## 3. Render single pictures

These are for PowerShell. On Linux, write `build/s4g` and `"$S4G_CONTENT"`; the rest is the same.

```powershell
# from a player start; another --seed gives another one
build\s4g --content $env:S4G_CONTENT --map Maps/MP-Hotel.s4m --seed 3 --out hotel.png

# the whole map from above
build\s4g --content $env:S4G_CONTENT --map Maps/MP-Hotel.s4m --camera overview --out overview.png

# an exact position and direction
build\s4g --content $env:S4G_CONTENT --map Maps/MP-Hospital.s4m --pos "-384,-800,-12" --look-yaw 270 --out hospital.png

# one mesh out of a mesh package
build\s4g --content $env:S4G_CONTENT --map StaticMeshes/Hotel_sm.usx --out mesh.png
```

| Option | Meaning |
| --- | --- |
| `--out FILE` | `.png` or `.jpg`. Without it, a numbered file in `renders/` |
| `--width`, `--height` | Picture size, default 1280 x 720 |
| `--camera MODE` | `spawn` (default), `editor` (views saved by the level designers) or `overview` |
| `--seed N` | Which spawn or editor view to use |
| `--pos "X,Y,Z"` | Eye position in game units; use with `--look-yaw` and `--look-pitch` |
| `--fov DEG` | Horizontal field of view, default 85 |
| `--exposure X`, `--display B,C,G` | Brightness controls |
| `--game DIR --frames N` | Guess frames, floor plans and `map.json` for one map |
| `--list-exports` | What is inside a package |

`s4g --help` lists everything.

`node tools/gallery.mjs 8 MP-Hotel.s4m` renders a set of views of a map and an `index.html` to browse them, in
`renders/gallery`.

## 4. Build and play the game

```powershell
node tools/build_game.mjs     # renders all maps into web/frontend/data
node tools/serve.mjs          # then open http://localhost:8080
```

With the original game's 17 locations this makes 510 frames, about 61 MB, and takes 5 to 10
minutes with a graphics card. Without one it took 15 minutes on a PC with 8 threads. Colours can differ slightly between
graphics drivers.

| Option of `build_game.mjs` | Meaning |
| --- | --- |
| `--frames N` | Frames per map, default 30 |
| `--seed N` | Another number gives a different set of frames |
| `--jobs N` | Maps rendered at the same time, default 3 |
| `--only Hotel,DNA` | Only these maps. `web/frontend/data` will then contain nothing else, and a round needs at least 5 maps |

The local server includes the leaderboard. Its scores are kept in `build/`.

To put the game online, see [docs/IMPLEMENTATION.md](docs/IMPLEMENTATION.md#publishing-on-cloudflare-pages).

## Layout

The renderer runs on your computer and writes pictures. The web game only shows them, so the two share nothing but the
files in `web/frontend/data`.

| Folder | Contents |
| --- | --- |
| `renderer` | The C program `s4g` |
| `renderer/unreal` | Reads the game's files: packages, objects, meshes, levels. No OpenGL |
| `renderer/scene` | Turns a level into lit triangles with materials |
| `renderer/graphics` | OpenGL: context, textures, drawing, and writing picture files |
| `renderer/game_export` | Picks the guess spots and writes frames, floor plans and `map.json` |
| `renderer/commands` | The other things `s4g` can do: single pictures and package listings |
| `web/frontend` | The game in the browser; `js/main.js` is the start |
| `web/backend` | The leaderboard server |
| `tools` | Scripts to build, serve, pack and check |
| `third_party` | Included libraries, see [third_party/README.md](third_party/README.md) |
| `docs` | How it works, and publishing |

## Known gaps

No specular highlights, bump mapping, reflections, fog, particles or animated meshes.

SWAT 4 is a trademark of its owner. This project is not affiliated with or endorsed by the makers of the game.
