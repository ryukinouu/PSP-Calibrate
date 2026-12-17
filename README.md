# PSP-Calibrate

A fix for a drifting analog stick on the PSP, done by the PSP itself. A small plugin corrects the
stick in every game: it is calibrated once on the PSP, and from then on the PSP runs the
correction by itself whenever the plugin is switched on, with no cable and no computer. A
calibration app on the PSP measures the stick and shows it, and a program for Windows, Linux and
macOS installs both, switches the plugin on and off, and adjusts the correction.

Part of Raven Suite, where it is the app called **Calibrate**.

Before version 0.3.0 this was PSP-Recalibrate. A PSP set up then keeps working as it is, and the
program moves it over to the new names (the calibration is kept) when it updates the PSP.

![The calibration app on the PSP, after measuring: the stick as it is (ring), let go from below, where it stays (box), and what games get (amber dot, in the middle)](docs/screenshots/psp-calibrated.png)

| Part | What it is | Where it goes on the memory stick |
|---|---|---|
| The plugin | `calibrate.prx`, for ARK-4 (and PRO or ME) custom firmware | `SEPLUGINS/calibrate/calibrate.prx`, and a line in the plugin list |
| Its settings | `settings.txt`, a short text file written by the calibration app | `SEPLUGINS/calibrate/settings.txt` |
| The calibration app | `EBOOT.PBP`, a homebrew app (Game, Memory Stick, PSP-Calibrate) | `PSP/GAME/Calibrate/EBOOT.PBP` |
| The PC program | `PSP-Calibrate.exe` for Windows 10 / 11, `PSP-Calibrate-linux-x86_64.AppImage` for Linux and `PSP-Calibrate-macos.zip` for macOS (see [Linux and macOS](#linux-and-macos)); the plugin and the app are built into each | Nowhere: it runs on the computer |

It is made for the PSP-3000 with ARK-4. The other models have the same stick and should work the
same; a PSP Go's internal storage (`ef0:`) is looked for by the plugin and the app, but has not
been tried, and a plugin list with no other `ef0:` lines in it gets an `ms0:` line.

## Using it

1. **Install.** Connect the PSP with its USB cable and open **Settings → USB Connection** on it.
   Start PSP-Calibrate on the computer: it finds the PSP and offers **Install on the PSP**. That
   copies the plugin and the calibration app and switches the plugin on for games. Then leave USB
   mode.
2. **Calibrate on the PSP.** Start **PSP-Calibrate** in Game, Memory Stick, and choose
   **Calibrate**. Three steps, about two minutes:
   1. *Let go of the stick* and keep the PSP still: the rest point is measured once the stick has
      kept still for a second and a half.
   2. *Turn it round*: push it to the edge and turn it slowly round, three times (or press ✕ once
      every direction is reached).
   3. *Let go from every side*: push the stick all the way in the direction shown (an arc on the
      rim) and let go; twice from each of the eight directions, and four times from a side where
      it stays off. Wherever the stick stops counts, even far from the middle: a let-go is counted
      once the stick has stopped travelling, however much it wiggles, or after a second and a
      half whatever it does. △ leaves the step out with what it has.

   Then try the stick: the ring is the stick as it is, the amber dot what games will get, and an
   amber box is where the stick stays after a let-go from some side. Left and right change the
   dead zone; ✕ saves.
3. **Play.** Every game started from then on gets the corrected stick. The PSP does this by
   itself for as long as the plugin is switched on.

![Turning the stick round: the 16 directions it has reached so far](docs/screenshots/psp-turn-it-round.png)
![Letting go from every side: the next direction on the rim, and where each let-go came to rest](docs/screenshots/psp-let-go.png)
![Adjusting the correction on the PSP](docs/screenshots/psp-adjust.png)

The calibration app also has **Adjust the correction** (dead zone, strength, reach, smoothing, the
let-go detection and the in-game re-centre), and shows whether the plugin is running. The PC program shows the same
calibration and the same choices when the PSP is connected again:

![The PC program: the plugin is installed, switched on for games, and calibrated](docs/screenshots/pc-overview.png)
![The calibration on the PC: point at the drawing to see what games would get for that reading](docs/screenshots/pc-stick.png)

### In a game

- **Start one game without the correction:** hold **L** from pressing ✕ on the game until it has
  started.
- **A stick that stays off after a let-go** reads as let go when it lands where the calibration
  saw it stay (see below). If a game still sees a push, nudge the stick back to the middle; if
  that happens often, calibrate again.
- **Re-centre:** when the stick has settled somewhere new, hold **L + R + △** for 2 seconds with
  the stick let go. The rest point is measured again and used until the game is closed (the next
  game uses the saved one again). It can be switched off in the settings.
- **The menu:** the PS button (HOME on a PSP-1000 or 2000) opens Raven Suite's menu over the game,
  in place of the PSP's own: a bar for each of the suite's plugins in the game (Calibrate, and
  Project when it is on), the game's name and the volume, and the PSP's clock and battery. The PS
  button closes it; holding **START** for 3 seconds quits the game. In a game PSP-Connect takes
  online, PSP-Connect's menu opens instead (the same, with its chat). With **L** held as the game
  starts, the PSP's own HOME menu stays.

### Games first, the home screen if wanted

The plugin is switched on for **games and homebrew** (ARK-4's `game` runlevel). It can also be
switched on for **the home screen** (`vsh`), on the PC program's Overview. That is off at first,
because the home screen hardly uses the stick (the web browser's pointer is the main place a
drifting stick shows there), and a plugin on the home screen runs for the whole time the PSP is
on. Switch it on only if the stick drifts there too.

## Switching it off

Any of these, from the gentlest:

- **One game:** hold L while it starts (see above).
- **All plugins, for one start:** hold **START** while a game starts (ARK-4 starts it without
  plugins).
- **Without a computer:** ARK-4's plugin manager, on the home screen (the PSP's settings), or in
  ARK-4's recovery menu (hold **R** while switching the PSP on), lists the plugins with a switch
  for each.
- **From the PC program:** **Switch off** (everything stays on the PSP), or **Remove** (deletes the
  plugin, its settings and the calibration app, and takes its lines out of the plugin list).
- **By hand:** in `SEPLUGINS/PLUGINS.TXT`, change the line's `on` to `off`, or delete the line, or
  delete the folder `SEPLUGINS/calibrate`.

The plugin itself never keeps a game from starting: without settings, with settings it cannot
read, or if the PSP's system is not as it expects, it leaves the stick exactly as it is.

## How it works

### The plugin

A kernel plugin loaded by the custom firmware as each game starts. It asks the custom firmware
for the addresses of five functions of the PSP's controller library (`sceCtrl`, by the numbers
that are the same in every firmware): `sceCtrlPeekBufferPositive`, `…Negative`,
`sceCtrlReadBufferPositive`, `…Negative` and `sceCtrlSetSamplingMode`. If all five are found, it
redirects the games' system calls to them to its own functions (the custom firmware's
`sctrlHENPatchSyscall`); if one is missing, it changes nothing. Its own functions call the
firmware's first, and then correct the stick in the readings the firmware filled in. The
readings' times are never changed, and the buttons only while the menu is open (the game then reads
none, and a stick at rest). It corrects only while the game has asked for the stick (analog
sampling), and never writes to the memory stick.

