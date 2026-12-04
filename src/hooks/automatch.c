/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on FFNY Online's src/hooks/automatch.c, Copyright (c) 2026 sweeax-exe (FFNY Online). */
/* [ps5 port] Starting a match without the menus. See automatch.h.
 *
 * The front end hands the game a match through FuncCall strings (Game.SetMatchType, Controller.ControllerSetup,
 * Game.ChooseVenue, Game.StartGame, ...). This replays the sequence FFNY Online logs for a Versus run, with the
 * requested values, on the game thread (the FuncCall hook), once the main menu, or the battle match-type screen a
 * match's summary leads back to, has settled.
 *
 * Cut down from FFNY Online: no netplay, created fighters, online difficulty, held calls, probe or test queue.
 * Skins are not ported (the default look). The request comes from the overlay thread, the sequence runs on the game
 * thread. Progress is logged as [AUTOMATCH] lines. RECOMP_AUTOMATCH="type=0,venue=1,f0=55,p0=0,f1=22,p1=-1"
 * (pads: -1 is the CPU) arms one at start-up, as in FFNY Online. */
#include "host.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include "recomp/gen/recomp_types.h"
#include "automatch.h"
#include "towers.h"
#include "guest_call.h"

/* The idle main menu makes only a handful of FuncCalls (its music and sounds), so the sequence runs at the menu
 * music's start, or after a few calls with no MemCard call in between. */
#define SETTLE_CALLS 4

static AutoMatch g_req;
static int g_armed;                         /* set by the overlay thread (release), cleared on the game thread */
static int g_on_menu, g_quiet, g_running, g_env_read;

/* battle/cmtype (where a match's summary leads) sets itself up after its music: Audio.PlayMusic(),
 * Game.ResetMatchTypeList(), Game.ResetMatchData(). A sequence run at the music had its setup wiped after
 * StartGame, so on cmtype the sequence waits for the screen's own Game.ResetMatchData(). */
static int g_cmtype, g_cmtype_reset;

static int settled(const char *text)
{
    if (g_cmtype)
        return g_cmtype_reset && (g_quiet >= SETTLE_CALLS || !strcmp(text, "Game.ResetMatchData()"));
    return g_quiet >= SETTLE_CALLS || !strcmp(text, "Audio.PlayMusic()");
}

void automatch_request(const AutoMatch *m)
{
    AutoMatch r = *m;
    if (r.count < 2) r.count = 2;
    if (r.count > 4) r.count = 4;
    g_req = r;
    __atomic_store_n(&g_armed, 1, __ATOMIC_RELEASE);
    fprintf(stderr, "[AUTOMATCH] armed: type %d, venue %d, %d fighters\n", r.type, r.venue, r.count);
}

int automatch_pending(void)
{
    return __atomic_load_n(&g_armed, __ATOMIC_ACQUIRE) || g_running;
}

/* "type=0,venue=1,f0=55,p0=0,f1=22,p1=-1" -> a request. */
static void request_text(const char *e)
{
    AutoMatch m;
    char key[8];
    int value, n = 0;
    if (!e || !*e) return;
    memset(&m, 0, sizeof(m));
    m.venue = 1;
    m.fighter[0] = 55; m.fighter[1] = 22; m.pad[0] = 0; m.pad[1] = -1;
    while (*e) {
        if (sscanf(e, "%7[a-z0-9]=%d%n", key, &value, &n) == 2) {
            if (!strcmp(key, "type")) m.type = value;
            else if (!strcmp(key, "rules")) m.rules = value;
            else if (!strcmp(key, "venue")) m.venue = value;
            else if (key[0] == 'f' && key[1] >= '0' && key[1] <= '3') m.fighter[key[1] - '0'] = value;
            else if (key[0] == 'p' && key[1] >= '0' && key[1] <= '3') m.pad[key[1] - '0'] = value;
            if (key[0] == 'f' && key[1] >= '0' && key[1] <= '3' && key[1] - '0' + 1 > m.count) m.count = key[1] - '0' + 1;
        }
        e += n ? n : 1;
        n = 0;
        while (*e == ',' || *e == ' ') e++;
    }
    if (m.count < 2) m.count = 2;
    automatch_request(&m);
}

static void call(const char *format, ...)
{
    char command[160];
    va_list args;
    unsigned int result;
    va_start(args, format);
    vsnprintf(command, sizeof(command), format, args);
    va_end(args);
    result = defjam_fe_call(command);
    fprintf(stderr, "[AUTOMATCH] %s -> %s\n", command, result ? "ok" : "0");
}

/* [ps5 port] A Tower fights every floor at the floor's own level, whatever the player's Options say: the Options
 * difficulty decides the CPU's AI block and the slots' difficulty words when the match is set up, so a Tower on
 * Hard in the Options was Hard on floor 1 (FFNY Online's difficulty_for_online does the same, always at Hard). The
 * player's own setting comes back on a menu once no floor is waiting. */
static int g_saved_difficulty = -1;

static int fe_number(const char *command)
{
    unsigned int p = defjam_fe_call(command), k;
    char text[16];
    if (p < 16) return (int)p;
    for (k = 0; k < sizeof(text) - 1; k++) {
        char c = (char)MEM8(p + k);
        if (!c) break;
        text[k] = (char)tolower((unsigned char)c);
    }
    text[k] = 0;
    if (text[0] >= '0' && text[0] <= '9') return atoi(text);
    if (strstr(text, "easy")) return 0;
    if (strstr(text, "med") || strstr(text, "norm")) return 1;
    if (strstr(text, "hard")) return 2;
    return -1;
}

