/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (c) 2026 sweeax-exe (FFNY Online) */
/* Towers (T0): the game side. See towers.h and community/tower-mode-design.md. */
#define _CRT_SECURE_NO_WARNINGS
#include "host.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <time.h>
#if !defined(_WIN32)
#include <sys/stat.h>
#endif
#include "recomp/gen/recomp_types.h"
/* [ps5 port] Offline Towers for the PS5 port: sweeax-exe's towers.c (FFNY Online) with the account service, the
 * anti-cheat clock, the Weekly, Team Tower Online and the test threads cut; the climber may be RANDOM, the pool is
 * what this PC has (community fighters included), the Rematch prompt answers itself and the next floor starts by
 * itself after a win; a lost or cleared run asks for its stats screen (towers_ui_take_request). */
#include "towers.h"
#include "towers_ai.h"
#include "versus_card.h"       /* [ps5 port] the loading card of a battle-mode fight */
#include "guest_call.h"
#include "automatch.h"
#include "fighter_banks.h"
#include "new_fighter_places.h"
#include "online_data.h"
#include "towers_offline.h"
#include "custom_music.h"      /* [ps5 port] custom music (mods/music): ticked from the frame hook */

#define ACTORS          0x003B92E0u     /* the four fighter records (openworld.c, test_control.c) */
#define STRIDE          0x12E8u
#define F_SLOT          0x28u           /* 0xFFFFFFFF: no fighter in this record */
#define F_HEALTH_NOW    0x350u
#define F_HEALTH_TOP    0x354u
#define F_HEALTH_SHARE  0x35Cu
#define F_STUN          0x374u          /* the stun meter (dizzy.md); builds 97-107 wrote the start "momentum" here */
#define MOMENTUM_FULL   100.0f          /* the momentum meter's top (+0x364: floor 20, 98/99 the Blazin' snap) */
#define G_SLOT_LEVEL    0x003B90A8u     /* each fighter slot's difficulty word (netplay.c cpu_level_apply) */
#define G_PHASE         0x003B8F30u     /* the match's phase: 1 fighting, 2 decided, 3 finished */
#define G_WINNER        0x003B8F40u     /* the winner's slot (phase 3) */
#define G_WINNER_FIRST  0x003B8F3Cu     /* the winner slot the decision writes first (phase 2) */
#define G_MATCH_FLAGS   0x003B9054u     /* bit 0x08: the match is over */
#define G_RESULTS       0x003BE130u     /* the result history: 16-byte records, u16 code at +0xE */
#define G_RESULT_COUNT  0x003BE624u
#define RESULTS_MAX     ((G_RESULT_COUNT - G_RESULTS) / 0x10u)
#define PLAYER_LEVEL    1u              /* the climber's own slot word: Normal (the momentum scale reads slot 0's) */
/* build 108, The Weekly's twists (docs/research/cheat-menu.md, dizzy.md): the tank (regeneration's ceiling), the
 * fields sub_001A4F30 derives from the maximum (+0x360, the stun cap +0x378 = half of it), the real momentum meter
 * (the Blazin' meter +0x364, 0..100) and its timer and state (+0x93E bit 0 ready, bit 1 active) */
#define F_HEALTH_TANK   0x358u
#define F_STUN_CAP      0x378u
#define F_METER         0x364u
#define F_BLAZIN_TIME   0x368u
#define F_BLAZIN        0x93Eu
#define METER_READY     0x42C60000u     /* 99.0: Blazin' ready, as the game parks it */
#define BLAZIN_TIME     0x44E10000u     /* 1800.0 */
#define MOMENTUM_AFTER  300u            /* fighting steps (5 s) before the hold starts: one given in the walk-in stopped
                                           the match (cheats.c max_blazin) */
extern void sub_001A5190(void);         /* momentum gain (record, amount) */
extern void sub_000B0130(void);         /* Blazin' ready: the HUD and the sound (slot, 1) */

static CRITICAL_SECTION g_cs;
static INIT_ONCE g_once = INIT_ONCE_STATIC_INIT;

static TowerRun g_run;                  /* the run under way (or just ended) */
static int g_state = TOWERS_IDLE;
static unsigned long long g_since;
#define TOWER_FFA_MODE 99               /* [ps5 port] TowerRun.twist of a Free For All run (the Uptown slot) */
#define RUN_FFA() (g_run.tower == TOWER_UPTOWN && g_run.twist == TOWER_FFA_MODE)
static int g_start_ffa;                 /* a Free For All run is being started */
static int g_start_venue = -1;          /* [ps5 port] the ONE VENUE modifier's venue (venue.xml feID), -1: drawn by the seed */
static int g_partner_cpu;               /* the Tag Team partner is a CPU (player 2's pad -1) */
static int g_pm_done;                   /* the CPU partner's starting momentum is set */
static int g_test_floor_req;            /* the Towers screen's test: start the climb on this floor */
static int g_start_mods;                  /* [ps5 port] the modifiers the next climb starts with (TOWER_MOD_*) */
#define SINGLE_FLOORS 100               /* a Single Man climb: at most 100 floors */
#define FFA_FLOORS 20                   /* a Free For All climb: at most 20 floors of three new opponents */
extern void towers_set_team_bosses(const int ids[3][2]);     /* towers_rules.c */
#define PARTNER_CPU() (TOWER_IS_TEAM(g_run.tower) && g_partner_cpu)
static volatile LONG g_ui_request;      /* the overlay should show the Towers screen */
static int g_window_due;
static int g_last_floor, g_last_opp = -1, g_last_venue = -1, g_save_point, g_left, g_new_best, g_best_before;
static TowerFloorRules g_rules;         /* the fight's */
static int g_match_seen, g_decided, g_winner, g_draw, g_end_health;
static int g_fight_live;                /* [ps5 port] the fight itself began (the match's phase was 1): the card is done */
static unsigned g_step;
static unsigned long long g_fight_t0;
static unsigned g_hit_start, g_hit_step, g_hit_health, g_hit_update, g_hit_frame;   /* which hooks fire (logged) */
static float g_poll_prev[4];
static int g_poll_have;
static int g_in_fb;                 /* the per-frame fallback is calling the hook body */
static unsigned long long g_decided_at;     /* when the floor's winner was read */
static void towers_step_impl(void);
static void towers_start_impl(void);
static int g_momentum_done;
static int g_draw_loss;                 /* the run ended on a second draw on its floor */
static int g_cpu_end_health;            /* the CPU's health % when the fight was decided (the report) */
static int g_last_opp2 = -1;            /* build 106: the team floor's second CPU just fought */
/* build 108, The Weekly's twists in the fight */
static int g_glass_done, g_hits_scaled, g_momentum_refills;
static unsigned g_fighting_steps;

/* The results' Rematch prompt (YES / NO) has no place in a run. Build 100 armed its answer at the reward save and
 * sent it from the NEXT front-end call: a player who sat on the prompt made none, so it never came (report #204).
 * Build 101: armed when the rewards screen opens (Game.UpdateMatchRewardsPoints: after a loss it opens on the prompt,
 * no save, no further call; seen in a test with no presses) unless it asks for its text at once (Game.GetLanguage:
 * earnings to show first), and at the reward save (the prompt follows it after a win); sent from the game's update
 * (towers_on_update, on the game thread between two updates, which runs while the prompt waits for input)
 * TOWERS_REMATCH_AUTO_MS later, never while a screen loads; through the menu's own
 * Game.Rematch() path, which towers_rematch_request turns into No (win: the next floor, loss: the run is over).
 * Disarmed when the results go on by another way (No chosen: Game.GetHeroFighterNumber, Game.Quit, Game.Rematch). */
#define TOWERS_REMATCH_AUTO_MS 1200ull      /* the Rematch menu is up by then */
static volatile ULONGLONG g_rematch_at;     /* when the results' Rematch menu is answered by itself (0: not due) */
static int g_results_on;                    /* the floor's results are up (its summary was asked for) */
static int g_results_left;                  /* ... and answered (their Game.Quit() sent): never twice */
static ULONGLONG g_rewards_at;              /* the rewards screen opened then (0: not just now) */

/* the file */
static TowerRun g_saved[TOWER_COUNT];
static int g_have[TOWER_COUNT], g_best[TOWER_COUNT], g_loaded;
static int g_resolved_tower, g_resolved_floor;  /* a fight left open at the last close, ended at this start */

static void net_left_open(const TowerRun *run, int floor);     /* below: the report of such a fight */
static void net_end(const TowerRun *run, const char *why);     /* ... and of a run given up */

/* ---------------------------------------------------------------- the fight's input log (T1)
 * The climber's pad bits each fight step (the fighter record's held bits, as test_control.c reads them), run-length
 * coded as (bits u32, steps u16) pairs. Kept for the floor just fought; the account service asks for it (log=1)
 * only when the run is in a top 10, and deletes it after its retention window (privacy page). */
#define F_PAD_HELD      0x9E0u
#define INPUT_LOG_MAX   8000            /* pairs: 48 KiB */
static unsigned char g_log[INPUT_LOG_MAX * 6];
static int g_log_pairs;
static uint32_t g_log_bits;
static unsigned g_log_count;

static void log_flush(void)
{
    unsigned char *p;
    if (!g_log_count || g_log_pairs >= INPUT_LOG_MAX) return;
    p = g_log + g_log_pairs * 6;
    p[0] = (unsigned char)g_log_bits; p[1] = (unsigned char)(g_log_bits >> 8);
    p[2] = (unsigned char)(g_log_bits >> 16); p[3] = (unsigned char)(g_log_bits >> 24);
    p[4] = (unsigned char)g_log_count; p[5] = (unsigned char)(g_log_count >> 8);
    g_log_pairs++;
    g_log_count = 0;
}

static void log_step(uint32_t bits)
{
    if (g_log_count && (bits != g_log_bits || g_log_count == 0xFFFFu)) log_flush();
    g_log_bits = bits;
    g_log_count++;
}

/* [ps5 port] offline: no anti-cheat clock */
#define ac_start() ((void)0)
#define ac_stop()  ((void)0)

static CRITICAL_SECTION g_qcs;          /* the account service's queue (below) */

static BOOL CALLBACK init_once(PINIT_ONCE o, PVOID p, PVOID *c)
{
    (void)o; (void)p; (void)c;
    InitializeCriticalSection(&g_cs);
    InitializeCriticalSection(&g_qcs);
    return TRUE;
}
static void lock(void) { InitOnceExecuteOnce(&g_once, init_once, NULL, NULL); EnterCriticalSection(&g_cs); }
static void unlock(void) { LeaveCriticalSection(&g_cs); }

static int env_int(const char *name, int dflt)
{
    const char *v = getenv(name);
    return v && *v ? atoi(v) : dflt;
}

static void set_state(int s)
{
    g_state = s;
    g_since = GetTickCount64();
}

/* ---------------------------------------------------------------- the run file (<data>/towers.json) */

/* The data folder: DEFJAM_DATA, else the settings file's folder (pc_ui_actions.cpp folder_path does the same). */
static int data_dir(char *out, size_t size)
{
    const char *env = getenv("DEFJAM_DATA"), *ini = (const char *)0, *slash;
    if (env && *env) { snprintf(out, size, "%s", env); return 1; }
    if (!ini || !*ini) return 0;
    slash = strrchr(ini, '\\');
    if (!slash) slash = strrchr(ini, '/');
    if (!slash) { snprintf(out, size, "."); return 1; }
    snprintf(out, size, "%.*s", (int)(slash - ini), ini);
    return 1;
}

/* T1 (build 97): <data>/save/ffny/towers.json, inside the save area the launcher's cloud saves take (cloud_saves.cpp);
 * T0 kept it at <data>/towers.json (old: 1 gives that path, read once and moved). */
