# Third-party notices

PSP-Calibrate is licensed under GPL-3.0-or-later (see [LICENSE](LICENSE)). It also contains, or is
built with, the work of others under their own licences, listed here.

## Reader Sans (Atkinson Hyperlegible Next)

The calibration app on the PSP draws its text with Reader Sans, the copy of Atkinson Hyperlegible
Next that PSP-Journal's reader uses (`psp/app/font/`). Its letters are baked into the app as small
pictures (`psp/app/font_data.c`, made by `tools/bake_font.py`); the icon of the PSP app
(`psp/app/assets/ICON0.PNG`, made by `tools/make_art.py`) has text in it drawn with the same font.
The plugin's in-game menu has its letters baked in the same way (`psp/plugin/raven/rsfont.c`, made
by PSP-Connect's `tools/make_hud_font.py`; the licence is also in `psp/plugin/raven/OFL.txt`).

Atkinson Hyperlegible Next is Copyright 2020-2024 The Atkinson Hyperlegible Next Project Authors
(<https://github.com/googlefonts/atkinson-hyperlegible-next>), licensed under the SIL Open Font
License, Version 1.1
([licenses/OFL-1.1-AtkinsonHyperlegibleNext.txt](licenses/OFL-1.1-AtkinsonHyperlegibleNext.txt)).
It is embedded as a subset renamed "Reader Sans", as the licence asks of modified versions.

## The PSPSDK

The plugin and the calibration app are built with the PSPSDK and newlib of the pspdev toolchain
(<https://github.com/pspdev>), and are linked with parts of their libraries (the module start-up
code and the firmware stubs such as `libpspctrl` and `libpsprtc`; for the app, newlib's C library
and maths; the plugin uses the kernel's own C functions instead).
The PSPSDK is under a BSD-style licence; newlib is under the licences listed in its
`COPYING.NEWLIB`. No GPL code is linked into either: the two functions of the custom firmware
the plugin uses are declared in the plugin itself (`psp/plugin/sysctrl.h` and `sysctrl.S`).

## Libraries in the PC program

The PC program is built with Tauri 2 and the crates it needs (`src-tauri/Cargo.lock` lists them
all), `serde` and `serde_json`, `windows-sys` on Windows and `libc` on Linux and macOS, all under
the MIT or Apache-2.0 licences; and its window with Svelte 5 and Vite (`package-lock.json`),
under the MIT licence.