The custom firmware's functions it uses (`sctrlHENFindFunction`, `sctrlHENPatchSyscall`) are
declared in the plugin itself (`psp/plugin/sysctrl.h`, `sysctrl.S`), so it is built with the
PSPSDK alone.

### The in-game menu

Raven Suite's menu (`psp/plugin/menu.c`), drawn by the same code as PSP-Connect's
(`psp/plugin/raven/`: `rsmenu.inc`, `rsui.c`, `rsui.h` and `rsfont.c` are the same files in both
repositories). The PSP's own HOME menu is kept away the way PSP-Connect does it: the game's exit
callback is not handed to the firmware, which then has no menu to show. Quitting from Raven Suite's
menu calls that callback, as the firmware would, so the game ends its own way (a reader saves its
place); one that has not ended 3 seconds later goes back to the home screen. A thread of the plugin
reads the buttons 50 times a second and opens the menu on HOME, unless PSP-Connect's plugin is in
the game; the game's `sceDisplaySetFrameBuf` passes through the plugin, which draws the menu on each
new picture. The PSP's graphics chip draws the panels and the veil over the game, from a block of
16 KB of the game's memory taken as it starts; without it the processor draws everything. The game's
name comes from its `PARAM.SFO` (its disc ID where the name has letters the menu's font lacks).
PSP-Connect's menu asks the plugin whether it corrects the stick, through its library `RavenSuite`.

`psp/tests/run-tests.sh` draws the menu on a PC too (`psp/tests/test_menu.c`; with `MENU_SHOTS=<folder>`
it keeps the pictures). An empty file `calibrate-menu.log` in the memory stick's root gets a few
lines about the menu's first pictures in each game.

### The correction

For each reading (x and y from 0 to 255; `psp/common/cal_core.c`, integers only):

1. The stick is measured from its own rest point, not from 128.
2. Each half of each axis is scaled by how far the stick reached that way when it was calibrated,
   times **reach** (95% at first), so an edge it can reach is full tilt, even on a stick that no
   longer reaches 0 or 255.
3. The **dead zone** around the rest point reads as let go. It is as large each way as the stick
   needs: the calibration measured how far from the rest point it came back to when let go from
   each of eight directions (wiggle included), and the dead zone is that **rest area** plus a
   margin (**dead zone**, 3% at first), blended smoothly between the eight directions. Outside it
   the distance is scaled again so that the dead zone's edge is 0 and the stick's edge still full:
   nothing is lost at either end. Once inside, the stick has to go a little further out to leave
   it (twice its wiggle at rest, 2 to 6%), so a stick sitting at the edge does not flicker in and
   out.
4. **Let-go detection** (on, where the calibration found a side the stick stays off from). Some
   worn sticks, let go from a side, do not come back but stay well off the middle, wiggling,
   until nudged: a PSP-3000's, let go from below, stayed at about x 130, y 200 to 220 (three
   quarters of the way down), wiggling by 10. For each such side the calibration keeps the box
   where the stick stayed. A reading that lands in that box (with a margin) at most three
   readings after the stick was further out than it on that side, having come in by at least 12%
   of the travel and at least 6% a reading, is a stick let go: it reads as centred, and goes on
   reading as centred while the stick stays in the box, wiggle and all. It is left at once when
   the stick leaves the box: pushed further out (past the box and its margin, at most 95% of the
   way), back towards the middle (a nudge), or clearly sideways. Moving into the box gently,
   holding the stick there, or moving through it comes through as it is, as does every slow move
   across the boxes of several sides, which may lie close together or overlap. A game started
   with the stick already in a box reads it as let go.

   **What it gets wrong:** a quick flick from the edge that stops exactly in a box looks the same
   as a let-go, and reads as let go (centred) until the stick moves on. In practice that is a
   push to full tilt followed, within about a twentieth of a second, by a move back to three
   quarters that is then held still.
