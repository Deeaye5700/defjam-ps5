Def Jam: Fight for NY REMASTERED for PS5

Def Jam: Fight for NY (Xbox, 2004) running natively on a jailbroken PS5, at 60 fps with up to 4x resolution, widescreen fights, PlayStation buttons, optional HD textures, and now your own custom fighters from FFNY Studio.

Built on DefJamFFNY-recomp by Vlad Yanhursky

This port exists because of DefJamFFNY-recomp, Vlad Yanhursky's native recompilation of Def Jam: Fight for NY for Windows, macOS and Linux. The recompiled game and its fixes, the Vulkan renderer, widescreen, the HD texture system and the settings all come from his work, and xboxrecomp by sp00nz is the toolkit underneath it. This release takes that work to the PS5.

All the credit and all the love goes to him. Go star the original project and support it.

New in this build

This is a new build with three big additions, by DeeAye:

Custom fighter support from FFNY Studio. Fighters you make in FFNY Studio load on the PS5. Each one is its own fighter with its own select cell, model, textures, name, stats, styles, Blazins and imported voice. If you have more fighters than the select grid can show, the MORE cell opens a list of all of them: move with the D-pad or left stick, L1/R1 to page, Cross to pick, Circle to go back. See Custom fighters below.
Watch mode.
Tag team crash fix for custom fighters. Custom fighters no longer crash the game in tag team matches.

The custom fighter system is a port of FFNY Online by sweeax, a fork of Vlad Yanhursky's DefJamFFNY-recomp. FFNY Online's fighter code, and the FFNY Studio content it builds, is what makes this work. Go and check out sweeax's project.

Get it on RecompStore

The easiest way to play is RecompStore. It installs the app, helps you set up your own game files and keeps it up to date.

Get it on RecompStore

What's in it
The original Xbox game recompiled to run natively on the PS5, at 60 fps
Custom fighters from FFNY Studio, each with its own select cell, voice, textures, stats and Blazins
Watch mode
Tag team crash fix for custom fighters
Up to 4x the original resolution, sent to the TV in 4K
16:9 widescreen fights, with menus and movies kept in 4:3 between a choice of borders
PlayStation button prompts throughout the game
Optional HD texture packs for the fighters, venues, menus and HUD
Sharper menu text
Frame generation (beta): 120 fps on a 120 Hz TV
Up to four players on DualSense controllers, with button remapping
An in-game settings menu, and saves that carry over when you update
What you need
A jailbroken PS5 that runs homebrew apps from /data/homebrew/
Your own copy of Def Jam: Fight for NY for the USA Xbox. PS2 and GameCube versions won't work. No game files are included.
For custom fighters: FFNY Online on a PC, to turn your FFNY Studio fighters into game files (see below)
Install by hand
Download PPSA92046.zip from Releases and copy the PPSA92046 folder to /data/homebrew/ on your PS5.
Copy everything from your extracted disc into its GameData folder:
/data/homebrew/PPSA92046/GameData/default.xbe
/data/homebrew/PPSA92046/GameData/*.xml
/data/homebrew/PPSA92046/GameData/assets/ audio/ fonts/ motion/ movies/ screens/
Launch it from your homebrew launcher.

To update, copy the new PPSA92046 folder over the old one. Your saves, settings, GameData and mods stay where they are.

Custom fighters from FFNY Studio

Fighters made in FFNY Studio load at start-up from a folder in mods. You build that folder on a PC with FFNY Online, then copy it to the PS5.

On a PC, in FFNY Online, tick the FFNY Studio fighters you want and click Use in my game. That writes a content-files folder (it contains files.ini) inside mod-manager.
Copy the whole content-files folder to the PS5:
/data/homebrew/PPSA92046/mods/content-files/
Launch the game. Your fighters are in the select grid. If there are more than fit, pick MORE for the full list.

To add or remove fighters, build again on the PC and copy the folder again. Copy the whole folder every time, because the files depend on each other.

Good to know

Skins (extra outfits on a stock fighter) are not supported yet. A pack in skin mode keeps the stock look. Fighters with their own select cell work fine.
The PS5 build is offline only.
Set RECOMP_CONTENT_FILES=off to turn custom fighters off, or point it at another folder.
If something looks wrong, the log is at /data/homebrew/PPSA92046/logs/defjam.log.err. Lines starting with [CONTENT] and [BANKS] show whether your fighters loaded.

Fighter code and the content-files format by sweeax (FFNY Online, GPL-3.0-or-later).

HD textures (optional)

Two packs, downloaded separately:

Pack	What it changes	Download
Faithful HD	Fighters, venues and crowds, upscaled 4x from the originals	Google Drive
HD Menus	The menus and HUD, with upscaling	Google Drive

Unzip them and copy the folders into the app's mods folder:

Faithful HD has two folders, faithful-hd-…-opacity and faithful-hd-…-channels. Copy both.
HD Menus has one folder, hd-menus.
/data/homebrew/PPSA92046/mods/
├── content-files/  (your FFNY Studio fighters, see above)
├── faithful-hd-…-channels/
├── faithful-hd-…-opacity/
├── hd-menus/
├── playstation/    (comes with the app)
└── custom/         (comes with the app)

Then turn them on under Video › HD textures and Video › HD menus. Both switch instantly, no restart needed.

The in-game menu

Hold L3 + R3 (press both sticks in) at any time to open it.

Button	Does
L1 / R1	Switch pages: Video, Controls, Buttons, Game
Up / Down	Move between settings
Left / Right	Change a setting
Cross	Select
Circle	Close the menu
Triangle	Restart the game, when a change needs it

The bottom of the menu explains whichever setting is highlighted. Most settings apply right away. The few that need a restart are listed at the bottom, and Triangle restarts the game for them.

Frame generation (beta)

Frame generation adds a generated frame between every two real ones, so the game shows 120 fps on a TV that runs at 120 Hz. The TV switches to 120 Hz when you turn it on and back to 60 Hz when you turn it off. It adds a little input lag, so it's off by default.

Building from source

The full source is in this repository. Build instructions are in ps5/README.md. You need your own copy of the game to build it, and nothing from the game is stored here. Custom fighter support needs a full re-lift of the game code, because it adds new hooks.

Credits
Vlad Yanhursky: DefJamFFNY-recomp, the recompilation and everything it does, which this port is built on
sweeax: FFNY Online and FFNY Studio support, the custom fighter system this build's fighter support is ported from
DeeAye: custom fighter support on PS5, watch mode and the tag team crash fix for custom fighters
sp00nz: xboxrecomp, the Xbox static recompilation toolkit, with hardware work from the xemu project
elripalda: the PS5 port, the in-game menu, the PlayStation buttons and the art
mihawk-99: MihawkGen, the frame generation, and PS5_Mesa, the PS5 Vulkan driver
Nazky: ps5-plume-triangle, the PS5 Vulkan app setup this builds on
ps5-payload-dev: the PS5 payload SDK
SDL3, Dear ImGui, glslang, stb, and the Bebas Neue and Oswald fonts
Thanks to everyone who played the test builds
License

The code from DefJamFFNY-recomp and this port is under the MIT License. xboxrecomp keeps its own licenses (see tools/xboxrecomp). MihawkGen and the custom fighter code ported from FFNY Online are GPL-3.0, so the PS5 app, which includes them, is shared under GPL-3.0 with this source. None of these licenses cover the game or its artwork.

An unofficial fan project, not affiliated with or endorsed by Electronic Arts, AKI, Def Jam Recordings, Microsoft or Sony. No game files are included.