static int file_path_at(char *out, size_t size, int old)
{
    char data[1024];
    const char *test = getenv("RECOMP_TOWERS_FILE");
    if (test && *test) { if (old) return 0; snprintf(out, size, "%s", test); return 1; }
    if (!data_dir(data, sizeof data)) return 0;
    if (old) snprintf(out, size, "%s" HOST_SEP "towers.json", data);
    else snprintf(out, size, "%s" HOST_SEP "save" HOST_SEP "ffny" HOST_SEP "towers.json", data);
    return 1;
}

static int file_path(char *out, size_t size) { return file_path_at(out, size, 0); }

static void make_parent(const char *path)
{
    char dir[1024];
    char *slash;
    snprintf(dir, sizeof dir, "%s", path);
    slash = strrchr(dir, HOST_SEP_CHAR);
    if (!slash) return;
    *slash = 0;
#if defined(_WIN32)
    CreateDirectoryA(dir, NULL);
#else
    {   /* [ps5 port] every level (the save folder may not exist yet) */
        char *p;
        for (p = dir + 1; *p; p++)
            if (*p == '/') { *p = 0; mkdir(dir, 0755); *p = '/'; }
        mkdir(dir, 0755);
    }
#endif
}

static void file_store(void);

static void file_load(void)
{
    char path[1024], old[1024];
    FILE *f;
    static char text[TOWER_COUNT * (TOWER_MAX_ROSTER * 8 + 2048) + 256];
    size_t n;
    int moved = 0, t;
    if (g_loaded) return;
    g_loaded = 1;
    memset(g_have, 0, sizeof g_have);
    memset(g_best, 0, sizeof g_best);
    if (!file_path(path, sizeof path)) return;
    if (!(f = fopen(path, "rb")) && file_path_at(old, sizeof old, 1) && (f = fopen(old, "rb")) != NULL) moved = 1;
    if (!f) return;
    n = fread(text, 1, sizeof text - 1, f);
    fclose(f);
    text[n] = 0;
    if (!towers_file_read(text, g_saved, g_have, g_best)) {
        fprintf(stderr, "[TOWERS] %s is not a run file: ignored\n", moved ? old : path);
        return;
    }
    fprintf(stderr, "[TOWERS] run file%s: best %d / %d, saved runs: Uptown %s, Five Boroughs %s\n",
            moved ? " (moved into the save area)" : "", g_best[0], g_best[1], g_have[0] ? "yes" : "no",
            g_have[1] ? "yes" : "no");
    /* the anti-quit rule (T1, owner 2026-11-19): a fight that was under way when the file was last written means the
     * game closed, crashed or was ended in it: that run ends on that floor now, as a loss */
    for (t = 0; t < TOWER_COUNT; t++) {
        int beaten;
        if (!g_have[t] || !towers_pending_is_loss(&g_saved[t], &beaten)) continue;
        fprintf(stderr, "[TOWERS] %s: the game closed during floor %d's fight: the run waits on that floor (%d floors beaten)\n",
                towers_name(t + 1), g_saved[t].in_fight, beaten);
        g_saved[t].in_fight = 0;       /* [ps5 port] offline nothing is lost */
        moved = 1;
    }
    if (moved) {
        file_store();
        if (file_path_at(old, sizeof old, 1)) remove(old);
    }
}

int towers_resolved_take(int *tower, int *floor)
{
    int got;
    lock();
    file_load();
    got = g_resolved_tower;
    if (got) {
        if (tower) *tower = g_resolved_tower;
        if (floor) *floor = g_resolved_floor;
        g_resolved_tower = 0;
    }
    unlock();
    return got != 0;
}

static void file_store(void)
{
    char path[1024], tmp[1100];
    static char text[TOWER_COUNT * (TOWER_MAX_ROSTER * 8 + 2048) + 256];
    const TowerRun *runs[TOWER_COUNT];
    FILE *f;
    int t, n;
    for (t = 0; t < TOWER_COUNT; t++) runs[t] = g_have[t] ? &g_saved[t] : NULL;
    n = towers_file_write(runs, g_best, text, (int)sizeof text);
    if (!n || !file_path(path, sizeof path)) return;
    make_parent(path);
    snprintf(tmp, sizeof tmp, "%s.tmp", path);
    if (!(f = fopen(tmp, "wb"))) { fprintf(stderr, "[TOWERS] cannot write %s\n", tmp); return; }
    fwrite(text, 1, (size_t)n, f);
    fclose(f);
#if defined(_WIN32)
    if (!MoveFileExA(tmp, path, MOVEFILE_REPLACE_EXISTING)) remove(tmp);
#else
    if (rename(tmp, path)) remove(tmp);
#endif
}

static void save_run(void)
{
    file_load();
    g_saved[g_run.tower - 1] = g_run;
    g_have[g_run.tower - 1] = 1;
    file_store();
    fprintf(stderr, "[TOWERS] run saved: %s, floor %d of %d\n", towers_name(g_run.tower), g_run.floor, g_run.floors);
}

static void drop_saved(int tower)
{
    file_load();
    if (tower < 1 || tower > TOWER_COUNT) return;
    g_have[tower - 1] = 0;
    file_store();
}

int towers_saved(int tower, TowerRun *out)
{
    int have;
    if (tower < 1 || tower > TOWER_COUNT) return 0;
    lock();
    file_load();
    have = g_have[tower - 1];
    if (have && out) *out = g_saved[tower - 1];
    unlock();
    return have;
}

void towers_forget(int tower)
{
    lock();
    file_load();
    if (tower >= 1 && tower <= TOWER_COUNT && g_have[tower - 1]) net_end(&g_saved[tower - 1], "new");
    drop_saved(tower);
    unlock();
}

int towers_best(int tower)
{
    int b;
    if (tower < 1 || tower > TOWER_COUNT) return 0;
    lock();
    file_load();
    b = g_best[tower - 1];
    unlock();
    return b;
}

/* ---------------------------------------------------------------- the roster */

static int pool_of(int tower, int *pool, int max)
{
    const OnlineFighter *list;
    int n = online_fighters(&list), i, m = 0;
    for (i = 0; i < n && m < max; i++) pool[m++] = list[i].id;
    if (tower == TOWER_FIVE_BOROUGHS || tower == TOWER_TEAM_COMMUNITY || tower == TOWER_WEEKLY || g_start_ffa) {      /* [update 49] the Weekly too */
        n = online_new_fighters(&list);
        for (i = 0; i < n && m < max; i++) pool[m++] = list[i].id;
        if (fighter_banks_ready())
            for (i = 0; i < fighter_banks_count() && m < max; i++) {
                const FighterBanksEntry *e = fighter_banks_at(i);
                if (e) pool[m++] = e->id;
            }
    }
    return m;
}

static int venues_of(int *venues, int max)
{
    const OnlineVenue *list;
    int n = online_venues(&list), i, m = 0;
    for (i = 0; i < n && m < max; i++)
        if (list[i].fe_id >= 1 && list[i].fe_id <= 63) venues[m++] = list[i].fe_id;
    return m;
}

int towers_floors_now(int tower)
{
    static int pool[TOWER_MAX_ROSTER];
    int n = pool_of(tower, pool, TOWER_MAX_ROSTER);
    if (TOWER_IS_TEAM(tower)) return n > 3 ? (n - 2) / 2 : 0;     /* two players, two CPUs a floor */
    return n > 1 ? n - 1 : 0;      /* the climber's own pick is never an opponent */
}

/* This PC can set the fighter up: a stock fighter's row, a new fighter's place, a community fighter's bank record. */
static int fighter_here(int id)
{
    if (id >= FB_FIRST_LOGICAL) return fighter_banks_find(id) != NULL;
    if (new_fighter_is_place(id)) {
        const OnlineFighter *nf;
        int n = online_new_fighters(&nf), i;
        for (i = 0; i < n; i++) if (nf[i].id == id) return 1;
        return 0;
    }
    return online_fighter_has_row(id);
}

/* [ps5 port] Offline Towers: nothing here talks to an account service. */
static char g_start_error[200];
static int g_net_bosses;
static char g_net_why[24];
static int g_start_f2 = -1, g_start_s2;
static TowerWeekly g_weekly;
static int g_weekly_stale;
const char *towers_start_error(void) { return g_start_error; }
static int net_on(void) { return 0; }
static int weekly_allowed(void) { return 0; }
static int weekly_fetch(void) { return 0; }
static void net_left_open(const TowerRun *run, int floor) { (void)run; (void)floor; }
static void net_end(const TowerRun *run, const char *why) { (void)run; (void)why; }
static void net_fight(const TowerRun *run, int floor, const char *event, const char *result, unsigned steps, int me_pct,
                      int cpu_pct, int draw) { (void)run;(void)floor;(void)event;(void)result;(void)steps;(void)me_pct;(void)cpu_pct;(void)draw; }
static int net_start(int tower, int fighter, int skin, int *pool, int *pool_n, const int *venues, int venue_n,
                     uint32_t *seed, char *run, int *board, char *why, int why_size)
{ (void)tower;(void)fighter;(void)skin;(void)pool;(void)pool_n;(void)venues;(void)venue_n;(void)seed;(void)run;(void)board;(void)why;(void)why_size; return 0; }
int towers_signed_in(void) { return 0; }
int towers_weekly(TowerWeekly *out) { (void)out; return 0; }
int towers_weekly_status(void) { return -1; }
void towers_net_text(char *out, int size) { if (size > 0) out[0] = 0; }

/* ---------------------------------------------------------------- the fights */
/* ---------------------------------------------------------------- the fights */

/* Build 101: the fixed bosses (towers_place_bosses), for an offline run or when the service does the same. */
/* [ps5 port] the Team Towers' chapter bosses by name: floor 10 Lauryn Hill + Erykah Badu, floor 20 D-Mob + Sticky
 * Fingaz, floor 30 Diddy + Crow. A fighter this build does not have falls back to the story's pair for that chapter. */
static int name_has(const char *name, const char *key)
{
    size_t n = strlen(name), k = strlen(key), i, j;
    if (!k) return 0;
    for (i = 0; i + k <= n; i++) {
        for (j = 0; j < k; j++) if (tolower((unsigned char)name[i + j]) != tolower((unsigned char)key[j])) break;
        if (j == k) return 1;
    }
    return 0;
}

static int roster_find_name(const char *key1, const char *key2)
{
    int i, len = towers_roster_len(&g_run);
    for (i = 0; i < len; i++) {
        const char *nm = online_fighter_name(g_run.roster[i]);
        if (nm && (name_has(nm, key1) || (key2 && name_has(nm, key2)))) return g_run.roster[i];
    }
    return -1;
}

static void team_boss_names(void)
{
    int ids[3][2], c, i, len = towers_roster_len(&g_run);
    ids[0][0] = roster_find_name("lauryn", NULL);
    ids[0][1] = roster_find_name("erykah", "badu");
    ids[1][0] = 59;                                     /* D-Mob (the story's) */
    ids[1][1] = 57;                                     /* Sticky Fingaz (the story's) */
    ids[2][0] = roster_find_name("diddy", "puff daddy");
    ids[2][1] = 58;                                     /* Crow */
    for (c = 0; c < 3; c++)
        for (i = 0; i < 2; i++) {
            int k, here = 0;
            for (k = 0; k < len; k++) here |= g_run.roster[k] == ids[c][i];
            if (!here) ids[c][i] = -1;
        }
    towers_set_team_bosses((const int (*)[2])ids);
    fprintf(stderr, "[TOWERS] Tag Team chapter bosses: floor 10 %d + %d, floor 20 %d + %d, floor 30 %d + %d (-1: the story's pair)\n",
            ids[0][0], ids[0][1], ids[1][0], ids[1][1], ids[2][0], ids[2][1]);
}