5. **Strength** blends the stick as it is (0%) with the correction (100%).
6. **Smoothing** (light at first) holds the value while the stick moves by no more than a step or
   two (a little more for a stick that wiggles more at rest), which takes the flicker out of a
   stick held still, and follows any larger move at once, so it adds no delay. A centred stick
   and full tilt are always shown exactly.

A stick that stays this far off after being let go is worn or dirty inside. The correction hides it
in games, but replacing the analog stick (an inexpensive part for the PSP-3000) is the lasting fix.

### The settings file

`SEPLUGINS/calibrate/settings.txt`, plain text, one `key = value` a line; `#` starts a comment.
The calibration app writes it (and keeps the one it replaces as `settings.bak`); the PC program
changes only the tuning in it and keeps the measurement. The plugin reads it once, as a game
starts. A value out of range, a missing measurement or a file of 2 KB or more means the plugin
leaves the stick as it is. Unknown keys are skipped, and a later `format` is refused.

```ini
# PSP-Calibrate settings. The plugin reads them when a game starts; if this file is
# missing or a value in it is wrong, the stick is left exactly as it is.
format = 2
date = 2026-12-10 09:30

# The stick at rest and as far as it reached, as measured on this PSP (0 to 255), and how
# far it wiggles at rest.
center_x = 132
center_y = 116
min_x = 6
max_x = 251
min_y = 2
max_y = 249
jitter = 2

# How far from the rest point the stick came back to when let go from each side, in
# percent of its travel that way (0 to 50).
zone_right = 3
zone_down_right = 3
zone_down = 4
zone_down_left = 3
zone_left = 3
zone_up_left = 2
zone_up = 3
zone_up_right = 2

# Where it stays instead after being let go from a side, if it does: left, right, top and
# bottom (0 to 255).
stuck_down = 126 134 192 228

# Dead zone beyond the rest area, in percent of the stick's travel (0 to 50).
deadzone = 3
# How much of the correction is used, in percent (0 leaves the stick as it is).
strength = 100
# The stick is at full tilt at this percent of the measured range (50 to 100).
reach = 95
# Smoothing against jitter: 0 off, 1 light, 2 medium, 3 strong.
smoothing = 1
# Read the stick as let go when it lands in a band above after being let go: on or off.
release = on
# Re-centre in a game: hold L + R + Triangle for 2 seconds with the stick let go.
recenter = on
```

