/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (c) 2026 sweeax-exe (FFNY Online) -- design; PS5 port: Deeaye5700 */
/* Custom music: the player's own songs (mods/music) in rotation with the game's soundtrack.
 *
 * Design (after sweeax-exe's FFNY Online custom_music, see src/hooks/custom_music.c):
 *  - The songs never enter the game. A host thread decodes them (music_decode.c: MP3, WAV, OGG, FLAC) into a
 *    ring of 48 kHz stereo; the APU's output mixer (tools/xboxrecomp/src/apu/apu_core.c) adds the ring to what
 *    the game plays.
 *  - While one of your songs is "on turn", the game's own music players are set to volume 0 with the engine's own
 *    call (sub_00132BA0, the step the MUSIC slider ends in) and put back when the turn is the game's.
 *  - The list is your songs and one turn of the game's soundtrack, shuffled; the next entry comes when a song ends,
 *    when the game changes track (a new fight, a new screen's music) or when you skip (Touchpad in the menu).
 *  - Volume follows the game's MUSIC volume. Each song is brought to a similar level.
 * Everything runs once per frame on the game thread (custom_music_frame, from the Towers frame hook). */
#ifndef DEFJAM_CUSTOM_MUSIC_H
#define DEFJAM_CUSTOM_MUSIC_H
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
void custom_music_frame(void);                       /* game thread, every frame */
void custom_music_mix(int16_t (*buf)[2], int n);     /* APU thread: adds the songs into n stereo frames */
void custom_music_skip(void);                        /* next song (any thread) */
int custom_music_count(void);                        /* songs found in mods/music */
/* One line for the menu: "MUSIC  3 SONGS  NOW: name" (or "... drop songs in mods/music"). */
void custom_music_status(char *out, size_t size);
#ifdef __cplusplus
}
#endif
#endif