static void place_bosses(void)
{
    int n;
    if (TOWER_IS_TEAM(g_run.tower)) team_boss_names();
    n = towers_place_bosses(&g_run);
    fprintf(stderr, "[TOWERS] %s: %d fixed boss%s placed (top floor: fighter %d)\n", towers_name(g_run.tower), n,
            n == 1 ? "" : "es", towers_opponent(&g_run, g_run.tower == TOWER_UPTOWN || TOWER_IS_TEAM(g_run.tower) ? g_run.floors :
                                                         g_run.floors / TOWER_CHAPTER * TOWER_CHAPTER));
    if (TOWER_IS_TEAM(g_run.tower))
        fprintf(stderr, "[TOWERS] %s: the top floor's pair %d + %d\n", towers_name(g_run.tower), towers_opponent(&g_run, g_run.floors),
                towers_opponent2(&g_run, g_run.floors));
}

static void test_overrides(int fixed_bosses)
{
    /* tests: RECOMP_TEST_TOWERS_OPPONENT=<floor>:<id> puts fighter id on that floor (swapped with its own floor);
     * RECOMP_TEST_TOWERS_FLOORS=<n> then makes the tower n floors tall (the top within reach of a short test; the
     * fixed bosses are placed again in it, so a boss put on the new top floor by the first stays there) */
    const char *v = getenv("RECOMP_TEST_TOWERS_OPPONENT");
    int cap = env_int("RECOMP_TEST_TOWERS_FLOORS", 0);
    int team = TOWER_IS_TEAM(g_run.tower);
    if (v && strchr(v, ':')) {
        int floor = atoi(v), id = atoi(strchr(v, ':') + 1), i, at = -1, len = towers_roster_len(&g_run);
        int slot = team ? 2 * floor - 2 : floor - 1;
        if (!strcmp(strchr(v, ':') + 1, "community"))     /* the first community fighter beyond the places */
            id = fighter_banks_ready() && fighter_banks_count() > 0 ? fighter_banks_at(0)->id : -1;
        for (i = 0; i < len; i++) if (g_run.roster[i] == id) at = i;
        if (floor >= 1 && floor <= g_run.floors && id >= 0 && (at >= 0 || !team)) {
            if (at >= 0) { g_run.roster[at] = g_run.roster[slot]; }
            else if (g_run.floors < TOWER_MAX_ROSTER) { g_run.roster[g_run.floors++] = g_run.roster[slot]; }
            g_run.roster[slot] = id;
            g_run.roster_hash = towers_roster_hash(g_run.roster, towers_roster_len(&g_run));
            fprintf(stderr, "[TOWERS] test: fighter %d on floor %d\n", id, floor);
        }
    }
    if (cap > 0 && cap < g_run.floors) {
        g_run.floors = cap;
        if (team) g_run.roster_n = 2 * cap;
        g_run.roster_hash = towers_roster_hash(g_run.roster, towers_roster_len(&g_run));
        fprintf(stderr, "[TOWERS] test: the tower is %d floors tall\n", cap);
        if (fixed_bosses) place_bosses();
    }
    {   /* tests (the CPU measurements): RECOMP_TEST_TOWERS_FLOOR=<n> starts the climb on floor n */
        int at = env_int("RECOMP_TEST_TOWERS_FLOOR", 0);
        if (g_test_floor_req > 1) at = g_test_floor_req;
        if (at > 1 && at <= g_run.floors) {
            g_run.floor = at;
            fprintf(stderr, "[TOWERS] test: the climb starts on floor %d\n", at);
            if (team)
                fprintf(stderr, "[TOWERS] test: floor %d is %d (%s) + %d (%s)\n", at, towers_opponent(&g_run, at),
                        online_fighter_name(towers_opponent(&g_run, at)), towers_opponent2(&g_run, at),
                        online_fighter_name(towers_opponent2(&g_run, at)));
        }
    }
}

/* Tests (the CPU measurements): RECOMP_TEST_TOWERS_REPEAT=<n>: the first n fights of the session end like a draw
 * whatever their result (the same floor again, nothing counted), then the run goes on as usual. 1 when this fight
 * was such a repeat. */
static int test_repeat(int beaten)
{
    static int fights;
    int n = env_int("RECOMP_TEST_TOWERS_REPEAT", 0);
    if (n <= 0 || fights >= n) return 0;
    fights++;
    fprintf(stderr, "[TOWERS] test: repeat %d of %d on floor %d%s\n", fights, n, beaten, fights == n ? " (repeats done)" : "");
    set_state(TOWERS_DRAW);
    return 1;
}

/* The floor's fight: skip floors whose fighter this PC cannot set up, then ask automatch for it. */
/* Free For All: floor f's other two CPUs, from the roster at fixed steps apart (the three never repeat in a floor). */
static int ffa_opp(int floor, int k)
{
    int n = g_run.floors, step = n / 3 > 0 ? n / 3 : 1;
    /* a run made by this build: floor f's three opponents are slots f-1, floors + f-1 and 2 * floors + f-1 of the
     * roster, so no fighter meets you twice in a climb; an older run (roster_n = floors) keeps the old spread */
    if (n > 0 && g_run.roster_n == 3 * n) return g_run.roster[k * n + floor - 1];
    return g_run.roster[((floor - 1) + k * step) % (n > 0 ? n : 1)];
}

/* Single Man: at most 100 floors, the top floor's boss kept (the saved run then holds just those 100) */
static void single_shrink(void)
{
    int lim = g_run.tower == TOWER_WEEKLY ? 35 : SINGLE_FLOORS;
    int n = g_run.floors, last = n - 1, t;
    if (n <= lim) return;
    t = g_run.roster[lim - 1];
    g_run.roster[lim - 1] = g_run.roster[last];
    g_run.roster[last] = t;
    g_run.floors = lim;
    g_run.roster_n = 0;
    g_run.roster_hash = towers_roster_hash(g_run.roster, g_run.floors);
    fprintf(stderr, "[TOWERS] Single Man: %d floors (%d fighters read)\n", lim, n);
}

/* the climb's length: 20 floors (fewer from a small pool), three opponents each, the top floor's boss kept */
static void ffa_shrink(void)
{
    int n = g_run.floors, f = n / 3, last = n - 1, t;
    if (f > FFA_FLOORS) f = FFA_FLOORS;
    if (f < 1) f = 1;
    if (n < 3 * f) return;
    t = g_run.roster[f - 1];
    g_run.roster[f - 1] = g_run.roster[last];       /* the boss placed at the end comes to the top floor */
    g_run.roster[last] = t;
    g_run.floors = f;
    g_run.roster_n = 3 * f;
    g_run.roster_hash = towers_roster_hash(g_run.roster, g_run.roster_n);
    fprintf(stderr, "[TOWERS] Free For All: %d floors, three new opponents each (%d fighters read)\n", f, n);
}

static int arm_fight(void)
{
    AutoMatch am;
    int opp, venue;
    while (g_run.floor <= g_run.floors && (!fighter_here(towers_opponent(&g_run, g_run.floor)) ||
                                           (TOWER_IS_TEAM(g_run.tower) && !fighter_here(towers_opponent2(&g_run, g_run.floor))) ||
                                           (RUN_FFA() && (!fighter_here(ffa_opp(g_run.floor, 1)) || !fighter_here(ffa_opp(g_run.floor, 2)))))) {
        fprintf(stderr, "[TOWERS] floor %d: fighter %d is not on this PC: passed\n", g_run.floor,
                towers_opponent(&g_run, g_run.floor));
        g_run.skipped++;
        g_run.floor++;
    }
    if (g_run.floor > g_run.floors) return 0;
    opp = towers_opponent(&g_run, g_run.floor);
    venue = towers_venue(&g_run, g_run.floor);
    memset(&am, 0, sizeof am);
    am.type = 0;
    am.venue = venue;
    am.count = 2;
    am.fighter[0] = g_run.fighter;
    am.pad[0] = 0;
    am.skin[0] = g_run.skin;
    am.fighter[1] = opp;
    am.pad[1] = am.pad[2] = am.pad[3] = -1;
    if (RUN_FFA()) {                    /* [ps5 port] Free For All: the climber against three CPUs */
        am.type = 3;
        am.count = 4;
        am.fighter[1] = opp;
        am.fighter[2] = ffa_opp(g_run.floor, 1);
        am.fighter[3] = ffa_opp(g_run.floor, 2);
    }
    if (TOWER_IS_TEAM(g_run.tower)) {   /* build 106: 2 vs 2, players on pads 0 and 1 (slots 0, 1), the CPUs in 2 and 3 */
        am.type = ONLINE_MODE_TEAM;
        am.count = 4;
        am.fighter[1] = g_run.fighter2;
        am.pad[1] = g_partner_cpu ? -1 : 1;     /* [ps5 port] a CPU partner, or player 2 on pad 1 */
        am.skin[1] = g_run.skin2;
        am.fighter[2] = opp;
        am.fighter[3] = towers_opponent2(&g_run, g_run.floor);
    }
    towers_run_floor_rules(&g_run, g_run.floor, &g_rules);     /* build 108: the Weekly's twist too */
    if (g_run.mods & TOWER_MOD_NOHEAL) g_rules.carry_health = 1;    /* [ps5 port] NO HEALING: not even regeneration refills it */
    g_match_seen = g_decided = g_draw = 0;
    g_winner = -1;
    g_step = 0;
    g_fight_live = 0;
    g_momentum_done = 0;
    set_state(TOWERS_ARMED);
    am.difficulty = g_rules.cpu_level + 1;      /* the floor's own level, not the Options' */
    automatch_request(&am);
    if (TOWER_IS_TEAM(g_run.tower))
        fprintf(stderr, "[TOWERS] %s floor %d: team %d + %d against %d + %d\n", towers_name(g_run.tower), g_run.floor,
                g_run.fighter, g_run.fighter2, opp, am.fighter[3]);
    fprintf(stderr, "[TOWERS] %s floor %d of %d: fighter %d against %d at venue %d (CPU level %d, damage x%.2f, "
            "momentum %.0f%%, health x%.2f%s)\n", towers_name(g_run.tower), g_run.floor, g_run.floors, g_run.fighter,
            opp, venue, g_rules.cpu_level, g_rules.cpu_damage, g_rules.cpu_momentum * 100.0f, g_rules.cpu_health,
            g_rules.boss ? ", boss floor" : "");
    if (g_run.tower == TOWER_WEEKLY)
        fprintf(stderr, "[TOWERS] THE WEEKLY %s floor %d: twist %s (hits x%.1f, max health x%.2f, CPU momentum %s, health %s, %s)\n",
                g_run.week, g_run.floor, towers_twist_key(g_run.twist), g_rules.hit_scale, g_rules.max_health,
                g_rules.momentum_hold ? "held full" : "as the ramp", g_rules.carry_health ? "carried" : "full",
                g_rules.boss ? "a boss floor" : "no boss");
    return 1;
}

static uint32_t new_seed(void)
{
    LARGE_INTEGER q;
    uint32_t s;
    int test = env_int("RECOMP_TEST_TOWERS_SEED", -1);
    if (test >= 0) return (uint32_t)test;
    QueryPerformanceCounter(&q);
    s = (uint32_t)q.QuadPart ^ (uint32_t)(q.QuadPart >> 32) ^ (uint32_t)time(NULL) * 2654435761u;
    return towers_next32(&s);
}

static int start_run(int tower, int fighter, int skin, int fighter2, int skin2);


int towers_start(int tower, int fighter, int skin)
{
    if (fighter < 0) fighter = towers_random_fighter(tower, -1);     /* [ps5 port] RANDOM */
    if (tower != TOWER_UPTOWN && tower != TOWER_FIVE_BOROUGHS && tower != TOWER_WEEKLY) return 0;
    return start_run(tower, fighter, skin, -1, 0);
}