The rest point has to be between 32 and 223, the stick has to have reached at least 24 steps each
way from it, and a `stuck_` box may not hold the rest point. There can be a `stuck_` line for any
number of the eight sides.

**Version 0.1.0's files** (`format = 1`: `rest_spread`, and `deadzone` the whole round dead zone)
are still read, and corrected exactly as 0.1.0 did; the calibration app and the PC program say
that the stick should be calibrated again, and the PC program keeps such a file in its format
when it changes the tuning. **The other way round**, version 0.1.0's plugin refuses a `format = 2`
file and leaves the stick as it is (its PC program shows the file as damaged), so an update
puts the new plugin and app on the PSP together.

### The plugin list

ARK-4: one line in `SEPLUGINS/PLUGINS.TXT`, and one more if the home screen is switched on:

```
game, ms0:/SEPLUGINS/calibrate/calibrate.prx, on
vsh, ms0:/SEPLUGINS/calibrate/calibrate.prx, on
```

PRO and ME: `ms0:/SEPLUGINS/calibrate/calibrate.prx 1` in `seplugins/game.txt` (and
`vsh.txt`). The PC program sees which kind a stick has from what is on it, and asks where it
cannot tell. Other lines, comments and the file's line endings and encoding are left as they
were. A line of ours for `always` or `all` is switched off for either place, never rewritten.

### The calibration app and the plugin

