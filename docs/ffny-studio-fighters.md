# FFNY Studio fighters on PS5

This lets the PS5 port load the new fighters you make in **FFNY Studio**. Each one gets its own select cell,
model, textures, name, stats, styles, Blazins and imported voice, just like on PC.

## Credits

- **FFNY Online** by **sweeax** (github.com/sweeax-exe/ffny-online) wrote the fighter system ported here: the
  fighter registration code (`new_fighters.c`, `fighter_banks.c`, `fighter_bank_hooks.c`, `fighter_voice.c`,
  `fighter_gameplay.c` and their headers), the MORE fighter list, and the FFNY Studio composer whose output this
  build reads. The files are copied verbatim from FFNY Online with their GPL-3.0-or-later headers kept.
- **Def Jam Fight for New York Recompiled, the PS5 port** (github.com/elripalda/defjam-ps5) is the base. It
  is built on Vlad Yanhursky's DefJamFFNY-recomp, which FFNY Online also forks. Both lift the same
  `default.xbe` (`config/dump-manifest.json` is identical), so the guest addresses carry over unchanged.

## How it works

On PC, FFNY Online's **Use in my game** (`setup/mods.py compose`) turns your Studio packs into finished game files
in `<data>/mod-manager/content-files/`, with a list called `files.ini`. This build reads that same folder:

1. At start-up, `src/hooks/content_files.c` reads `mods/content-files/files.ini`. Every listed file that's
   there gets served in place of the game's own copy (`assets/djv2.sod`, `assets/ffny_fighters.bin`,
   `assets/entity.xml`, `nis.viv`, `v2ip.viv`, `v2ta.viv`, `audio/animtags.dat`, `audio/speech2.viv`,
   `screens/screens.viv`, ...). It chains onto the runtime's `g_xbox_host_path_override`, so the PS5's own
   `misc.viv` override still works.
2. FFNY Online's fighter code registers the fighters from `ffny_fighters.bin` and `djv2.sod`. The hooks in
   `src/recomp_manual.c` (all marked `[ps5 port] FFNY Studio fighters`) route the game's calls to that code:
   select grid, fight setup, Blazins, voice, speech lines, select pictures and the ID list.
3. Picking **MORE** on a select screen opens the fighter list in the PS5 overlay. Move with the D-pad or left
   stick, page with L1/R1, press CROSS to pick and CIRCLE to go back.

## Build (needs a full re-lift)

The new hooks use `_enter` and `_gen` functions in `recomp_manual.c`, and the lifter only picks those up on a
full re-lift. Regenerate `src/recomp/gen/` from your dump, then build as you normally would. The new
`src/hooks/*.c` files are picked up by the existing glob.

## Install on the PS5

1. On PC, in FFNY Online: tick the Studio fighters you want, then click **Use in my game**.
2. Copy the whole folder `<FFNY Online data>/mod-manager/content-files/` (with `files.ini`) to
   **`/data/homebrew/PPSA92046/mods/content-files/`**.
3. Launch the game.

To add or remove fighters, compose again on PC and copy the folder again. Copy the whole folder every time: the
files depend on each other.

To use another folder, set `RECOMP_CONTENT_FILES=<folder>`. `RECOMP_CONTENT_FILES=off` turns the loader off.

## What to check in the log

- `[CONTENT] .../mods/content-files: N of N listed files served`: the folder was found.
  `listed but not there` means a file is missing, so copy the whole folder again.
- `[CONTENT] <game path> -> <content-files path>`: the game opened one of the files and got your copy.
- `[BANKS] ...`: the fighters were registered (count, banks checked) and later bound to a slot.
- `[BANKS] fighter list: slot S takes ID (Name)`: the MORE list picked a fighter.
- `[FUNCCALL]` lines show the select screen's front-end calls. Use them if a cell shows the wrong fighter.

## Not in this port (yet)

- **Skins.** These are extra outfits on a stock fighter (FFNY Online's `fighter_skins.c`). A pack in skin mode
  keeps the stock look. Fighters with their own cell don't need skins.
- **Online.** `src/patches/online_guard.h` always reports offline.
- **Dropping raw Studio packs straight onto the PS5.** The composer is about 2,000 lines of Python in
  FFNY Online's `setup/mods.py`, so for now you compose on PC and copy the result.