int towers_start_team(int tower, int fighter, int skin, int fighter2, int skin2)
{
    if (fighter < 0) fighter = towers_random_fighter(tower, -1);     /* [ps5 port] RANDOM */
    if (fighter2 < 0) fighter2 = towers_random_fighter(tower, fighter);
    if (!TOWER_IS_TEAM(tower) || fighter2 < 0) return 0;
    if (!towers_climber_ok(tower, fighter2, ONLINE_NEW_FIGHTER(fighter2))) {
        snprintf(g_start_error, sizeof g_start_error, "The Team Tower takes standard fighters only: player 2, pick one of the game's own fighters.");
        fprintf(stderr, "[TOWERS] %s: player 2's fighter %d is not a standard fighter: no new climb\n", towers_name(tower), fighter2);
        return 0;
    }
    return start_run(tower, fighter, skin, fighter2, skin2);
}

/* The Towers screen's test: a Tag Team climb that starts on floor `floor` (the boss floors 10, 20, 30 to look at). */
int towers_test_team(int floor, int fighter, int fighter2)
{
    int ok;
    if (g_state != TOWERS_IDLE || floor < 2) return 0;
    g_test_floor_req = floor;
    ok = towers_start_team(TOWER_TEAM_COMMUNITY, fighter, 0, fighter2, 0);
    g_test_floor_req = 0;
    return ok;
}

static int start_run(int tower, int fighter, int skin, int fighter2, int skin2)
{
    static int pool[TOWER_MAX_ROSTER];
    int venues[TOWER_MAX_VENUES], n, vn, ok, board = 0, online, team = TOWER_IS_TEAM(tower);
    uint32_t seed = 0;
    char run[TOWER_RUN_ID_MAX + 1] = "", why[24] = "";
    g_start_error[0] = 0;
    if (netplay_active()) return 0;
    if (!g_start_ffa && !towers_climber_ok(tower, fighter, ONLINE_NEW_FIGHTER(fighter))) {     /* build 98: Uptown, standard fighters only */
        snprintf(g_start_error, sizeof g_start_error, "%s takes standard fighters only: pick one of the game's own fighters.",
                 team ? "The Team Tower" : "Uptown");
        fprintf(stderr, "[TOWERS] %s: fighter %d is not a standard fighter: no new climb\n", towers_name(tower), fighter);
        return 0;
    }
    n = pool_of(tower, pool, TOWER_MAX_ROSTER);
    vn = venues_of(venues, TOWER_MAX_VENUES);
    if (tower == TOWER_WEEKLY) {        /* [update 46] the Weekly: the game's own venues */
        int k, m = 0;
        for (k = 0; k < vn; k++) if (venues[k] < TOWER_FIRST_COMMUNITY_VENUE) venues[m++] = venues[k];
        vn = m;
    }
    if (g_start_ffa) {      /* four fighters: no one-on-one-only venue */
        int k, m = 0;
        for (k = 0; k < vn; k++) if (towers_team_venue_ok(tower, venues[k])) venues[m++] = venues[k];
        vn = m;
        if (n < 4) { fprintf(stderr, "[TOWERS] Free For All: only %d fighters read: no run\n", n); return 0; }
    }
    /* T1: signed in, the service deals the seed (no lock held while it answers) */
    g_net_bosses = 0;
    g_start_f2 = fighter2;
    g_start_s2 = skin2;
    online = n > 0 && vn > 0 ? net_start(tower, fighter, skin, pool, &n, venues, vn, &seed, run, &board, why, (int)sizeof why) : 0;
    if (online < 0) return 0;      /* this PC's content is behind: g_start_error says so */
    lock();
    {   /* a saved run of this tower is replaced: the service ends it too (it also does at a new start) */
        file_load();
        if (g_have[tower - 1] && g_saved[tower - 1].run_id[0] && strcmp(g_saved[tower - 1].run_id, run))
            net_end(&g_saved[tower - 1], "new");
    }
    if (!(team ? towers_new_team_run(&g_run, tower, online ? seed : new_seed(), fighter, skin, fighter2, skin2, pool, n, venues, vn)
               : towers_new_run(&g_run, tower, tower == TOWER_WEEKLY ? towers_weekly_seed_now() : (online ? seed : new_seed()), fighter, skin, pool, n, venues, vn))) {
        unlock();
        fprintf(stderr, "[TOWERS] %s: no run (%d fighters, %d venues read)\n", towers_name(tower), n, vn);
        return 0;
    }
    g_run.started = (long long)time(NULL);
    g_run.mods = tower == TOWER_WEEKLY ? 0 : (g_start_mods & TOWER_MOD_ALL);
    if (tower == TOWER_WEEKLY) {        /* [update 46] the week's twist; its health and power come with the floor rules */
        towers_weekly_setup(&g_run, (long long)time(NULL));
        fprintf(stderr, "[TOWERS] THE WEEKLY %s: twist %s, CPU health x%.2f, CPU power x%.2f\n", g_run.week, towers_twist_title(g_run.twist),
                towers_weekly_health(g_run.seed), towers_weekly_power(g_run.seed));
    }
    if ((g_run.mods & TOWER_MOD_ONEVENUE) && g_run.venue_n > 1) {     /* one venue for every floor */
        int pick = g_run.venues[g_run.seed % (uint32_t)g_run.venue_n], k;
        for (k = 0; k < g_run.venue_n; k++) if (g_start_venue >= 0 && g_run.venues[k] == g_start_venue) pick = g_start_venue;
        g_run.venues[0] = pick;
        g_run.venue_n = 1;
    }
    if (g_run.mods) fprintf(stderr, "[TOWERS] modifiers: %s%s%s\n", (g_run.mods & TOWER_MOD_NOHEAL) ? "no healing " : "",
                            (g_run.mods & TOWER_MOD_ONEVENUE) ? "one venue " : "", (g_run.mods & TOWER_MOD_NOBLAZIN) ? "no Blazins" : "");
    if (g_start_ffa) g_run.twist = TOWER_FFA_MODE;      /* saved with the run: it resumes as Free For All */
    if (online) {
        snprintf(g_run.run_id, sizeof g_run.run_id, "%s", run);
        g_run.board = board;
        snprintf(g_net_why, sizeof g_net_why, "%s", why);
    } else
        g_net_why[0] = 0;
    /* build 101: the fixed bosses, unless the service keeps this run and orders it without them (it freezes a run
     * that meets another opponent than its own order: towers.go Fight, "order") */
    if (!online || g_net_bosses) place_bosses();
    else fprintf(stderr, "[TOWERS] the service orders this run without fixed bosses: the drawn bosses stay\n");
    if (g_start_ffa) ffa_shrink();
    else if (!TOWER_IS_TEAM(g_run.tower) && !online) single_shrink();
    test_overrides(!online || g_net_bosses);
    g_best_before = g_best[tower - 1];
    g_new_best = 0;
    g_last_floor = 0;
    g_last_opp = g_last_venue = g_last_opp2 = -1;
    g_draw_loss = 0;
    if (team) fprintf(stderr, "[TOWERS] team run: player 1 fighter %d (skin %d), player 2 fighter %d (skin %d)\n", fighter, skin,
                      fighter2, skin2);
    fprintf(stderr, "[TOWERS] run start: %s, seed %08X, fighter %d (skin %d), %d floors, %d venues, roster %08X, %s\n",
            towers_name(tower), g_run.seed, fighter, skin, g_run.floors, g_run.venue_n, g_run.roster_hash,
            online ? (board ? "on the service, board" : "on the service, off the board") : "offline");
    save_run();         /* a run is resumable from its first floor */
    ok = arm_fight();
    g_window_due = ok;  /* the window holds the input over the load, the first floor's card in it */
    unlock();
    return ok;
}

static int net_check_missing(const TowerRun *run) { (void)run; return 1; }

int towers_resume(int tower)
{
    int ok;
    TowerRun check;
    g_start_error[0] = 0;
    if (netplay_active() || tower < 1 || tower > TOWER_COUNT) return 0;
    if (towers_saved(tower, &check) && !net_check_missing(&check)) return 0;
    lock();
    file_load();
    if (!g_have[tower - 1]) { unlock(); return 0; }
    g_run = g_saved[tower - 1];
    /* (a fight left open, in_fight, already ended this run when the file was read: file_load) */
    g_net_why[0] = 0;
    g_draw_loss = 0;
    g_best_before = g_best[tower - 1];
    g_new_best = 0;
    g_last_floor = 0;
    g_last_opp = g_last_venue = -1;
    fprintf(stderr, "[TOWERS] run resumed: %s, seed %08X, floor %d of %d (%s%s)\n", towers_name(tower), g_run.seed,
            g_run.floor, g_run.floors, g_run.run_id[0] ? "run " : "offline", g_run.run_id);
    ok = arm_fight();
    g_window_due = ok;
    unlock();
    return ok;
}

/* The fight is decided: who won, from the phase and result words (as netplay.c reads them). 1 when known. */
static int read_decision(int *winner, int *draw)
{
    int team = TOWER_IS_TEAM(g_run.tower), ffa = RUN_FFA();
    uint32_t phase = MEM32(G_PHASE), count = MEM32(G_RESULT_COUNT), code = 0, w = 0xFFFFFFFFu;
    if (count && count <= RESULTS_MAX) code = MEM16(G_RESULTS + (count - 1u) * 0x10u + 0xEu);
    *draw = 0;
    if ((code & 1u) && (code & 4u)) { *draw = 1; *winner = -1; return 1; }
    if (phase == 3u) w = MEM32(G_WINNER);
    else if (phase == 2u || ((code & 1u) && (MEM32(G_MATCH_FLAGS) & 8u))) w = MEM32(G_WINNER_FIRST);
    else return 0;
    if (w > (team || ffa ? 3u : 1u)) { *draw = 1; *winner = -1; return 1; }
    *winner = team ? (int)(w >> 1) : ffa ? (w ? 1 : 0) : (int)w;    /* build 106, 2 vs 2: the side (0 the players, slots 0 and 1) */
    return 1;
}

/* [ps5 port] offline: no Team Tower Online. */
static struct NetFloor { int on, begun, decided; TowerFloorRules r; int opp[2]; } g_net;
static void net_match_start(void) {}
static void net_step(void) {}
static void net_health_change(void) {}
static int side_health(uint32_t first, int n);

void towers_match_start(void)
{
    if (!g_in_fb) g_hit_start++;
    towers_start_impl();
}