The app asks the plugin how it is through the stick readings themselves: it marks the reading it
asks for ("RCAL" in the reading's four spare bytes), and a running plugin leaves that reading
uncorrected (the app wants the stick as it is) and writes its answer into the same bytes: its
version, whether it is correcting, whether its settings could be read. A game never marks its
readings, so for games nothing changes. The app draws the corrected stick with the same C code
the plugin uses.

### The PC program

Every file it writes on the PSP is written beside its place first and moved into place when it
is complete. Every file it replaces or deletes on the PSP is copied to the computer first, into
`%APPDATA%\PSP-Calibrate\backups\<date and time> <what>\` (on Linux
`~/.config/PSP-Calibrate/backups`, on macOS `~/Library/Application Support/PSP-Calibrate/backups`),
with the file's place on the stick under it. The Help page has a button that opens the folder.

## Linux and macOS

Both are built and tested by GitHub's runners (`.github/workflows/release.yml`): the tests of the
core run on Linux and on a Mac, and each program is started there once on a stand-in memory stick.
**Not tried yet:** a real PSP's memory stick on a real Linux PC or Mac.

### Linux

`PSP-Calibrate-linux-x86_64.AppImage` is for 64-bit (x86_64) Linux on X11 or Wayland: Ubuntu
22.04 or newer, Fedora, Debian 12, Mint and the like. One file, nothing to install.

1. Make the AppImage a program and start it:
   `chmod +x PSP-Calibrate-linux-x86_64.AppImage && ./PSP-Calibrate-linux-x86_64.AppImage`
   (or **Properties → Allow executing file as program** in the file manager, then double-click).
   An AppImage needs FUSE 2: if it does not start, install it (`sudo apt install libfuse2` on
   Ubuntu 22.04, `libfuse2t64` on 24.04), or start it with `--appimage-extract-and-run`.
2. Put the PSP in USB mode. The desktop mounts its memory stick (under `/media/<you>` or
   `/run/media/<you>`), and PSP-Calibrate finds it there by itself; one mounted under `/mnt` is
   found too. It reads the system's list of mounted volumes (`/proc/self/mounts`) and only looks
   at drives, never at network shares.

It runs on X11 and on Wayland, whichever the desktop uses (GTK chooses; `GDK_BACKEND` overrides
it). WebKitGTK's DMA-BUF drawing is switched off, because it leaves the window blank on some
systems (NVIDIA's driver, virtual machines, some Wayland desktops); with NVIDIA's own driver its
compositing is switched off too. Each can be turned back on: start it with
`WEBKIT_DISABLE_DMABUF_RENDERER=0` or `WEBKIT_DISABLE_COMPOSITING_MODE=0`. The AppImage brings
WebKitGTK and GTK with it, but not the Wayland and graphics libraries, which have to be the
system's own.

A FAT memory stick may show its folders in small letters on Linux (`psp`, `seplugins`):
PSP-Calibrate finds them in any capitals, and makes new ones the way the PSP names them.

### macOS

`PSP-Calibrate-macos.zip` holds `PSP-Calibrate.app`, for macOS 10.15 or newer on Apple
silicon and Intel Macs.

1. Unzip it and move `PSP-Calibrate.app` to **Applications**.
2. The app is not from the App Store and is not notarized, so the first time macOS refuses to open
   it. Open it once, close the message, then go to **System Settings → Privacy & Security**, and
   by "PSP-Calibrate was blocked" press **Open Anyway** (and confirm). After that it opens like
   any app.
3. Put the PSP in USB mode: its memory stick appears in Finder and in `/Volumes`, and
   PSP-Calibrate finds it there by itself. The first time, macOS asks whether PSP-Calibrate may
   use files on a removable volume: allow it.

## Building and testing

Git Bash; Node, Rust with cargo in `~/.cargo/bin`, Docker Desktop for the PSP parts, and Python
with Pillow for the pictures and the PPSSPP test.

```sh
P="$(pwd -W)"
# The PSP parts: out/psp/calibrate.prx and out/psp/EBOOT.PBP
MSYS_NO_PATHCONV=1 docker run --rm -v "$P:/src:ro" -v "$P/out/psp:/out" pspdev/pspdev sh /src/build-psp.sh
# The correction and the measuring, tested on this computer (once: docker build -t psp-calibrate-test -f docker/Dockerfile.test docker)
MSYS_NO_PATHCONV=1 docker run --rm -v "$P:/src:ro" psp-calibrate-test sh /src/psp/tests/run-tests.sh
# The calibration app's tour in PPSSPP: every screen, and the settings file it saves
python tools/run_in_ppsspp.py --ppsspp C:/path/to/ppsspp_win

# The PC program (the PSP parts have to be built first: they are built into it)
npm install
npm run check && npm test                 # types, interface tests (the preview's correction against the C one)
(cd src-tauri && cargo test)              # the core: settings file, plugin lists, installing, backups
npm run tauri dev                         # the program with live reload
npm run exe                               # out/PSP-Calibrate.exe (on Windows)
npm run bundle                            # out/PSP-Calibrate-linux-x86_64.AppImage on Linux, out/PSP-Calibrate-macos.zip on a Mac
npm run e2e                               # the built Windows program from end to end, on a stand-in stick
```

No PSP is needed for any of these.

- `psp/tests/run-tests.sh` builds the shared C code for the computer, checks the correction
  against the cases it must meet (centred at rest, full tilt at every edge, the dead zone each
  way, the strength, the smoothing, the settings file read and written in both formats), and
  runs the calibration and then the correction on made-up worn sticks (`test_measure.c`): one as
  a real PSP-3000's (rest 132, 116; let go from below it stays at y 200 to 220, wiggling by 10),
  one that stays off after let-goes from the left, bottom-left, bottom and bottom-right, and one
  whose boxes from neighbouring sides overlap. It checks that every let-go is counted, that
  let-goes read as let go for seconds of wiggling, that slow moves, held tilts and turns through
  the boxes come through, that a nudge ends it, and what a flick does. Then it runs it all again
  with the undefined-behaviour checks. It also
  checks `psp/tests/vectors.txt`, readings and what the correction makes of them, which the PC
  program's preview is tested against, so the two cannot drift apart.
- `tools/run_in_ppsspp.py` starts the calibration app in PPSSPP with a script beside it
  (`psp/app/tests/tour.txt`): the app then reads its stick from the script, takes pictures of
  its screen and keeps its files in its own folder. The run is checked against
  `psp/app/tests/states.expected` and the settings files there; the pictures go to
  `out/ppsspp-shots`.
- `npm run e2e` makes a stand-in memory stick (a folder laid out like one, with ARK-4 and two
  other plugins), starts `out/PSP-Calibrate.exe` on it with its window off the screen, and
  works it through WebView2's debugging port: install, calibrate (by writing the file the app
  writes), adjust, switch, damage the settings, remove; it checks the stick's files and the
  backups after each step. Pictures go to `out/e2e`.

`--stick FOLDER` uses a folder as the memory stick and looks for no other; `--offscreen` keeps the
window off the screen.

## How it is made

| Where | What |
|---|---|
| `psp/common/cal_core.c` | The correction and the settings file, shared by the plugin, the app and the tests |
| `psp/plugin/` | The plugin: the hooks, the settings, the in-game re-centre |
| `psp/app/` | The calibration app: `main.c` (screens), `measure.c` (the calibration's steps), `gfx.c` (drawing), `input.c` (the stick, or the test script), `store.c` (the files) |
| `psp/tests/` | The C tests, run on the computer |
| `src-tauri/src/settings_file.rs` | The settings file, read and written exactly as the C code does |
| `plugins.rs` | The plugin lists of ARK-4, PRO and ME |
| `changes.rs` | Writing to the stick, with a copy of each file replaced or deleted |
| `core.rs`, `payload.rs` | Installing, switching, removing; the plugin and the app built into the program |
| `stick.rs`, `win.rs`, `unix.rs`, `mounts.rs` | Finding the PSP; what differs by system |
| `src/lib/*.svelte`, `correct.ts` | The window, and the preview of the correction |
| `tools/make_icon.py`, `make_art.py`, `bake_font.py` | The icon (the app's tile in the hub), the PSP app's pictures in the PSP's menu (`make_art.py`, through `make_xmb.py`, the same in each Raven Suite app with a PSP part), the PSP app's letters |

The plugin and the app are C, built with the PSPSDK in Docker (`pspdev/pspdev`). The PC program is
Tauri 2 (Rust) with a Svelte 5 interface, in Raven Suite's look (`src/theme.css` is the hub's).

## Releasing

A release is the three programs (`PSP-Calibrate.exe`, `PSP-Calibrate-linux-x86_64.AppImage`
and `PSP-Calibrate-macos.zip`) in the public `ryukinouu/raven-suite-releases`, tagged
`calibrate-vX.Y.Z` after the app's name in the hub, with the notes from `release-notes/`.
Pushing a tag `vX.Y.Z` makes it: the Release workflow builds the PSP parts, builds and tests the
program for each system with them built in, signs the Windows one and publishes all three. The
version in `package.json`, `src-tauri/Cargo.toml` and `src-tauri/tauri.conf.json` has to be the
tag's.

By hand, build the PSP parts first: `npm run exe` and `npm run bundle` refuse to build a program
without them.

## License

Copyright (C) 2026 Mahir Hassan. PSP-Calibrate is free software: you can share and change it under the GNU General Public License, version 3 or
(at your option) any later version. See [LICENSE](LICENSE).

The licence covers the code, not the Raven Suite name, the raven logo or the apps' names and
icons: see [TRADEMARKS.md](TRADEMARKS.md).

The calibration app's letters are Reader Sans (Atkinson Hyperlegible Next),
under the SIL Open Font License: see [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md).