static void difficulty_for_floor(int want)
{
    if (want < 0 || want > 2) return;
    if (g_saved_difficulty < 0) {
        g_saved_difficulty = fe_number("Option.GetDifficulty()");
        fprintf(stderr, "[AUTOMATCH] the player's difficulty is %d; this floor uses %d\n", g_saved_difficulty, want);
        if (g_saved_difficulty < 0) g_saved_difficulty = -2;     /* unreadable: left alone afterwards */
    }
    call("Option.SetDifficulty(%d)", want);
}

static void difficulty_back(void)
{
    if (g_saved_difficulty == -2) { g_saved_difficulty = -1; return; }
    if (g_saved_difficulty < 0) return;
    call("Option.SetDifficulty(%d)", g_saved_difficulty);
    g_saved_difficulty = -1;
}

static void run_sequence(void)
{
    const AutoMatch *m = &g_req;
    int i, humans = 0;
    g_running = 1;
    __atomic_store_n(&g_armed, 0, __ATOMIC_RELEASE);
    for (i = 0; i < m->count; i++) if (m->pad[i] >= 0) humans++;
    if (m->difficulty) difficulty_for_floor(m->difficulty - 1);
    call("Game.StartBattleMode()");
    call("Game.ResetMatchTypeList()");
    call("Game.ResetMatchData()");
    call("Game.SetMatchType(%d)", m->type);
    call("Game.SetMatchRules(%d)", m->rules);
    call("Controller.ControllerBind(-1)");
    for (i = 0; i < m->count; i++) if (m->pad[i] >= 0) call("Controller.ControllerBind(%d)", m->pad[i]);
    /* no profile linked to the pad (-1), as every automatch has it */
    for (i = 0; i < m->count; i++) if (m->pad[i] >= 0) call("MemCard.SetBMCurrentUserIndex(%d,%d)", m->pad[i], -1);
    call("Battle.LoadCreatePlayerData(%d)", humans);
    call("Controller.ControllerSetup(-1,0,0,0)");
    /* each slot's controller number (setup entry byte 4), which the match summary reads */
    for (i = 0; i < m->count; i++) call("Controller.ControllerReturn(%d)", i);
    call("Game.ResetFighterList()");
    for (i = 0; i < m->count; i++)
        call("Controller.ControllerSetup(%d,%d,%d,%d)", i, m->pad[i], m->fighter[i], i);
    call("Game.ResetVenueList(0)");
    call("Game.ChooseVenue(%d)", m->venue);
    call("Controller.GetCustomControlMap()");
    call("Game.GetMatchInfo()");
    call("Game.StartGame()");
    g_running = 0;
    fprintf(stderr, "[AUTOMATCH] sequence done\n");
    fflush(stderr);
}

void automatch_on_funccall(const char *text)
{
    unsigned int keep = g_eax;
    if (!g_env_read) { g_env_read = 1; request_text(getenv("RECOMP_AUTOMATCH")); }
    /* [ps5 port] the main menu's ONLINE tile opens the Towers screen (the overlay) */
    if (!strcmp(text, "Online.Open()")) {
        fprintf(stderr, "[TOWERS] the ONLINE tile: opening the Towers screen\n");
        towers_ui_request();
    }
    towers_on_funccall(text);       /* the floor's result on a menu, the results' prompt, the climb's sound */
    if (g_running) { g_eax = keep; return; }
    /* the main menu, or the battle match-type screen the summary of a match returns to */
    if (strstr(text, "intMain/mainMenu.swf") || strstr(text, "GetScreenInfo(battle/cmtype")) {
        g_on_menu = 1;
        g_quiet = 0;
        g_cmtype = strstr(text, "GetScreenInfo(battle/cmtype") != NULL;
        g_cmtype_reset = 0;
        if (!__atomic_load_n(&g_armed, __ATOMIC_ACQUIRE)) difficulty_back();    /* no floor is waiting */
    }
    else if (strstr(text, "GetScreenInfo(")) g_on_menu = g_cmtype = 0;
    if (g_cmtype && !strcmp(text, "Game.ResetMatchData()")) {
        g_cmtype_reset = 1;                         /* the screen's own setup is done */
        g_quiet = 0;
    }
    if (!strncmp(text, "MemCard.", 8)) g_quiet = 0;
    else if (g_on_menu) g_quiet++;
    if (__atomic_load_n(&g_armed, __ATOMIC_ACQUIRE) && g_on_menu && settled(text)) {
        g_on_menu = 0;
        run_sequence();
    }
    g_eax = keep;           /* the front end gets its own call's answer back */
}

/* Game.Rematch() on the results: the tower answers it (No: the next floor is the tower's to decide). 1 when it did. */
static int hold_funccall(const char *text)
{
    return !strcmp(text, "Game.Rematch()") ? towers_rematch_request() : 0;
}

/* One front-end command on the game thread, as a menu would send it: the Towers' own hold first, else the command
 * itself, then the same hooks the FuncCall hook runs. The caller's guest registers and FP stack come back as they
 * were. */
unsigned int defjam_menu_call(const char *text)
{
    unsigned int r = 0;
    GuestRegs saved;
    guest_regs_save(&saved);
    if (!hold_funccall(text)) {
        r = defjam_fe_call(text);
        automatch_on_funccall(text);
    }
    guest_regs_restore(&saved);
    return r;
}