static void towers_start_impl(void)
{
    if (g_net.on) { net_match_start(); return; }
    if (netplay_active()) return;
    lock();
    if (g_state == TOWERS_ARMED || (g_state == TOWERS_FIGHTING && g_decided)) {
        if (g_state == TOWERS_FIGHTING)     /* a second match of the same set-up (a rematch the menu ran) */
            fprintf(stderr, "[TOWERS] the floor's fight runs again\n");
        set_state(TOWERS_FIGHTING);
        g_match_seen = 1;
        g_decided_at = 0;
        g_poll_have = 0;
        g_decided = g_draw = 0;
        g_winner = -1;
        g_step = 0;
        g_fight_live = 0;
        g_momentum_done = 0;
        g_pm_done = 0;
        g_fight_t0 = GetTickCount64();
        g_rematch_at = g_rewards_at = 0;
        g_results_on = 0;
        g_results_left = 0;
        g_log_pairs = 0;
        g_log_count = 0;
        g_glass_done = g_hits_scaled = g_momentum_refills = 0;
        g_fighting_steps = 0;
        towers_ai_boss_all(g_run.tower == TOWER_WEEKLY && g_run.twist == TOWER_TWIST_ALL_BOSSES);  /* build 108: BOSS RUSH */
        if (PARTNER_CPU()) towers_ai_begin_team_partner(g_run.tower, g_run.floor, g_run.floors);  /* both CPUs and the partner */
        else if (TOWER_IS_TEAM(g_run.tower)) towers_ai_begin_team(g_run.tower, g_run.floor, g_run.floors);  /* both CPUs */
        else if (RUN_FFA()) towers_ai_begin_ffa(g_run.tower, g_run.floor, g_run.floors);     /* all three CPUs */
        else towers_ai_begin(g_run.tower, g_run.floor, g_run.floors);     /* the CPU past Hard (towers_ai.c) */
        ac_start();
        net_fight(&g_run, g_run.floor, "start", NULL, 0, 0, 0, 0);
        /* the CPU's level for this floor and the climber's fixed one, after the set-up copied the words and before
         * the CPU brains load (netplay.c cpu_level_apply) */
        file_load();
        if (!g_have[g_run.tower - 1] || g_saved[g_run.tower - 1].seed != g_run.seed) {
            /* the anti-quit rule needs the run in the file: a run whose copy is gone (another start) is put back */
            g_saved[g_run.tower - 1] = g_run;
            g_saved[g_run.tower - 1].floor = g_run.floor;
            g_have[g_run.tower - 1] = 1;
        }
        g_saved[g_run.tower - 1].in_fight = g_run.floor;     /* cleared when the fight counts */
        file_store();
        MEM32(G_SLOT_LEVEL) = PLAYER_LEVEL;
        MEM32(G_SLOT_LEVEL + 4u) = (uint32_t)g_rules.cpu_level;
        if (TOWER_IS_TEAM(g_run.tower)) {   /* the players in slots 0 and 1, the CPUs in 2 and 3 */
            MEM32(G_SLOT_LEVEL + 4u) = g_partner_cpu ? (uint32_t)g_rules.cpu_level : PLAYER_LEVEL;   /* a CPU partner fights at the floor's level */
            MEM32(G_SLOT_LEVEL + 8u) = MEM32(G_SLOT_LEVEL + 12u) = (uint32_t)g_rules.cpu_level;
            fprintf(stderr, "[TOWERS] team floor %d set up: slot levels %u %u %u %u\n", g_run.floor, MEM32(G_SLOT_LEVEL),
                    MEM32(G_SLOT_LEVEL + 4u), MEM32(G_SLOT_LEVEL + 8u), MEM32(G_SLOT_LEVEL + 12u));
        }
        if (RUN_FFA())
            MEM32(G_SLOT_LEVEL + 8u) = MEM32(G_SLOT_LEVEL + 12u) = (uint32_t)g_rules.cpu_level;
        fprintf(stderr, "[TOWERS] floor %d set up: slot levels %u %u\n", g_run.floor, MEM32(G_SLOT_LEVEL),
                MEM32(G_SLOT_LEVEL + 4u));
    }
    unlock();
}

/* the health share of the records [first, first + n) (-1: none there) */
static int side_health(uint32_t first, int n)
{
    float sum = 0.0f;
    int k, m = 0;
    for (k = 0; k < n; k++) {
        uint32_t r = first + STRIDE * (uint32_t)k;
        float top = MEMF(r + F_HEALTH_TOP), now = MEMF(r + F_HEALTH_NOW);
        if (MEM32(r + F_SLOT) == 0xFFFFFFFFu || !(top > 0.0f) || now != now) continue;
        sum += now < 0.0f ? 0.0f : now / top;
        m++;
    }
    return m ? (int)(100.0f * sum / (float)m + 0.5f) : -1;
}

void towers_step(void)
{
    if (!g_in_fb) g_hit_step++;
    towers_step_impl();
}

static void towers_step_impl(void)
{
    uint32_t me = ACTORS, cpu = ACTORS + STRIDE;
    int team = TOWER_IS_TEAM(g_run.tower);
    if (g_net.on) { net_step(); return; }      /* Team Tower Online: also in a rollback's re-run (net_step) */
    if (g_state != TOWERS_FIGHTING || netplay_active() || netplay_rerunning()) return;
    lock();
    if (g_state != TOWERS_FIGHTING) { unlock(); return; }
    g_step++;
    if (MEM32(G_PHASE) == 1u) g_fight_live = 1;
    if (!g_decided && MEM32(me + F_SLOT) != 0xFFFFFFFFu) log_step(MEM32(me + F_PAD_HELD) & 0xFFFFFu);
    towers_ai_step(g_step, g_decided);      /* the CPU slot's AI words for this floor, before the step's AI pass */
    if (g_step == 1 && g_run.health_pct < 100 && MEM32(me + F_SLOT) != 0xFFFFFFFFu) {
        float top = MEMF(me + F_HEALTH_TOP);
        if (top > 0.0f) {
            MEMF(me + F_HEALTH_NOW) = top * (float)g_run.health_pct / 100.0f;
            MEMF(me + F_HEALTH_SHARE) = (float)g_run.health_pct / 100.0f;
            /* build 108, IRON MAN: no refill, not even by regeneration (it heals up to the tank only) */
            if (g_rules.carry_health && MEMF(me + F_HEALTH_TANK) > MEMF(me + F_HEALTH_NOW))
                MEMF(me + F_HEALTH_TANK) = MEMF(me + F_HEALTH_NOW);
            fprintf(stderr, "[TOWERS] the climber starts at %d%% health%s\n", g_run.health_pct,
                    g_rules.carry_health ? " (the Weekly's IRON MAN: carried from the last win)" : "");
        }
    }
    if (!team && g_rules.max_health != 1.0f && !g_glass_done && g_step <= 60) {
        /* build 108, GLASS JAW (weekly rules 2, owner 2026-11-22): the climber fights on half health, its bar half
         * empty, and nothing heals it above that (regeneration's ceiling, the tank, goes down with it: the IRON MAN
         * way); its maximum, the stun cap and the knockout threshold stay the fighter's own, so the danger zone comes
         * twice as soon. The CPU keeps all of its health (rules 1 halved both maxima, which played as HEAVY HANDS). */
        uint32_t c = ACTORS + STRIDE;
        if (MEM32(me + F_SLOT) != 0xFFFFFFFFu && MEM32(c + F_SLOT) != 0xFFFFFFFFu && MEMF(me + F_HEALTH_TOP) > 0.0f &&
            MEMF(c + F_HEALTH_TOP) > 0.0f) {
            float top = MEMF(me + F_HEALTH_TOP);
            MEMF(me + F_HEALTH_NOW) = top * g_rules.max_health;
            MEMF(me + F_HEALTH_SHARE) = g_rules.max_health;
            if (MEMF(me + F_HEALTH_TANK) > MEMF(me + F_HEALTH_NOW)) MEMF(me + F_HEALTH_TANK) = MEMF(me + F_HEALTH_NOW);
            g_glass_done = 1;
            fprintf(stderr, "[TOWERS] the Weekly's GLASS JAW: half health at step %u: climber %.1f of %.1f (tank %.1f), CPU %.1f of %.1f\n",
                    g_step, MEMF(me + F_HEALTH_NOW), top, MEMF(me + F_HEALTH_TANK), MEMF(c + F_HEALTH_NOW), MEMF(c + F_HEALTH_TOP));
        }
    }
    if (!team && g_rules.momentum_hold && !g_decided && MEM32(cpu + F_SLOT) != 0xFFFFFFFFu) {
        /* build 108, BLAZIN' HOUR: the CPU's momentum meter held full, through the game's own gain (it sets the
         * ready state and tells the HUD), from 5 s of fighting on; while Blazin' is ready or running nothing is
         * touched (cheats.c max_blazin, the same way) */
        if (MEM32(G_PHASE) == 1u) g_fighting_steps++;
        if (g_fighting_steps >= MOMENTUM_AFTER && !(MEM8(cpu + F_BLAZIN) & 3u)) {
            uint32_t args[2] = { cpu, 0x447A0000u /* 1000.0 */ };
            guest_call(sub_001A5190, g_ecx, 2, args);
            if (!(MEM8(cpu + F_BLAZIN) & 1u)) {
                uint32_t ready[2] = { 1u, 1u };     /* record 1: slot 1, the CPU */
                MEM32(cpu + F_METER) = METER_READY;
                MEM32(cpu + F_BLAZIN_TIME) = BLAZIN_TIME;
                MEM8(cpu + F_BLAZIN) |= 1u;
                guest_call(sub_000B0130, g_ecx, 2, ready);
            }
            if (g_momentum_refills++ < 3)
                fprintf(stderr, "[TOWERS] the Weekly's BLAZIN' HOUR: the CPU's meter full at step %u (%.1f, state %u)\n", g_step,
                        (double)MEMF(cpu + F_METER), MEM8(cpu + F_BLAZIN));
        }
    }
    if (team) cpu = ACTORS + 2u * STRIDE;
    if (!g_momentum_done && g_step <= 60 && MEM32(cpu + F_SLOT) != 0xFFFFFFFFu) {
        int k;
        for (k = 0; k < (team ? 2 : RUN_FFA() ? 3 : 1); k++) {      /* build 106: both CPUs of a team floor; FFA: all three */
            uint32_t c = cpu + STRIDE * (uint32_t)k;
            float want = MOMENTUM_FULL * g_rules.cpu_momentum, was = MEMF(c + F_METER);
            /* the record is set up once its health is (sub_001A4F30 sets the meter's floor of 20 with it) */
            if (MEM32(c + F_SLOT) == 0xFFFFFFFFu || !(MEMF(c + F_HEALTH_TOP) > 0.0f)) continue;
            g_momentum_done = 1;
            /* build 108: the real momentum meter, +0x364 (0..100, the Blazin' meter). Builds 97-107 wrote this
             * share into +0x374 / +0x378, the stun meter and its cap (docs/research/dizzy.md): the CPU started
             * nearer to dizzy instead of nearer to a Blazin' */
            if (g_rules.cpu_momentum > 0.0f && was == was && want > was) {
                MEMF(c + F_METER) = want;
                fprintf(stderr, "[TOWERS] the CPU starts with %.0f%% momentum (meter %.1f, was %.1f)\n",
                        g_rules.cpu_momentum * 100.0f, (double)MEMF(c + F_METER), (double)was);
            }
        }
    }
    if ((g_run.mods & TOWER_MOD_NOBLAZIN) && !g_decided) {      /* the NO BLAZINS modifier: no meter ever fills */
        int k;
        for (k = 0; k < 4; k++) {
            uint32_t c = ACTORS + STRIDE * (uint32_t)k;
            float m;
            if (MEM32(c + F_SLOT) == 0xFFFFFFFFu || (MEM8(c + F_BLAZIN) & 3u)) continue;
            m = MEMF(c + F_METER);
            if (m == m && m > 0.0f) MEMF(c + F_METER) = 0.0f;
        }
    }
    if (PARTNER_CPU() && !g_pm_done && g_step <= 60) {      /* the CPU partner starts with the opponents' momentum */
        uint32_t c = ACTORS + STRIDE;
        float want = MOMENTUM_FULL * g_rules.cpu_momentum, was = MEMF(c + F_METER);
        if (MEM32(c + F_SLOT) != 0xFFFFFFFFu && MEMF(c + F_HEALTH_TOP) > 0.0f) {
            g_pm_done = 1;
            if (g_rules.cpu_momentum > 0.0f && was == was && want > was) {
                MEMF(c + F_METER) = want;
                fprintf(stderr, "[TOWERS] the CPU partner starts with %.0f%% momentum (meter %.1f, was %.1f)\n",
                        g_rules.cpu_momentum * 100.0f, (double)MEMF(c + F_METER), (double)was);
            }
        }
    }
    if (!g_decided) {
        int w, d;
        if (read_decision(&w, &d)) {
            float top = MEMF(me + F_HEALTH_TOP), now = MEMF(me + F_HEALTH_NOW);
            float ctop = MEMF(cpu + F_HEALTH_TOP), cnow = MEMF(cpu + F_HEALTH_NOW);
            g_decided = 1;
            g_decided_at = GetTickCount64();
            g_winner = w;
            g_draw = d;
            g_end_health = top > 0.0f ? (int)(100.0f * now / top + 0.5f) : 100;
            g_cpu_end_health = ctop > 0.0f && cnow == cnow ? (int)(100.0f * cnow / ctop + 0.5f) : -1;
            if (team) {     /* the sides' average health */
                g_end_health = side_health(ACTORS, 2);
                if (g_end_health < 0) g_end_health = 100;
                g_cpu_end_health = side_health(ACTORS + 2u * STRIDE, 2);
            }
            if (RUN_FFA()) g_cpu_end_health = side_health(ACTORS + STRIDE, 3);
            if (g_cpu_end_health > 100) g_cpu_end_health = 100;
            if (g_cpu_end_health < -1) g_cpu_end_health = 0;
            log_flush();
            towers_ai_end(d ? -1 : w, g_step);
            fprintf(stderr, "[TOWERS] floor %d decided at step %u: %s; the climber's health %d%%\n", g_run.floor,
                    g_step, d ? "a draw" : w == 0 ? (team ? "the team won" : "the climber won") : "the CPU won", g_end_health);
            fprintf(stderr, "[TOWERS] the CPU at the decision: momentum %.1f, stun %.1f of %.1f, Blazin' state %u\n",
                    (double)MEMF(cpu + F_METER), (double)MEMF(cpu + F_STUN), (double)MEMF(cpu + F_STUN_CAP), MEM8(cpu + F_BLAZIN));
            if (g_run.tower == TOWER_WEEKLY)
                fprintf(stderr, "[TOWERS] the Weekly at the decision: %d hit(s) scaled x%.1f, CPU meter refilled %d time(s) "
                        "(now %.1f), max health climber %.1f, CPU %.1f\n", g_hits_scaled, g_rules.hit_scale, g_momentum_refills,
                        (double)MEMF(cpu + F_METER), (double)top, (double)ctop);
        }
    }
    unlock();
}

