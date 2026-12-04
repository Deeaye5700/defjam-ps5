# Towers (offline) for the PS5 build

Climb a glass-and-neon tower, one fight at a time, offline against the CPU (or a friend on Player 2). It opens from the **ONLINE** tile
on the main menu: the Towers page takes the whole screen, and only that page reads the pad.

Based on the Towers mode of **sweeax-exe's FFNY Online** (<https://github.com/sweeax-exe/ffny-online>, GPL-3.0-or-later), ported to run
offline on the PS5 build. Credit and the license notice stay in the source files.

## The three towers
| Tower | What it is |
|---|---|
| **Single Man** | One fighter, up to **100 floors**. Every win takes you higher. |
| **Tag Team** | You and a partner (CPU or Player 2). Bosses wait on floors **10, 20 and 30**. |
| **Free For All** | Four-way brawls: **20 floors**, three new rivals each time. |

The difficulty climbs by floor (floors 1-2 easy, 3-6 normal, 7 and up hard) and does **not** depend on the game's difficulty setting.
A fighter you beat never comes back.

## Between floors
After a win, a card shows who you fight next (with their pictures), any modifiers, and a lift carries you up while the next floor loads.
The same screen stays up for the whole load.

## Setting up a climb
Pick **Fighter**, **Partner**, **Modifiers**, **Venue** and **Start** on the tabs (L1/R1). The fighter grid has pictures and filters
(All / Stock / Custom). Custom fighters are in every tower.

Modifiers: **NO HEALING** (health carries over from fight to fight), **ONE VENUE** (every floor at one venue you choose) and
**NO BLAZINS** (nobody's meter ever fills).

## Saved runs
Your climb is saved after every floor. Leaving a fight from the pause menu, or closing the game in the middle of one, does not end
the run: it waits on that floor and **Continue** picks it up there. Losing a fight ends the run (your best floor is kept).

## Custom fighters and their pictures
Drop your mod files (the mod manager's `content-files` folder) into `mods/content-files`. Every fighter in them shows up in all three
towers **with their own picture**, read from the game's `screens.viv` with your content packs applied. There is **no portraits folder
to fill any more**. (A PNG named `<fighter id>.png` in `mods/portraits` still replaces one picture, if you want to.)

## Your own background
Put a picture named `towers-bg.png` in `mods/custom` and it fills the Towers page, slowly drifting under the rain. Without it you get a
plain dark backdrop.
