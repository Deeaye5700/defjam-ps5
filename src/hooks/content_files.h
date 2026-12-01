/* SPDX-License-Identifier: GPL-3.0-or-later
 * [ps5 port] FFNY Studio fighters on PS5: the composed game files FFNY Online's launcher builds on PC.
 *
 * FFNY Online (github.com/sweeax-exe/ffny-online, by sweeax-exe, a fork of Vlad Yanhursky's DefJamFFNY-recomp)
 * turns every FFNY Studio pack into finished game files when the player clicks "Use in my game": setup/mods.py
 * compose writes them to <data>/mod-manager/content-files/ with a list, files.ini ([content-files], file=...).
 * The game reads a new fighter's model, textures, name, stats, styles, Blazins and voice from those files, and the
 * community-fighter code (new_fighters.c, fighter_banks.c, fighter_bank_hooks.c) registers the fighters from
 * assets/ffny_fighters.bin and assets/djv2.sod.
 *
 * Copy that whole content-files folder to <app>/mods/content-files/ (on PS5:
 * /data/homebrew/PPSA92046/mods/content-files/). At start-up every file files.ini lists, and that is there, is
 * served in place of the game's own copy in GameData. RECOMP_CONTENT_FILES=<folder> names another folder;
 * RECOMP_CONTENT_FILES=off turns the loader off. */
#ifndef DEFJAM_CONTENT_FILES_H
#define DEFJAM_CONTENT_FILES_H

#include <stdio.h>

/* Reads <dir>/files.ini and starts serving its files. dir NULL: RECOMP_CONTENT_FILES, else the default folder of
 * this build. Safe to call more than once (the first call wins). Returns the number of files served. */
int content_files_start(const char *dir);

/* The files served (0 when none or the loader is off). */
int content_files_count(void);

/* Opens a game file as the game would read it: name is the game's own relative path ("assets\\djv2.sod", either
 * slash). The content-files copy when there is one (*overridden = 1), else GameData's. The name is the one
 * FFNY Online's code calls (netplay.c on PC); the fighter code reads its side files through it. */
FILE *netplay_open_fight_file(const char *name, int *overridden);

#endif