void towers_health_change(void)
{
    g_hit_health++;
    uint32_t r;
    float delta;
    if (g_net.on) { net_health_change(); return; }
    if (g_state != TOWERS_FIGHTING || netplay_active()) return;
    r = MEM32(g_esp + 4);
    delta = MEMF(g_esp + 8);
    if (delta >= 0.0f) return;
    if (TOWER_IS_TEAM(g_run.tower)) {   /* build 106: the players are slots 0 and 1, the CPUs 2 and 3 */
        if (r == ACTORS + STRIDE && g_partner_cpu) {    /* a CPU partner takes damage as the opponents do */
            if (g_rules.cpu_health > 1.0f) MEMF(g_esp + 8) = delta / g_rules.cpu_health;
        } else if ((r == ACTORS || r == ACTORS + STRIDE) && g_rules.cpu_damage != 1.0f) MEMF(g_esp + 8) = delta * g_rules.cpu_damage;
        else if ((r == ACTORS + 2u * STRIDE || r == ACTORS + 3u * STRIDE) && g_rules.cpu_health > 1.0f)
            MEMF(g_esp + 8) = delta / g_rules.cpu_health;
    } else if (r == ACTORS && g_rules.cpu_damage != 1.0f) MEMF(g_esp + 8) = delta * g_rules.cpu_damage;
    else if ((r == ACTORS + STRIDE || (RUN_FFA() && (r == ACTORS + 2u * STRIDE || r == ACTORS + 3u * STRIDE))) &&
             g_rules.cpu_health > 1.0f)
        MEMF(g_esp + 8) = delta / g_rules.cpu_health;
    if (g_rules.hit_scale != 1.0f && !TOWER_IS_TEAM(g_run.tower) && (r == ACTORS || r == ACTORS + STRIDE)) {
        MEMF(g_esp + 8) = MEMF(g_esp + 8) * g_rules.hit_scale;     /* build 108, HEAVY HANDS: both ways */
        g_hits_scaled++;
    }
    towers_ai_health(r, MEMF(g_esp + 8));
}

/* Back on a menu after the floor's fight: the result counts. */
static void finish_fight(void)
{
    int w = g_winner, d = g_draw, beaten = g_run.floor;
    unsigned long long ms = GetTickCount64() - g_fight_t0;
    if (!g_decided && read_decision(&w, &d)) g_decided = 1;
    g_last_floor = g_run.floor;
    g_last_opp = towers_opponent(&g_run, g_run.floor);
    g_last_opp2 = towers_opponent2(&g_run, g_run.floor);
    g_last_venue = towers_venue(&g_run, g_run.floor);
    g_run.climb_ms += (uint32_t)(ms > 3600000ull ? 3600000ull : ms);
    g_left = !g_decided;
    g_save_point = 0;
    g_run.in_fight = 0;
    ac_stop();
    log_flush();
    file_load();
    if (g_have[g_run.tower - 1]) g_saved[g_run.tower - 1].in_fight = 0;     /* the fight counted */
    {   /* T1: the floor's report (the climber's health and the CPU's, by the decision; the fight's steps and time) */
        const char *result = !g_decided ? "left" : d ? "draw" : w == 0 ? "win" : "loss";
        net_fight(&g_run, beaten, "result", result, g_step, g_decided ? g_end_health : -1, g_decided ? g_cpu_end_health : -1,
                  (unsigned)(ms > 3600000ull ? 3600000ull : ms));
    }
    g_draw_loss = g_decided && d && !towers_draw_refights(g_run.refights);
    if (test_repeat(beaten)) {
        g_draw_loss = 0;
        file_store();
    } else if (g_decided && d && !g_draw_loss) {
        g_run.draws++;
        g_run.refights++;
        if (g_have[g_run.tower - 1] && g_saved[g_run.tower - 1].seed == g_run.seed) g_saved[g_run.tower - 1].refights = g_run.refights;
        file_store();
        set_state(TOWERS_DRAW);
        fprintf(stderr, "[TOWERS] floor %d: a draw, fought again (refight %d of %d)\n", beaten, g_run.refights, TOWER_MAX_REFIGHTS);
    } else if (g_decided && !d && w == 0) {
        int rule = TOWER_IS_TEAM(g_run.tower) ? TOWER_HEALTH_FULL :     /* the team towers: always full health */
                   g_run.tower == TOWER_WEEKLY ? (g_rules.carry_health ? TOWER_HEALTH_CARRY : TOWER_HEALTH_FULL) :  /* its twist */
                   recomp_settings_get("towers", g_run.tower == 1 ? "health1" : "health2", TOWER_HEALTH_FULL);
        int refill = recomp_settings_get("towers", g_run.tower == 1 ? "refill1" : "refill2", 30);
        if (g_run.mods & TOWER_MOD_NOHEAL) rule = TOWER_HEALTH_CARRY;     /* the NO HEALING modifier */
        int chapter = env_int("RECOMP_TEST_TOWERS_CHAPTER", TOWER_CHAPTER);
        file_load();
        if (beaten > g_best[g_run.tower - 1]) {
            g_best[g_run.tower - 1] = beaten;
            g_new_best = beaten > g_best_before;
        }
        g_run.health_pct = towers_health_after_win(rule, refill, g_end_health);
        g_run.floor++;
        g_run.refights = 0;
        if (g_run.floor > g_run.net_next) g_run.net_next = g_run.floor;
        /* the service's next floor goes in the file at every win, also between save points (Five Boroughs resumes at
         * its chapter's start and fights those floors again without reports) */
        if (g_have[g_run.tower - 1] && g_saved[g_run.tower - 1].seed == g_run.seed) g_saved[g_run.tower - 1].net_next = g_run.net_next;
        if (g_run.floor > g_run.floors) {
            g_have[g_run.tower - 1] = 0;
            file_store();
            set_state(TOWERS_CLEARED);
            fprintf(stderr, "[TOWERS] %s cleared: %d floors in %.1f min\n", towers_name(g_run.tower), g_run.floors,
                    g_run.climb_ms / 60000.0);
        } else {
            g_save_point = towers_is_save_point(g_run.tower, beaten, g_run.floors, chapter);
            if (g_save_point) save_run();
            else file_store();      /* the best floor */
            set_state(TOWERS_WON);
            fprintf(stderr, "[TOWERS] floor %d won (%.1f s, health %d%%%s); next floor %d\n", beaten, ms / 1000.0,
                    g_end_health, g_save_point ? ", a save point" : "", g_run.floor);
        }
    } else if (g_left) {
        /* [ps5 port] a fight left (the pause menu's quit): offline nothing is lost, the run waits on this floor */
        file_load();
        file_store();
        set_state(TOWERS_IDLE);
        fprintf(stderr, "[TOWERS] floor %d left during the fight: the run is kept on this floor (%d floors beaten)\n", beaten, beaten - 1);
    } else {
        file_load();
        g_have[g_run.tower - 1] = 0;
        file_store();
        set_state(TOWERS_LOST);
        fprintf(stderr, "[TOWERS] floor %d %s: the run ends with %d floors beaten\n", beaten,
                g_left ? "left during the fight" : g_draw_loss ? "drawn a second time (a loss)" : "lost", beaten - 1);
    }
    g_window_due = 1;
}

/* The climb's sound: one of the front end's own (Audio.Play(n), the call its menus make), played at the next front-end
 * call on the game's thread. */
static volatile LONG g_sfx_due;         /* sound + 1, 0 none */
void towers_play_sfx(int id)
{
    if (id >= 0 && id < 1000) tw_xchg(&g_sfx_due, (LONG)id + 1);
}

static void test_start(void) {}

unsigned int defjam_menu_call(const char *text);    /* automatch.c */

/* ---------------------------------------------------------------- [ps5 port] the Options volumes
 * The game keeps the Options difficulty across runs but starts the music, sound-effect and announcer volumes at 86 again.
 * The Options screen sets them with Option.SetMusicVolume / SetSFXVolume / SetAnnouncerVolume (all three at its exit):
 * the values are kept in <data>/save/ffny/volumes.txt and set again, the same way, once the main menu is up. */
static int g_vol[3] = { -1, -1, -1 };      /* music, sfx, announcer: -1 not known */
static int g_vol_loaded, g_vol_menu, g_vol_done, g_vol_wait;

static int volume_path(char *out, size_t size)
{
    char p[1024];
    char *slash;
    if (!file_path(p, sizeof p)) return 0;
    slash = strrchr(p, HOST_SEP_CHAR);
    if (!slash) return 0;
    *slash = 0;
    snprintf(out, size, "%s" HOST_SEP "volumes.txt", p);
    return 1;
}

static void volume_load(void)
{
    char path[1100];
    FILE *f;
    int v[3];
    g_vol_loaded = 1;
    if (!volume_path(path, sizeof path)) return;
    f = fopen(path, "r");
    if (!f) return;
    if (fscanf(f, "%d %d %d", &v[0], &v[1], &v[2]) == 3) {
        int i;
        for (i = 0; i < 3; i++) g_vol[i] = (v[i] >= 0 && v[i] <= 100) ? v[i] : -1;
    }
    fclose(f);
}

static void volume_save(void)
{
    char path[1100];
    FILE *f;
    if (!volume_path(path, sizeof path)) return;
    make_parent(path);
    f = fopen(path, "w");
    if (!f) return;
    fprintf(f, "%d %d %d\n", g_vol[0], g_vol[1], g_vol[2]);
    fclose(f);
}

