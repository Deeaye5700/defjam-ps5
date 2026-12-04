/* SPDX-License-Identifier: GPL-3.0-or-later */
/* [ps5 port] The loading card of a battle-mode fight with community fighters (versus_card.h). */
#include "versus_card.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#if defined(_WIN32)
#include <windows.h>
#else
#include <time.h>
#endif
#include "recomp/gen/recomp_types.h"
#include "fighter_banks.h"
#include "towers.h"

#define G_PHASE 0x003B8F30u     /* the match's phase: 0 start, 1 fighting, 2 decided, 3 finished */

static int g_ids[4], g_n;
static volatile int g_on;
static int g_started, g_seen_other;
static long long g_t_info, g_t_start;

static long long now_ms(void)
{
#if defined(_WIN32)
    return (long long)GetTickCount64();
#else
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (long long)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
#endif
}

/* the number after "<key>=" in "a=1&b=2", where the key is a whole word; -1 when it is not there */
static int field(const char *s, const char *key)
{
    size_t k = strlen(key);
    const char *p = s;
    while (*p) {
        if ((p == s || p[-1] == '&') && !strncmp(p, key, k) && p[k] == '=') return atoi(p + k + 1);
        p++;
    }
    return -1;
}

/* "0=124&1=125&2=17&3=59&venue=26&matchtype=1": the fighters of the slots, community fighters as their bank's front-end id. */
#define VSCARD_ENABLED 0       /* [ps5 port] 0: the game's own loading screen is used (it shows the community fighters since update 32); 1: the Towers-style card */

void versus_card_info(const char *answer)
{
    int ids[4], n = 0, custom = 0, slot;
    if (!answer || !VSCARD_ENABLED) return;
    for (slot = 0; slot < 4; slot++) {
        char key[4];
        int fe, b;
        snprintf(key, sizeof key, "%d", slot);
        fe = field(answer, key);
        if (fe < 0) break;
        ids[n] = fe;
        b = fighter_banks_index(fe);
        if (b >= 0) {
            const FighterBanksEntry *e = fighter_banks_bound(b);
            if (e) { ids[n] = e->id; custom++; }
        } else if (fe >= FB_FIRST_LOGICAL) {
            custom++;
        }
        n++;
    }
    if (n < 2 || custom == 0 || towers_state() != TOWERS_IDLE) {      /* stock fighters keep the game's own card; Towers has its own */
        g_on = 0;
        return;
    }
    memcpy(g_ids, ids, sizeof ids);
    g_n = n;
    g_started = 0;
    g_seen_other = 0;
    g_t_info = now_ms();
    g_on = 1;
    fprintf(stderr, "[VSCARD] the loading card is up: %d fighters (%d %d %d %d)\n", n, ids[0], ids[1], n > 2 ? ids[2] : -1,
            n > 3 ? ids[3] : -1);
}

static volatile int g_intro;      /* the announcer's fight-intro file was asked for: the fight itself is about to begin */
static volatile long long g_t_intro;

void versus_card_path(const char *path)
{
    if (g_on && g_started && path && (strstr(path, "streams\\intro") || strstr(path, "streams/intro")) && !g_intro) {
        g_t_intro = now_ms();
        g_intro = 1;
    }
}

void versus_card_before(const char *text)
{
    if (g_on && text && !strcmp(text, "Game.StartGame()")) {
        g_started = 1;
        g_intro = 0;
        g_seen_other = 0;
        g_t_start = now_ms();
    }
}

extern void fighter_banks_diag_frame(void);

void versus_card_frame(void)
{
    fighter_banks_diag_frame();
    long long now;
    if (!g_on) return;
    now = now_ms();
    if (towers_state() != TOWERS_IDLE || now - g_t_info > 90000) { g_on = 0; return; }
    if (!g_started) return;
    if (g_intro && now - g_t_intro > 300) {
        g_on = 0;
        fprintf(stderr, "[VSCARD] the fight is starting: the loading card is done (%lld ms after the game started it)\n", now - g_t_start);
        return;
    }
    if (MEM32(G_PHASE) != 1u) g_seen_other = 1;
    /* the fight is live: its phase is 1 (a phase left at 1 by an old fight does not count until it has changed, or 15 s have passed) */
    if (MEM32(G_PHASE) == 1u && (g_seen_other || now - g_t_start > 60000)) {
        g_on = 0;
        fprintf(stderr, "[VSCARD] the fight is live: the loading card is done (%lld ms after the game started it)\n", now - g_t_start);
    }
}

int versus_card_get(int ids[4], int *count)
{
    if (!g_on) return 0;
    memcpy(ids, g_ids, sizeof g_ids);
    *count = g_n;
    return 1;
}
