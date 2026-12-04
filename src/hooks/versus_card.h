/* SPDX-License-Identifier: GPL-3.0-or-later */
/* [ps5 port] The loading card of a battle-mode fight with community fighters: who is fighting, with their pictures and names,
 * from the moment the game's loading screen asks (Game.GetMatchInfo) until the fight itself begins. The game's own card shows
 * only some of the community fighters' pictures and then goes black while the venue loads; this one is drawn by the menu layer
 * (towers_hub.inc, vs_card_draw) from the same pictures Towers uses. Not used in Towers (it has its own card). */
#ifndef DEFJAM_VERSUS_CARD_H
#define DEFJAM_VERSUS_CARD_H
#ifdef __cplusplus
extern "C" {
#endif
/* Game thread, the FuncCall bridge: the text of the call about to be made / the answer to Game.GetMatchInfo(). */
void versus_card_before(const char *text);
void versus_card_info(const char *answer);
/* Game thread, once per frame: ends the card when the fight is live. */
void versus_card_frame(void);
void versus_card_path(const char *path);   /* any file the game asks for (kernel_path.c) */
/* Menu layer: 1 while the card is wanted, with the fighters (front-end id, or the logical id 1000+ of a community fighter). */
int versus_card_get(int ids[4], int *count);
#ifdef __cplusplus
}
#endif
#endif