/* every front-end call goes through here (the game's thread) */
static void volume_on_funccall(const char *text)
{
    static const char *const names[3] = { "Option.SetMusicVolume(", "Option.SetSFXVolume(", "Option.SetAnnouncerVolume(" };
    int i;
    if (!g_vol_loaded) volume_load();
    if (strstr(text, "GetScreenInfo(")) {       /* the restore happens while the main menu itself is up */
        int on_menu = strstr(text, "intMain/mainMenu.swf") != NULL;
        if (on_menu && !g_vol_menu) g_vol_wait = 0;
        g_vol_menu = on_menu;
        return;
    }
    for (i = 0; i < 3; i++) {
        size_t n = strlen(names[i]);
        if (!strncmp(text, names[i], n)) {
            int v = atoi(text + n);
            if (v >= 0 && v <= 100 && v != g_vol[i]) {
                g_vol[i] = v;
                volume_save();
                fprintf(stderr, "[VOLUME] %s %d kept\n", i == 0 ? "music" : i == 1 ? "sound effects" : "announcer", v);
            }
            return;
        }
    }
}

/* every frame (the game's thread): two seconds after the main menu came up, set the kept volumes */
static void volume_frame(void)
{
    char call[48];
    int i, did = 0;
    static const char *const fmt[3] = { "Option.SetMusicVolume(%d)", "Option.SetSFXVolume(%d)", "Option.SetAnnouncerVolume(%d)" };
    if (g_vol_done || !g_vol_menu) return;
    if (!g_vol_loaded) volume_load();
    if (++g_vol_wait < 120) return;
    g_vol_done = 1;
    for (i = 0; i < 3; i++) {
        if (g_vol[i] < 0) continue;
        snprintf(call, sizeof call, fmt[i], g_vol[i]);
        defjam_menu_call(call);        /* keeps the registers the frame hook was entered with */
        did = 1;
    }
    if (did) fprintf(stderr, "[VOLUME] the kept volumes are set again: music %d, sound effects %d, announcer %d\n", g_vol[0], g_vol[1], g_vol[2]);
}

void towers_on_funccall(const char *text)
{
    int menu;
    static int in_sfx;
    volume_on_funccall(text);
    if (netplay_active()) return;
    if (!in_sfx && g_sfx_due) {     /* the climb's sound (towers_play_sfx), on the game's thread like every FE call */
        char call[32];
        LONG id = tw_xchg(&g_sfx_due, 0);
        if (id > 0) {
            in_sfx = 1;
            snprintf(call, sizeof call, "Audio.Play(%ld)", (long)(id - 1));
            defjam_fe_call(call);
            in_sfx = 0;
        }
    }
    if (in_sfx) return;
    towers_on_update();             /* [ps5 port] also from the FuncCall stream: the prompt is answered once it is due */
    /* the results' Rematch prompt: armed here, answered from towers_on_update (above the function) */
    if (!strncmp(text, "Game.GetMatchSummary(", 21)) {
        lock();
        if (g_state == TOWERS_FIGHTING && g_match_seen) g_results_on = 1;
        unlock();
    } else if (!strcmp(text, "Game.UpdateMatchRewardsPoints()") || !strncmp(text, "MemCard.Save( battle/rewardun", 29)) {
        /* the rewards screen opens (UpdateMatchRewardsPoints): with nothing to show (a loss) it opens on the prompt;
         * with earnings it shows them first (it asks for its text at once: Game.GetLanguage, below), and the prompt
         * follows its save */
        lock();
        if (g_state == TOWERS_FIGHTING && g_match_seen && g_results_on) {
            g_rematch_at = GetTickCount64() + TOWERS_REMATCH_AUTO_MS;
            g_rewards_at = text[0] == 'G' ? GetTickCount64() : 0;
            fprintf(stderr, "[TOWERS] the results' Rematch prompt is due (%s): answered by itself in %llu ms\n",
                    text[0] == 'G' ? "the rewards screen" : "the reward save", TOWERS_REMATCH_AUTO_MS);
        }
        unlock();
    } else if (!strcmp(text, "Game.GetLanguage()") && g_rewards_at && GetTickCount64() - g_rewards_at < 1000) {
        lock();
        if (g_rematch_at) fprintf(stderr, "[TOWERS] the rewards screen shows earnings first: the prompt follows its save\n");
        g_rematch_at = g_rewards_at = 0;
        unlock();
    } else if (!strncmp(text, "Game.GetHeroFighterNumber(", 26) || !strcmp(text, "Game.Quit()") ||
               !strcmp(text, "Game.Rematch()")) {
        g_rematch_at = g_rewards_at = 0;     /* the results go on by themselves: No chosen, or quit */
        g_results_on = 0;
    }
    menu = strstr(text, "GetScreenInfo(battle/cmtype") != NULL || strstr(text, "GetScreenInfo(intMain/mainMenu.swf") != NULL;
    if (!menu) return;
    if (strstr(text, "mainMenu") && !automatch_pending()) test_start();
    lock();
    if (g_state == TOWERS_FIGHTING && g_match_seen) {
        finish_fight();
        if (g_state == TOWERS_WON || g_state == TOWERS_DRAW) {
            /* [ps5 port] a win goes straight on: the next floor's fight is asked for at once (no CLIMB ON to press);
             * a draw is fought again the same way */
            fprintf(stderr, "[TOWERS] %s: the next floor starts by itself\n", g_state == TOWERS_WON ? "floor won" : "a draw");
            if (!arm_fight() && g_state != TOWERS_ARMED) set_state(TOWERS_IDLE);
        } else if (g_state == TOWERS_LOST || g_state == TOWERS_CLEARED) {
            /* a loss or a cleared tower: the run's stats and info on the Towers screen */
            tw_xchg(&g_ui_request, 1);
        }
    }
    unlock();
}

static int g_test_second;              /* tests: the player's own Rematch is due */

void towers_on_update(void)
{
    g_hit_update++;
    static int in_rematch;
    ULONGLONG due = g_rematch_at;
    uint32_t sm;
    int go;
    if (g_test_second && !in_rematch) {
        /* tests: RECOMP_TEST_TOWERS_DOUBLE_REMATCH=1, the player's own YES on the prompt (it stays up while the game
         * goes to the menu) once the answer's screen loads, as in the crash reports of builds 100-102 */
        uint32_t m = MEM32(0x002FB148u + 0x17u * 4u);
        if (m >= 0x10000u && MEM32(m + 0x24u) == 2u) {
            g_test_second = 0;
            fprintf(stderr, "[TOWERS] test: the player's own Rematch on the prompt as well (a screen loads)\n");
            in_rematch = 1;
            defjam_menu_call("Game.Rematch()");
            in_rematch = 0;
        }
    }
    if (!due || in_rematch || GetTickCount64() < due || netplay_active()) return;
    sm = MEM32(0x002FB148u + 0x17u * 4u);
    if (sm >= 0x10000u && MEM32(sm + 0x24u) != 0) return;     /* a screen loads: later */
    lock();
    go = g_state == TOWERS_FIGHTING && g_match_seen && g_rematch_at && !g_results_left;
    g_rematch_at = 0;
    unlock();
    if (!go) return;
    fprintf(stderr, "[TOWERS] no rematch prompt in a run: answered by itself\n");
    in_rematch = 1;
    defjam_menu_call("Game.Rematch()");     /* towers_rematch_request: No */
    if (env_int("RECOMP_TEST_TOWERS_DOUBLE_REMATCH", 0)) g_test_second = 1;
    in_rematch = 0;
}

/* Build 103 (crash reports from builds 100-102, all with sub_00087AF0+0x1CF at the next floor's fight load): the
 * answer is sent once per fight's results. The prompt stays on screen while the first Game.Quit() takes the game to
 * the menu, so a player's own YES there (or build 100's stale call) came here a second time, and that second
 * Game.Quit() landed while the first one's screen loaded ("[SCREEN] screen 9 requested ... while state 2"); the next
 * floor's Game.StartGame() then crashed. A second Rematch on the same results is now dropped, and none is sent while
 * a screen loads (the answer is tried again a moment later). */
static int screen_loading(void)
{
    uint32_t sm = MEM32(0x002FB148u + 0x17u * 4u);
    return sm >= 0x10000u && MEM32(sm + 0x24u) != 0;
}

int towers_rematch_request(void)
{
    int took = 0;
    if (netplay_active()) return 0;
    lock();
    if (g_state == TOWERS_FIGHTING && g_match_seen) {
        unsigned saved;
        took = 1;
        if (g_results_left || screen_loading()) {
            if (!g_results_left) g_rematch_at = GetTickCount64() + TOWERS_REMATCH_AUTO_MS;   /* again, once it loaded */
            unlock();
            fprintf(stderr, "[TOWERS] Rematch on the results dropped: %s\n",
                    g_results_left ? "they were answered already (the game is on its way to the menu)" : "a screen loads");
            return took;
        }
        g_results_left = 1;
        g_rematch_at = 0;
        unlock();
        fprintf(stderr, "[TOWERS] Rematch on the results goes on as No (the tower decides the next fight)\n");
        saved = defjam_fe_call("MemCard.QuerySave( battle/rewardun.swf )");
        fprintf(stderr, "[TOWERS] MemCard.QuerySave -> %08X; Game.Quit()\n", saved);
        defjam_fe_call("Game.Quit()");
        return took;
    }
    unlock();
    return took;
}

/* ---------------------------------------------------------------- the screens' side */

void towers_view(TowersView *out)
{
    memset(out, 0, sizeof *out);
    lock();
    out->state = g_state;
    out->tower = g_run.tower;
    out->floors = g_run.floors;
    out->floor = g_run.floor;
    out->last_floor = g_last_floor;
    out->last_opponent = g_last_opp;
    out->last_venue = g_last_venue;
    out->next_opponent = towers_opponent(&g_run, g_run.floor);
    out->next_venue = g_run.floor <= g_run.floors ? towers_venue(&g_run, g_run.floor) : -1;
    if (g_run.floor <= g_run.floors) towers_run_floor_rules(&g_run, g_run.floor, &out->next_rules);
    out->save_point = g_save_point;
    out->left_fight = g_left;
    file_load();
    out->best = g_run.tower >= 1 && g_run.tower <= TOWER_COUNT ? g_best[g_run.tower - 1] : 0;
    out->new_best = g_new_best;
    out->seed = g_run.seed;
    out->climb_ms = g_run.climb_ms;
    out->fighter = g_run.fighter;
    out->skin = g_run.skin;
    out->team = TOWER_IS_TEAM(g_run.tower);
    out->fighter2 = out->team ? g_run.fighter2 : -1;
    out->skin2 = g_run.skin2;
    out->last_opponent2 = g_last_opp2;
    out->next_opponent2 = towers_opponent2(&g_run, g_run.floor);
    out->since = g_since;
    out->online = g_run.run_id[0] != 0;
    out->board = out->online && g_run.board;
    snprintf(out->why, sizeof out->why, "%s", g_net_why);
    out->draw_loss = g_draw_loss;
    unlock();
}

const TowerRun *towers_run(void) { return &g_run; }
int towers_active(void) { return g_state != TOWERS_IDLE; }
int towers_state(void) { return g_state; }

int towers_window_take(void)
{
    int due;
    lock();
    due = g_window_due && (g_state == TOWERS_ARMED || g_state == TOWERS_WON || g_state == TOWERS_DRAW ||
                           g_state == TOWERS_LOST || g_state == TOWERS_CLEARED);
    if (due) g_window_due = 0;
    unlock();
    return due;
}

int towers_climb_on(void)
{
    int ok = 0;
    lock();
    if (g_state == TOWERS_WON || g_state == TOWERS_DRAW) ok = arm_fight();
    if (!ok && g_state != TOWERS_ARMED) set_state(TOWERS_IDLE);
    unlock();
    return ok;
}

void towers_save_quit(void)
{
    lock();
    if (g_state == TOWERS_WON && g_save_point)
        fprintf(stderr, "[TOWERS] save and quit: %s resumes on floor %d\n", towers_name(g_run.tower), g_run.floor);
    set_state(TOWERS_IDLE);
    unlock();
}

void towers_done(void)
{
    lock();
    if (g_state == TOWERS_LOST || g_state == TOWERS_CLEARED) set_state(TOWERS_IDLE);
    unlock();
}

