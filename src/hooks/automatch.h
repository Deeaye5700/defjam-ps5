/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on FFNY Online's src/hooks/automatch.h, Copyright (c) 2026 sweeax-exe (FFNY Online). */
/* [ps5 port] Starting a match without the menus: the front end's own FuncCall strings, replayed on the game
 * thread from the main menu. A cut-down copy of FFNY Online's automatch (no netplay, created fighters, online
 * difficulty or tests); the Towers port builds on it. */
#ifndef DEFJAM_AUTOMATCH_H
#define DEFJAM_AUTOMATCH_H

#ifdef __cplusplus
extern "C" {
#endif

typedef struct AutoMatch {
    int type;           /* front-end match-type index: 0 One on One */
    int rules;          /* 0 as the front end sends */
    int venue;          /* venue.xml feID: 1 The Foundation */
    int count;          /* fighters, 2..4 */
    int fighter[4];     /* Battle-mode fighter ID (fighter.xml <ID>): 55 Doc, 56 Blaze */
    int pad[4];         /* controller port, -1 for the CPU */
    int skin[4];        /* the fighter's look (unused in this port: the default look) */
    int difficulty;     /* 0: the player's own setting; else the game's difficulty plus one (1 Easy, 2 Normal, 3 Hard) */
} AutoMatch;

/* Ask for a match (any thread). It starts at the next quiet moment on the main menu, or on the battle
 * match-type screen a match's summary leads back to. */
void automatch_request(const AutoMatch *m);

/* 1 while a request waits or the sequence runs. */
int automatch_pending(void);

/* From the FuncCall hook (src/recomp_manual.c), after the front end's own call returned: `text` is that call.
 * Runs the sequence when it is due. Game thread only. */
void automatch_on_funccall(const char *text);

/* One front-end command on the game thread; returns the guest address of its result string or 0.
 * Defined in src/recomp_manual.c. */
unsigned int defjam_fe_call(const char *command);

/* Towers: one front-end command as a menu would send it, on the game thread, with the Towers and automatch hooks
 * run after it (the player's own Rematch, a request of the Towers' own). */
unsigned int defjam_menu_call(const char *text);

#ifdef __cplusplus
}
#endif

#endif
