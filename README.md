# FearEffectRe

Play the original *Fear Effect* (PlayStation, 2000) on your Windows PC, looking better than it
ever did: sharp at any resolution up to 4K, in widescreen, at 60 frames a second, with
AI-enhanced movies and, if you like, remastered characters.

It is not an emulator: the game itself has been converted to run directly on the PC. You need
your own copy of the game (the four discs of the USA version, as disc image files).

*This project is made by fans. It is not affiliated with or endorsed by the owners of
Fear Effect.*

![The launcher](docs/screenshots/launcher.png)

---

## Contents

- [What you need](#what-you-need)
- [Getting started](#getting-started)
- [The options, one by one](#the-options-one-by-one)
- [Remastered characters](#remastered-characters)
- [Playing: keys and controllers](#playing-keys-and-controllers)
- [Saving](#saving)
- [Something is not right?](#something-is-not-right)
- [Thanks](#thanks)
- [For advanced users](#for-advanced-users)
- [For developers](#for-developers)

---

## What you need

- **Windows 10 or 11.**
- **Fear Effect (USA), all four discs, as disc images.** A disc image is a copy of the disc in
  a file: a `.cue` with its `.bin` files, or an `.iso`. Put the four of them in the same
  folder, named the usual way, for example `Fear Effect (USA) (Disc 1).cue`,
  `Fear Effect (USA) (Disc 2).cue` and so on. The program never comes with any part of the
  game: everything is read from your discs.
- **A graphics card from the last ten years or so.** The AI movie options need a card that
  supports DirectX 12; the best-looking one (SeedVR2) needs an NVIDIA card.

## Getting started

1. Download the latest release and unzip it into any folder.
2. Double-click **`FearEffectRe.exe`**. The launcher opens.
3. Under **Game disc**, press **Browse…** and pick your **disc 1** image.
4. Pick your options (they are explained just below; the defaults are fine to start with).
5. Press **Play**.

Your choices are remembered for next time. When the game asks for another disc, press the key
for it (**F3** for disc 2, **F4** for disc 3, **F5** for disc 4): the other discs are found
automatically next to disc 1.

---

## The options, one by one

Hover the mouse over an option in the launcher for a short explanation.

### Display

| Option | What it does |
|---|---|
| **Resolution** | How sharp the picture is: Original (640×480), 720p, 1080p, 1440p or 4K. Pick your screen's resolution. Characters, objects and text are drawn at that sharpness, not just stretched. |
| **Monitor** | Which screen to play on (only shown when you have more than one). |
| **Fullscreen** | Play in fullscreen instead of a window. You can also switch while playing with **F11** or **Alt+Enter**. |

![Hana on the original (left) and in FearEffectRe at 4K (right)](docs/screenshots/detail.jpg)

*Left: the original picture, enlarged. Right: the same moment drawn at 4K (shown at actual size).*

### Picture

| Option | What it does |
|---|---|
| **Movies** | How the movies and the painted backgrounds behind the action are enlarged. On the disc they are small, blurry videos. See the choices below. |
| **Widescreen** | Fills a widescreen TV or monitor. The game already shows a wide picture with black bands above and below; this removes the bands. Menus stay in the original shape. |
| **Smooth 60 fps** | The game normally shows 30 pictures a second. This adds a picture in between each two, so movement looks twice as smooth. The picture appears 1/60 of a second later, which you are unlikely to notice. |

**The Movies choices**

- **Original** shows the movies as they are on the disc (blocky on a big screen).
- **AI upscale – fast** sharpens them with AI while you play. Works on most graphics cards.
- **AI upscale – high** uses a much better but slower AI. The first time each picture is shown
  it can make the game stutter; after that it is kept and shown instantly. To avoid the
  stutter, press **Build HD cache…** once: it prepares every movie of all four discs ahead of
  time. Expect about an hour per disc on a fast graphics card (disc 1 took 70 minutes on an
  RTX 3090), so four to five hours for all four, and about 1 GB of disk space per disc. You
  can stop it and carry on later. The time it shows while working is only a rough guess,
  especially at the start of each disc.
- **SeedVR2 – best quality** gives the best-looking, steadiest, cleanest movies, but it is far too slow to run
  while you play, so it only shows movies that were prepared beforehand. Choose it, then
  press **Build HD cache…** (the launcher offers to install SeedVR2 the first time). Preparing
  all four discs takes about two days on a fast NVIDIA card and about 4 GB of space. Until a
  movie is prepared, it is shown as the original.

**Skip the wait: download the prepared movies.** Press **Download HD movies…** in the launcher:
it gets the file for the Video choice (high, or SeedVR2 when that is chosen). Or download them
by hand and put them in a folder called `hdcache` next to `FearEffectRe.exe`:

- [`hdcache.vpack`](https://drive.google.com/file/d/1uETa86cDzfo9x_5jqYEnUxlMXWbfZa_5/view?usp=sharing)
  for **AI upscale – high** (1.2 GB)
- [`seedvr2.vpack`](https://drive.google.com/file/d/1TJpR2ChGlWLUKFdza4UcWvlQYSFzXwGf/view?usp=sharing)
  for **SeedVR2 – best quality** (4.1 GB)

Playing prepared movies only decodes video, so SeedVR2 then works on any graphics card, not
only NVIDIA. `FearEffectRe - --check-hd-cache` tells you if a download is damaged.

![Gameplay on the original](docs/screenshots/gameplay-original.jpg)

*The original: a wide picture inside black bands, with blocky backgrounds.*

![Gameplay in FearEffectRe](docs/screenshots/gameplay-feareffectre.jpg)

*FearEffectRe: widescreen, 4K, AI-enhanced background ("AI upscale – high").*

| Original | AI upscale – high | SeedVR2 – best quality |
|---|---|---|
| ![The hangar, original](docs/screenshots/hangar-original.jpg) | ![The hangar, AI upscale – high](docs/screenshots/hangar-ai.jpg) | ![The hangar, SeedVR2](docs/screenshots/hangar-seedvr2.jpg) |

Watch the three side by side in motion (4K videos):

| Intro movie | Opening cutscene |
|---|---|
| [![Intro movie: original, best and SeedVR2](https://img.youtube.com/vi/nXTX44fFRds/hqdefault.jpg)](https://youtu.be/nXTX44fFRds) | [![Opening cutscene: original, best and SeedVR2](https://img.youtube.com/vi/PY5YANKhIxA/hqdefault.jpg)](https://youtu.be/PY5YANKhIxA) |

### Characters

| Option | What it does |
|---|---|
| **Remastered characters** | Replaces the characters, weapons and some objects with new, detailed models. Needs a free download: see [Remastered characters](#remastered-characters) below. |
| **Install asset pack…** | Installs that download. |
| **Get the models** | Opens the page where the download is. |

### Controls

| Option | What it does |
|---|---|
| **Modern movement** | The original game has "tank controls": up walks forward, left and right turn on the spot. With this on, you simply push toward where you want to go *on the screen*, and the character turns and walks that way, whatever the camera angle. |
| **Buttons and keys…** | Change which keys and controller buttons do what. |

![Walking toward the camera with modern movement](docs/screenshots/modern-movement.jpg)

Modern movement has been tested in the first area of disc 1. Menus keep the normal controls,
and wherever it cannot work out the camera, the original controls are used.

### Cheats

| Option | What it does |
|---|---|
| **Infinite health** | Your health never goes down. |
| **Infinite ammo** | Your spare ammunition never runs out (you still reload when a clip is empty). |
| **More cheats…** | Nearly 200 more cheats: weapons and items for each character, stop time, no fear and others. Tick the ones you want, or type in **Find** to search. The first time, it offers to download the cheat list. |

Some cheats can make the game misbehave; if that happens, turn them off again.

---

## Remastered characters

![The original Hana (left) and the remastered one (right)](docs/screenshots/remastered-characters.jpg)

*The original Hana (left) and the remastered one (right), with a soft shadow on the floor. Both at 4K, shown at actual size.*

The [Fear Effect Remaster](https://feremaster.us/downloads) project, a group of fans, remade
the characters, weapons and some objects of the game in much more detail. FearEffectRe can show
their models in place of the originals. The characters still move exactly as in the game: only
their look changes. They get smooth edges, cartoon-style shading and outlines, and a soft
shadow on the floor.

Their models are not included here: they are that project's work, so you download them from
them, for free.

**How to set it up (once):**

1. In the launcher, click **Get the models**. It opens the Fear Effect Remaster download page.
2. Download the **Fear Effect** asset pack (a file named like `fe1-assets-….7z`, about 15 GB).
3. Back in the launcher, press **Install asset pack…** and choose the file you downloaded.
4. A window shows the progress (about five minutes). It takes only what is needed out of the
   download (under 100 MB once installed, in a `remaster` folder next to the program) and then
   **deletes the big download** to give you the space back. If anything goes wrong, the
   download is kept.
5. Tick **Remastered characters** and press **Play**.

Good to know:

- It needs the normal graphics-card drawing (the default); with a very old graphics card it
  stays off.
- The first time a character appears, its new model takes a moment to load and the original is
  shown meanwhile.
- With **Smooth 60 fps**, the characters also move smoothly while the camera pans across a
  background.

---

## Playing: keys and controllers

You can play with the **keyboard**, an **Xbox controller**, or almost any other controller
(PlayStation DualShock 4 or DualSense, USB pads) without extra software.

| PlayStation button | Keyboard | Xbox controller | PlayStation controller |
|---|---|---|---|
| D-pad | Arrow keys or W A S D | D-pad or left stick | D-pad or left stick |
| Cross ✕ | E or Enter | A | Cross |
| Circle ○ | Q or Esc | B | Circle |
| Square □ | F | X | Square |
| Triangle △ | Space | Y | Triangle |
| L1 / R1 | Tab / R | LB / RB | L1 / R1 |
| L2 / R2 | 1 / 4 | LT / RT | L2 / R2 |
| Start / Select | P / Backspace | Start / Back | Options / Share |

**Extra keys while playing**

| Key | What it does |
|---|---|
| **F1** | Fast-forward |
| **F2** – **F5** | Put in disc 1 – 4 (when the game asks for another disc) |
| **F6** | Quick save |
| **F7** | Quick load |
| **F8** / **Shift+F8** | Next / previous quick-save slot (there are nine) |
| **F9** | Change buttons and keys (the game pauses meanwhile) |
| **F11** or **Alt+Enter** | Switch between window and fullscreen |

To change the controls, open **Buttons and keys…** in the launcher (or press **F9** in the
game). Click a box, then press the key or controller button you want for it; right-click a box
to clear it; press **Save**.

## Saving

- **The game's own saves** work as on the PlayStation. The memory card is a folder called
  `saves` next to the program.
- **Quick saves** (**F6** to save, **F7** to load) save the exact moment, anywhere, even where
  the game does not let you. They are kept in the `states` folder, nine slots (**F8** to
  change slot).

---

## Something is not right?

- **The movies look like the original even though I chose SeedVR2.** SeedVR2 only shows movies
  that were prepared with **Build HD cache…**; the others are shown as the original.
- **The game stutters now and then with "AI upscale – high".** Each picture is enhanced the
  first time it is shown. Run **Build HD cache…** once to prepare them all.
- **The remastered characters do not appear.** Check that **Remastered characters** is ticked
  and that the asset pack is installed (see [above](#remastered-characters)).
- **The program says the disc is not Fear Effect (USA).** Only the USA version is supported.
  Make sure you chose the disc 1 image.
- **The sound crackles.** Raise `latency` in `FearEffectRe.ini` (see
  [settings file](#the-settings-file)).
- **A cheat broke something.** Turn it off under **More cheats…** and load a save.

What has been tested: from switching on to the first area of disc 1, about 14 minutes of play,
without crashes. Later parts of the game have not been played through yet; please report
anything you find.

---

## Thanks

- [**project-helix**](https://github.com/iva1nn/project-helix) (MIT licence): the remastered
  characters, their shadows and look fixes, the graphics-card drawing and a fix for one of the
  game's own bugs are based on its work.
- The [**Fear Effect Remaster**](https://feremaster.us) project, for the remastered models.
- [**DuckStation**'s cheat database](https://github.com/duckstation/chtdb), for the extra cheats.
- [**Real-ESRGAN**](https://github.com/xinntao/Real-ESRGAN) and **SeedVR2**, the AI models
  behind the movie enhancement.

---

## For advanced users

### The settings file

Everything is kept in `FearEffectRe.ini` next to the program, which you can also edit with
Notepad. For example:

```ini
[keyboard]
cross=E, Enter
circle=Q, Esc
[controller]
cross=A, Button2
l2=LT, Button7
deadzone=37
stick_as_dpad=1
analog=0
[audio]
volume=100
mute=0
latency=100
```

- Each PlayStation button (`select` `start` `up` `down` `left` `right` `l1` `r1` `l2` `r2`
  `triangle` `circle` `cross` `square`) takes a list of keys and a list of controller buttons.
- Keys are letters, digits, `Up` `Down` `Left` `Right` `Enter` `Esc` `Space` `Tab`
  `Backspace` `LShift` `RShift` `LCtrl` `RCtrl` `Alt` `Home` `End` `PageUp` `PageDown`
  `Insert` `Delete` `F10` `F12` `Numpad0`–`Numpad9` `Comma` `Period` `Semicolon` `Slash`
  `Minus` `Equals` `LBracket` `RBracket` `Quote` `Backslash`.
- Xbox buttons are `A` `B` `X` `Y` `LB` `RB` `LT` `RT` `Back` `Start` `LS` `RS` `DPadUp`
  `DPadDown` `DPadLeft` `DPadRight`. Other controllers use `Button1`–`Button32` and
  `PovUp` `PovDown` `PovLeft` `PovRight` (the defaults suit a DualShock 4 or DualSense).
- `deadzone`: how far the left stick must move, in percent. `stick_as_dpad=0`: the stick
  does not press the D-pad.
- `analog=1`: the game sees an analog DualShock and reads the stick itself, so a light push
  walks slowly.
- `latency`: how much sound is prepared ahead, in milliseconds (40–340). Lower reacts faster;
  higher is safer on a busy PC.

### RecompLauncher

<a href="https://recomplauncher.com"><picture><source media="(prefers-color-scheme: dark)" srcset="https://recomplauncher.com/assets/press/launcher/badge-light.svg"><img alt="Get it on RecompLauncher" src="https://recomplauncher.com/assets/press/launcher/badge-dark.svg" height="48"></picture></a>

The game can also be installed and started from [RecompLauncher](https://recomplauncher.com).
`recomplauncher.json` (shipped next to `FearEffectRe.exe` in each release) tells it which four
discs to ask for and the options to show. Started from there, the memory card and quick saves
are kept in the launcher's data folder for the game. The remaster asset pack and the AI movies
are still set up from the game's own launcher.

### Command line

The game can be started without the launcher, for shortcuts or scripts:

```sh
FearEffectRe "D:/Games/Fear Effect (USA) (Disc 1).cue" --resolution 1080p --fullscreen \
    --video best --widescreen --smooth --modern --models --infinite-health
```

| Option | Meaning |
|---|---|
| `--resolution 720p\|1080p\|1440p\|4k`, `--fullscreen`, `--display N` | Picture size, fullscreen, which monitor |
| `--scale N` | Draw at exactly N times the original resolution |
| `--video original\|fast\|best\|seedvr2` | How movies are enhanced |
| `--widescreen`, `--smooth`, `--modern`, `--analog` | The options of the same names |
| `--models`, `--models-dir <folder>` | Remastered characters (from another folder) |
| `--install-remaster <pack.7z>` | Install the asset pack (use `-` in place of the disc) |
| `--infinite-health`, `--infinite-ammo` | The two quick cheats |
| `--cheats file.cht`, `--cheat "Name"` | Cheats from a DuckStation cheat file (all, or only those named) |
| `--cd-speed N` | Load faster (2 to 8 times); movies and music still play at normal speed |
| `--volume 0-100`, `--mute`, `--audio-latency MS` | Sound |
| `--disc2 FILE`, `--disc3 FILE`, `--disc4 FILE` | The other discs, when they are not next to disc 1 with the usual names |
| `--saves <folder>`, `--saves none` | Memory card folder, or no memory card |
| `--states <folder>`, `--load-state FILE` | Quick-save folder; start from a quick save |
| `--build-hd-cache`, `--build-seedvr2-cache` | Prepare the AI movies (as the launcher button) |
| `--download-hd-cache best\|seedvr2` | Download the prepared movies (as the launcher button; use `-` in place of the disc) |
| `--check-hd-cache` | Check the prepared movies for damage |
| `--verify-disc` | Check your four disc images against known good copies |
| `--software-renderer` | Draw on the processor instead of the graphics card (slow at high resolutions) |
| `--no-game-fixes` | Turn off the fix for one of the game's own bugs (see below) |
| `--record FILE`, `--replay FILE` | Record your controller input, and play it back exactly |

Cheat files may use codes 80, 30, 90, 10, 11, 20, 21, D0–D3 and E0–E3; cheats with other codes
are skipped.

### Fixes for the game's own bugs

The game's movie decoder can be asked to continue a picture it has already finished, writing
over memory it no longer owns. FearEffectRe stops that from happening (a fix found by
project-helix). `--no-game-fixes` turns it off.

---

## For developers

### How it works

FearEffectRe is a *static recompilation*: the game's program (MIPS machine code) is translated
into C++ once and compiled for the PC. It runs on a small re-implementation of the PlayStation
(memory, CD drive, graphics chip, sound chip, video decoder and so on) instead of an emulated
processor. Nothing from the game is stored in this repository: the C++ is generated from your
disc image when you build.

The high-resolution picture is drawn with OpenGL 3.3, after the design of project-helix's
renderer: video memory at the render scale is a framebuffer, the game's 4- and 8-bit textures
are read through their palettes in a shader, and 15-bit textures (movies, backgrounds,
AI-enlarged pictures) are read from the high-resolution copy so they keep their detail. The
picture the game itself sees is still drawn at the console's resolution by the CPU.

**Remastered characters** (`src/app/Models.cpp`, `GlRenderer::mesh`, ported from
project-helix's `models.c` and `gpu_hw.c`): the game draws a model part by part (0x80025EDC;
0x80025FF0 for the skin). Each part is recognised by its GPU packets and vertices (the pack's
`.fp` tables) and its matrix kept as a bone. When the GPU's linked list reaches the model's
packets, the whole remodel (`.hm`, or `.hmz` compressed by the installer) is skinned to those
bones, drawn with a depth buffer and 4x multisampling, and the game's own polygons are left out
of the high-resolution picture. The soft shadow flattens the remodel onto the floor under the
game's shadow blob (or, for characters without one, under their feet, with the floor's tilt
from another blob in view). For the 60 fps frames, each remodel's pose is blended with the one
before; where the background movie's camera moves (the pack's `cam_tracks.txt`, and its
`movies\disc*\*.idx` to tell which movie frame is shown), the earlier pose is first carried
into the newer picture's camera.

**Smooth 60 fps** records each picture the game draws (the frame buffer just before the first
3D polygon, then every drawing command after it) and draws it again with each 3D polygon moved
halfway back to the matching polygon of the picture before. When too few polygons match, at a
cut, the game's own picture is shown.

**AI movies**: the movies and backgrounds are 320×160 video on the disc. The fast mode runs a
small Real-ESRGAN model on the graphics card (DirectML); best uses Real-ESRGAN x4plus with a
cache; SeedVR2 3B enlarges frames in groups from its own cache only. Both caches are stored as
H.264 (`hdcache/hdcache.vpack`, `hdcache/seedvr2.vpack`) and decoded with Windows' own decoder;
building them needs `ffmpeg.exe` (from the `ai` folder or the PATH, or downloaded there). A
cache file damaged in the middle is opened read-only and never cut short. See
[tools/ai/README.md](tools/ai/README.md).

**Modern movement** reads the character's facing and the camera from the running game, turns
the character by writing the angle, and hands the game a plain "forward".

**Cheats**: Infinite health and ammo are the game's own cheats (the GameShark codes
`80077810 0002` and `0001`). Cheats that change the game's code (Infinite Ammo, Stop Time, No
Fear) make the changed functions run in the interpreter, which is slower.

### Status

| Part | State |
|---|---|
| Disc images (BIN/CUE, ISO), ISO9660 | Working |
| MIPS to C++ recompiler | Working: 1268 functions, 89,373 instructions; all four discs share one executable |
| Interpreter (fallback and test oracle) | Working |
| BIOS (A0/B0/C0 calls, events, interrupt dispatch) | The calls the game uses |
| Interrupts, DMA, root counters | Working; root counter interrupts are not implemented (the game has not asked for them) |
| CD-ROM controller | Data, streaming and XA audio sectors; disc change |
| MDEC (movies and backgrounds) | Working |
| GPU | OpenGL renderer, or software renderer at 1x to 16x, multithreaded; no dithering, edge rules not pixel-exact |
| Geometry engine (GTE) | All commands; not verified against hardware test vectors |
| SPU | 24 voices, envelopes, XA audio; no reverb, noise or pitch modulation |
| Controller | Digital pad, or DualShock in analog mode, in port 1; no vibration |
| Memory card | Slot 1 as files in `saves/` |
| Overlays loaded from the disc | Run in the interpreter; not recompiled yet |

Not checked yet: sound by ear, saving through the game's menus, the disc change prompts, and
anything past the first area.

### Building

Requires CMake 3.25+, a C++20 compiler, Ninja and Python 3.

```sh
cmake -S . -B build -G Ninja -DFE_DISC_IMAGE="D:/path/Fear Effect (USA) (Disc 1).cue"
cmake --build build
```

Without `FE_DISC_IMAGE` only the interpreter is built. With MinGW, keep the compiler's `bin`
directory on `PATH` when running the programs. For AI upscaling add `-DFE_AI_DIR=<folder>`
pointing at a folder prepared as described in [tools/ai/README.md](tools/ai/README.md); it is
copied next to the program as `ai`.

### Testing without a window

```sh
build/FearEffectRe disc.cue --frames 3000 --input "500:start,1300:start,2000:up*300" --shots out --every 250
```

`--frames N` runs headless for N frames and prints a report. `--input` presses buttons at given
frames (`*n` holds for n frames; with `--analog`, `stick-n` `stick-s` `stick-e` `stick-w` push
the left stick). `--shots` writes a PNG every `--every` frames (`--hd-shots` at the internal
resolution), `--dump` and `--dump-vram` write the last picture and video memory, `--ram dir`
writes main memory next to each screenshot (from frame `--ram-from N`), `--wav` writes the
sound, `--swap frame:disc` changes disc, `--save-state-at frame:file` and
`--load-state-at frame:file` write and load a quick save while running, `--gl-test` runs the
OpenGL path in a hidden window. `--interpreter` runs without the recompiled code; `--log-bios`,
`--log-cd N` and `--log-sio N` trace calls and register accesses. Debug logs:
`FE_DBG_CAMFIX=1` (which movie frame each remodel is drawn over).

```sh
ctest --test-dir build
```

`fe_difftest` runs every recompiled function and the interpreter from the same pseudo-random
registers and memory; both must make the same calls and finish in the same state.

### Layout

- `tools/psxdisc.py` lists and extracts files from a disc image.
- `tools/recomp/` is the recompiler: `mips.py` decodes instructions, `analyze.py` finds
  functions and jump tables, `emit.py` writes the C++.
- `src/core/disc` reads disc images. `src/core/psx` is the machine: memory, interpreter, BIOS,
  CD-ROM, GPU, GTE, MDEC, SPU and the other hardware. `src/core/recomp/Runtime.h` is what
  generated code is written against.
- `src/app` is the program: the launcher, the window, the OpenGL renderer, the remastered
  characters and their installer, the AI upscaler, modern controls and the headless runner.
- `third_party/helix` holds project-helix's `mlook.c` (MIT). `tests` holds the differential
  test.

### How the recompiled code runs

Each guest function is a C++ function taking the CPU state. Branches inside a function are
gotos, delay slots are folded into their branch, direct calls are C++ calls, and `jalr`, BIOS
vectors and unresolved jumps go through a dispatcher that falls back to the interpreter for
code that was not recompiled. Cycles are charged per straight-line block; when a time slice
runs out the machine advances hardware and delivers interrupts. An interrupt saves the CPU
state, runs the game's handler to `ReturnFromException`, and restores it.

A function normally returns to the address its caller put in `ra`. The game's movie bitstream
decoder is hand-written and uses `ra` as a continuation; when a call comes back at a different
address the interpreter carries on from there until execution reaches the call site's return
address.

Known simplifications: load delay slots and arithmetic overflow traps are not modelled (the
executable was scanned and does not depend on load delays), every instruction costs two
cycles, and `longjmp` is not supported.

Quick saves have to cope with the guest's calls living on the host's C++ stack. A state is
taken only where the whole guest state is in the machine: at the start of a straight-line
block when its time slice runs out, outside interrupt handlers and BIOS event callbacks.
Loading throws an exception that unwinds every host frame, restores the machine, and starts the
interpreter at the saved `pc`; it hands over to recompiled code at the next call. A run that
loads a state continues frame for frame like the run that saved it.