int towers_boss_fight(int *opponent)
{
    int on;
    if (g_net.on) {     /* Team Tower Online: the floor's boss pair */
        on = g_net.begun && !g_net.decided && g_net.r.boss;
        if (on && opponent) *opponent = g_net.opp[0];
        return on;
    }
    on = g_state == TOWERS_FIGHTING && g_match_seen && !g_decided && g_rules.boss && !netplay_active();
    if (on && opponent) *opponent = towers_opponent(&g_run, g_run.floor);
    return on;
}

/* [ps5 port] what the card between floors shows now: -1 none; 0 a floor (*floor; *ahead 1 when it is the next one, the
 * results of a won floor still loading); 1 the results are coming (a loss, a second draw); 2 the tower is cleared.
 * It is up from the floor being asked for until the fight itself begins, and from the results being answered (the game
 * on its way to the menu: the black loading) until the next card or the results page takes over. */
int towers_card_state(int *floor, int *ahead)
{
    int kind = -1, f = g_run.floor, a = 0;
    if (g_state == TOWERS_ARMED) kind = 0;
    else if (g_state == TOWERS_FIGHTING && !g_decided && !g_fight_live && g_step < 1500) kind = 0;
    else if (g_state == TOWERS_FIGHTING && g_decided && g_results_left) {
        if (g_draw) kind = towers_draw_refights(g_run.refights) ? 0 : 1;
        else if (g_winner == 0) {
            if (f + 1 > g_run.floors) kind = 2;
            else { kind = 0; f++; a = 1; }
        } else kind = 1;
    }
    if (kind < 0) return -1;
    if (floor) *floor = f;
    if (ahead) *ahead = a;
    return kind;
}

int towers_card_wanted(void) { return towers_card_state(NULL, NULL) >= 0; }

/* The floor's rules, for the card (the chips). */
void towers_card_rules(TowerFloorRules *out)
{
    int f = g_run.floor;
    towers_card_state(&f, NULL);
    memset(out, 0, sizeof *out);
    out->cpu_damage = out->cpu_health = 1.0f;
    if (f >= 1 && f <= g_run.floors) towers_run_floor_rules(&g_run, f, out);
}


/* ---------------------------------------------------------------- [ps5 port] the per-frame fallback
 * Called from a hook that runs on the game thread every frame (sub_0021EB90_enter), whatever screen is up. If the
 * floor's own hooks (set-up, fight step) do not fire in this build, this one starts and steps the floor, and
 * answers the Rematch prompt by itself some seconds after the fight is decided. It logs which hooks fire. */

/* The health hook's job without the hook: every frame, a drop in a fighter's health since the last frame is scaled the
 * way towers_health_change scales it (the CPU's damage on the climber side, the CPU's health factor on the CPU side).
 * Only used while the health hook is silent (the lifted code was made before the hook existed). */

static void health_poll(void)
{
    int k, n = TOWER_IS_TEAM(g_run.tower) || RUN_FFA() ? 4 : 2;
    int players = TOWER_IS_TEAM(g_run.tower) ? 2 : 1;
    for (k = 0; k < n; k++) {
        uint32_t r = ACTORS + STRIDE * (uint32_t)k;
        float top = MEMF(r + F_HEALTH_TOP), now = MEMF(r + F_HEALTH_NOW), prev = g_poll_prev[k], delta, scaled;
        if (MEM32(r + F_SLOT) == 0xFFFFFFFFu || !(top > 0.0f) || now != now) { g_poll_prev[k] = -1.0f; continue; }
        if (!g_poll_have || prev < 0.0f || now >= prev) { g_poll_prev[k] = now; continue; }
        delta = now - prev;
        scaled = delta;
        if (k < players && !(k == 1 && PARTNER_CPU())) { if (g_rules.cpu_damage != 1.0f) scaled = delta * g_rules.cpu_damage; }
        else if (g_rules.cpu_health > 1.0f) scaled = delta / g_rules.cpu_health;
        if (g_rules.hit_scale != 1.0f && !TOWER_IS_TEAM(g_run.tower) && k < 2) { scaled *= g_rules.hit_scale; g_hits_scaled++; }
        if (scaled != delta) {
            float fixed = prev + scaled;
            if (fixed < 0.0f) fixed = 0.0f;
            MEMF(r + F_HEALTH_NOW) = fixed;
            MEMF(r + F_HEALTH_SHARE) = fixed / top;
            now = fixed;
        }
        towers_ai_health(r, scaled);
        g_poll_prev[k] = now;
    }
    g_poll_have = 1;
}

static unsigned long long fb_ms(unsigned long long d)    /* tests: RECOMP_TEST_TOWERS_FB_FAST=1 */
{
    return getenv("RECOMP_TEST_TOWERS_FB_FAST") ? d / 100 : d;
}

static int actors_up(void)
{
    uint32_t me = ACTORS;
    float top = MEMF(me + F_HEALTH_TOP);
    return MEM32(me + F_SLOT) != 0xFFFFFFFFu && top > 0.0f && top == top;
}

void towers_frame(void)
{
    volume_frame();
    versus_card_frame();            /* [ps5 port] ends the loading card when the fight is live */
    custom_music_frame();           /* [ps5 port] custom music: mods/music in rotation with the game's soundtrack */
    static unsigned calls, last_step_seen;
    static unsigned long long fb_since;
    ULONGLONG now;
    int st;
    g_hit_frame++;
    calls++;
    st = g_state;
    if (st == TOWERS_IDLE || netplay_active() || g_net.on) { fb_since = 0; return; }
    now = GetTickCount64();
    if (calls % 240 == 0)
        fprintf(stderr, "[TOWERS] hooks: set-up %u, step %u, health %u, screen %u, frame %u; state %d, step %d, decided %d\n",
                g_hit_start, g_hit_step, g_hit_health, g_hit_update, g_hit_frame, st, g_step, g_decided);
    /* the floor's set-up did not run: the fight is up and the state still waits */
    if (st == TOWERS_ARMED && now - g_since > fb_ms(6000) && actors_up()) {
        fprintf(stderr, "[TOWERS] the set-up hook did not fire: starting the floor from the frame hook\n");
        g_in_fb = 1; towers_start_impl(); g_in_fb = 0;
        fb_since = 0;
        return;
    }
    if (st == TOWERS_FIGHTING && !g_decided && actors_up()) {
        /* the step hook is silent: drive the floor's step from here (once per frame) */
        if (g_hit_step == last_step_seen && now - g_fight_t0 > fb_ms(3000)) {
            if (!fb_since) { fb_since = now; fprintf(stderr, "[TOWERS] the fight-step hook is silent: stepping from the frame hook\n"); }
            g_in_fb = 1; towers_step_impl(); g_in_fb = 0;
        }
        if (g_hit_health == 0 && g_step > 1) health_poll();     /* the health hook is silent too */
        last_step_seen = g_hit_step;
    } else last_step_seen = g_hit_step;
    /* the decided floor's Rematch prompt: answered by itself (the results calls never reached the tower) */
    if (st == TOWERS_FIGHTING && g_match_seen && g_decided && g_decided_at && !g_results_left && !screen_loading() &&
        now - g_decided_at > fb_ms(9000)) {
        fprintf(stderr, "[TOWERS] the floor was decided %llu ms ago: closing the Rematch prompt by itself\n",
                (unsigned long long)(now - g_decided_at));
        g_decided_at = 0;
        defjam_menu_call("Game.Rematch()");
    }
}

/* the climb is cancelled from the Towers screen (a floor that never started, or a run to forget): back to idle,
 * the saved run stays in the file */
void towers_cancel(void)
{
    lock();
    if (g_state != TOWERS_IDLE) fprintf(stderr, "[TOWERS] the climb under way was cancelled from the Towers screen\n");
    set_state(TOWERS_IDLE);
    g_match_seen = g_decided = g_draw = 0;
    g_rematch_at = g_rewards_at = 0;
    g_results_left = 0;
    unlock();
}

/* ---------------------------------------------------------------- [ps5 port] the overlay's side */

void towers_ui_request(void) { tw_xchg(&g_ui_request, 1); }
int towers_ui_take_request(void) { return tw_xchg(&g_ui_request, 0) != 0; }

void towers_set_partner_cpu(int on) { g_partner_cpu = on != 0; }
int towers_partner_cpu(void) { return g_partner_cpu; }
int towers_run_is_ffa(void) { return RUN_FFA(); }

/* [ps5 port] the between-floor card: the CPU fighters of the floor being set up (1 single, 2 team, 3 Free For All) */
int towers_card_foes(int *ids, int max)
{
    int n = 0, f;
    if (!ids || max < 1 || g_state == TOWERS_IDLE) return 0;
    f = g_run.floor;
    if (towers_card_state(&f, NULL) != 0) return 0;
    if (f < 1 || f > g_run.floors) return 0;
    ids[n++] = towers_opponent(&g_run, f);
    if (TOWER_IS_TEAM(g_run.tower) && n < max) ids[n++] = towers_opponent2(&g_run, f);
    else if (RUN_FFA()) {
        if (n < max) ids[n++] = ffa_opp(f, 1);
        if (n < max) ids[n++] = ffa_opp(f, 2);
    }
    return n;
}

/* The fighters a climb of `tower` draws from on this PC (community fighters included for Five Boroughs, the Team
 * Community tower and Free For All), as pool_of lists them. */
int towers_pool(int tower, int *ids, int max) { return pool_of(tower, ids, max); }

/* [ps5 port] the Free For All pool (the Uptown slot with the community and custom fighters): what a run of it draws from */
int towers_pool_ffa(int *ids, int max)
{
    int n;
    g_start_ffa = 1;
    n = pool_of(TOWER_UPTOWN, ids, max);
    g_start_ffa = 0;
    return n;
}

/* [ps5 port] the venues a climb of `tower` can use (Free For All: no one-on-one-only venue), and a venue's name */
int towers_venues(int tower, int ffa, int *ids, int max)
{
    int venues[TOWER_MAX_VENUES], vn = venues_of(venues, TOWER_MAX_VENUES), k, m = 0;
    for (k = 0; k < vn && m < max; k++)
        if ((!ffa && !TOWER_IS_TEAM(tower)) || towers_team_venue_ok(tower, venues[k])) ids[m++] = venues[k];
    return m;
}
const char *towers_venue_name(int fe_id) { return online_venue_name(fe_id); }
void towers_set_venue(int fe_id) { g_start_venue = fe_id; }

/* One of the pool at random: the climber of a RANDOM pick, from a generator of its own (never the guest's). */
int towers_random_fighter(int tower, int not_this)
{
    static int pool[TOWER_MAX_ROSTER];
    LARGE_INTEGER q;
    uint32_t s;
    int n = pool_of(tower, pool, TOWER_MAX_ROSTER), tries;
    if (n <= 0) return 55;
    QueryPerformanceCounter(&q);
    s = (uint32_t)q.QuadPart ^ (uint32_t)(q.QuadPart >> 32) ^ (uint32_t)time(NULL) * 2654435761u;
    for (tries = 0; tries < 16; tries++) {
        int id = pool[towers_next32(&s) % (uint32_t)n];
        if (id != not_this && fighter_here(id)) return id;
    }
    return pool[0];
}

/* A new Free For All run (the Uptown slot): the climber against three CPUs a floor. fighter < 0: RANDOM. */
int towers_start_ffa(int fighter, int skin)
{
    int ok;
    g_start_ffa = 1;
    if (fighter < 0) fighter = towers_random_fighter(TOWER_UPTOWN, -1);
    ok = start_run(TOWER_UPTOWN, fighter, skin, -1, 0);
    g_start_ffa = 0;
    return ok;
}

void towers_set_mods(int mods) { g_start_mods = mods & TOWER_MOD_ALL; }
int towers_run_mods(void) { return g_run.mods; }
