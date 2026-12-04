/* SPDX-License-Identifier: GPL-3.0-or-later
 * Copyright (c) 2026 sweeax-exe (FFNY Online) -- design and the game-side calls; PS5 port: Deeaye5700 */
/* Custom music, see custom_music.h. Host thread: decode. Game thread: watch the game's music players and
 * silence them while a song of the player's is on turn. APU thread: custom_music_mix. */
#include "custom_music.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>
#include "guest_call.h"
#include "music_decode.h"

#if defined(_WIN32)
#include <windows.h>
#else
#include <pthread.h>
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>
#endif
#if defined(__PROSPERO__)
extern const char *ps5_root(void);
#endif

#define HANDLE_MAIN     0x00331D08u     /* the sound engine's music players' handles: main, overlay */
#define HANDLE_OVERLAY  0x002DBC40u
#define MUSIC_ASKED     0x0033EA18u     /* int: the music volume the game last asked for (0..100) */
#define PLAYERS         2
#define RING_FRAMES     (1u << 16)      /* 48 kHz stereo, about 1.4 s */
#define MAX_SONGS       512
#define ORIGINAL        (-1)

void sub_001335B0(void);                /* (handle) -> player, 0 when none */
void sub_00132BA0(void);                /* (player, volume 0..100) */

static const uint32_t k_handle_at[PLAYERS] = { HANDLE_MAIN, HANDLE_OVERLAY };

static char *g_songs[MAX_SONGS];
static float g_song_gain[MAX_SONGS];
static int g_nsongs;
static char g_dir[600];
static int g_scanned, g_thread_up;

static int16_t g_ring[RING_FRAMES][2];
static volatile unsigned g_rw, g_rr;                /* write / read frame counters (free running) */
static volatile int g_flush, g_turn_song, g_have_song, g_game_music, g_vol = 100, g_skip, g_advance, g_opens;
static char g_now[2][128];
static volatile int g_now_idx;
static volatile int g_spin;

#define LOAD(x) __atomic_load_n(&(x), __ATOMIC_ACQUIRE)
#define STORE(x, v) __atomic_store_n(&(x), (v), __ATOMIC_RELEASE)

static void sleep_ms(int ms)
{
#if defined(_WIN32)
    Sleep((DWORD)ms);
#else
    usleep((useconds_t)ms * 1000);
#endif
}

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

static void lock(void) { while (__atomic_exchange_n(&g_spin, 1, __ATOMIC_ACQUIRE)) {} }
static void unlock(void) { __atomic_store_n(&g_spin, 0, __ATOMIC_RELEASE); }

static void set_now(const char *path)
{
    const char *b = path, *p;
    for (p = path; *p; p++) if (*p == '/' || *p == '\\') b = p + 1;
    lock();
    snprintf(g_now[0], sizeof g_now[0], "%s", b);
    char *dot = strrchr(g_now[0], '.');
    if (dot) *dot = 0;
    unlock();
}

/* ------------------------------------------------------------------ the folder */
static void add_song(const char *path)
{
    if (g_nsongs >= MAX_SONGS || !music_decode_known_extension(path)) return;
    g_songs[g_nsongs] = (char *)malloc(strlen(path) + 1);
    if (!g_songs[g_nsongs]) return;
    strcpy(g_songs[g_nsongs], path);
    g_song_gain[g_nsongs] = 0;
    g_nsongs++;
}

static void scan(const char *dir, int depth)
{
#if defined(_WIN32)
    char pat[700];
    WIN32_FIND_DATAA fd;
    HANDLE h;
    snprintf(pat, sizeof pat, "%s\\*", dir);
    h = FindFirstFileA(pat, &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        char full[800];
        if (fd.cFileName[0] == '.') continue;
        snprintf(full, sizeof full, "%s\\%s", dir, fd.cFileName);
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) { if (depth < 3) scan(full, depth + 1); }
        else add_song(full);
    } while (FindNextFileA(h, &fd));
    FindClose(h);
#else
    DIR *d = opendir(dir);
    struct dirent *e;
    if (!d) return;
    while ((e = readdir(d)) != NULL) {
        char full[800];
        struct stat st;
        if (e->d_name[0] == '.') continue;
        snprintf(full, sizeof full, "%s/%s", dir, e->d_name);
        if (stat(full, &st) != 0) continue;
        if (S_ISDIR(st.st_mode)) { if (depth < 3) scan(full, depth + 1); }
        else add_song(full);
    }
    closedir(d);
#endif
}

static int cmp_path(const void *a, const void *b) { return strcmp(*(char *const *)a, *(char *const *)b); }

/* ------------------------------------------------------------------ the player thread */
static unsigned long long g_rng;
static unsigned rnd(void)
{
    g_rng ^= g_rng << 13; g_rng ^= g_rng >> 7; g_rng ^= g_rng << 17;
    return (unsigned)(g_rng >> 11);
}

static int g_order[MAX_SONGS + 1], g_order_n, g_order_at;
static int g_last_entry = -2;

static void reshuffle(void)
{
    int i, n = g_nsongs;
    for (i = 0; i < g_nsongs; i++) g_order[i] = i;
    for (i = n - 1; i > 0; i--) { int j = (int)(rnd() % (unsigned)(i + 1)), t = g_order[i]; g_order[i] = g_order[j]; g_order[j] = t; }
    if (n > 1 && g_order[0] == g_last_entry) { int t = g_order[0]; g_order[0] = g_order[n - 1]; g_order[n - 1] = t; }
    g_order_n = n;
    g_order_at = 0;
}

static int g_want_custom = 1;           /* the turns alternate: one of yours, one of the game's, ... */
static int next_entry(void)
{
    int e;
    if (!g_want_custom) { g_want_custom = 1; return ORIGINAL; }
    g_want_custom = 0;
    if (g_order_at >= g_order_n) reshuffle();
    e = g_order[g_order_at++];
    g_last_entry = e;
    return e;
}

/* how much to turn a song up or down: its first 25 s measured once, to about -20 dBFS */
static float level_gain(int idx)
{
    MusicDecoder *m;
    static int16_t buf[2048 * 2];
    char why[160];
    double sum = 0; long total = 0, limit, n;
    int rate;
    if (g_song_gain[idx] > 0) return g_song_gain[idx];
    g_song_gain[idx] = 1.0f;
    m = music_decoder_open(g_songs[idx], why, sizeof why);
    if (!m) return 1.0f;
    rate = music_decoder_rate(m);
    limit = (long)(rate > 0 ? rate : 44100) * 25;
    while (total < limit && (n = music_decoder_read(m, buf, 2048)) > 0) {
        long i;
        for (i = 0; i < n * 2; i++) { double v = buf[i] / 32768.0; sum += v * v; }
        total += n;
    }
    music_decoder_close(m);
    if (total > 0 && sum > 0) {
        double rms = sqrt(sum / (double)(total * 2));
        double g = 0.1 / rms;
        g_song_gain[idx] = (float)(g < 0.05 ? 0.05 : g > 3.0 ? 3.0 : g);
        fprintf(stderr, "[MUSIC] level of %s: %.1f dBFS RMS, gain %.2f\n", g_songs[idx], 20.0 * log10(rms), g_song_gain[idx]);
    }
    return g_song_gain[idx];
}

static unsigned ring_space(void) { return RING_FRAMES - (LOAD(g_rw) - LOAD(g_rr)); }

static void push_frame(int16_t l, int16_t r)
{
    unsigned w = LOAD(g_rw);
    g_ring[w % RING_FRAMES][0] = l;
    g_ring[w % RING_FRAMES][1] = r;
    STORE(g_rw, w + 1);
}

static volatile int g_forced;           /* a skip asked for the rotation to start (the menus) */
/* The game's music playlist machine (sub_0003D060; sweeax-exe's next_song.c): a song ends when its timer passes its length in state 2,
 * and the machine loads the next. Written on the game thread, offline; the game loads the song as when one ends. */
#define PL_TIMER   0x0033E790u   /* float: the song's time (s) */
#define PL_ON      0x0033E794u   /* u8: the playlist plays */
#define PL_COUNT   0x0033E9DCu
#define PL_LENGTH  0x0033EC40u   /* float: the song's length (s) */
#define PL_HOLD    0x0033EC90u   /* u8: the index is not moved on at a song's end */
#define PL_INDEX   0x0033EC94u
#define AUDIO_MODE 0x00340374u   /* 1 menus, 2 fight */
#define PL_STATE   0x00340398u   /* 1 playing, 2 ending */
#define PL_LOADING 0x003407B4u   /* 1, 2: a song description is loading */
static volatile int g_orig_advance;     /* the game's own turn began: move its playlist on */
static int active(void) { return LOAD(g_game_music) && (LOAD(g_opens) >= 2 || LOAD(g_forced)); }

static void *player_main(void *arg)
{
    MusicDecoder *dec = NULL;
    int idx = -1, rate = 48000, adv_seen = 0, bad = 0;
    long long orig_since = 0;
    float gain = 1.0f;
    double fr = 0;                          /* position between frame `at` and the next, 0..1 */
    static int16_t src[4096 * 2];
    long have = 0, at = 0;                  /* decoded frames in src; the one the position is on */
    (void)arg;
    for (;;) {
        int adv = 0;
        if (!active()) { sleep_ms(20); continue; }       /* nothing to accompany: stay put, silent */
        if (LOAD(g_skip)) { STORE(g_skip, 0); adv = 1; }
        if (LOAD(g_advance) != adv_seen) { adv_seen = LOAD(g_advance); adv = 1; }
        if (!LOAD(g_turn_song) && orig_since && now_ms() - orig_since > 240000) adv = 1;
        if (adv) {
            int entry;
            if (dec) { music_decoder_close(dec); dec = NULL; }
            STORE(g_have_song, 0);
            STORE(g_flush, 1);
            orig_since = 0;
            entry = next_entry();
            idx = entry;
            if (entry == ORIGINAL) {
                STORE(g_turn_song, 0);
                orig_since = now_ms();
                STORE(g_orig_advance, 1);
                set_now("(the game's soundtrack)");
                fprintf(stderr, "[MUSIC] the game's own music has the turn\n");
            } else {
                char why[160];
                gain = level_gain(idx);
                dec = music_decoder_open(g_songs[idx], why, sizeof why);
                if (!dec) {
                    fprintf(stderr, "[MUSIC] cannot play %s: %s\n", g_songs[idx], why);
                    if (++bad > g_nsongs + 1) { sleep_ms(500); bad = 0; }
                    adv_seen--;                 /* try the next entry at once */
                    g_want_custom = 1;          /* a song that cannot play does not use up the turn */
                    continue;
                }
                bad = 0;
                rate = music_decoder_rate(dec);
                if (rate <= 0) rate = 44100;
                fr = 0; have = 0; at = 0;
                set_now(g_songs[idx]);
                STORE(g_turn_song, 1);
                STORE(g_have_song, 1);
                fprintf(stderr, "[MUSIC] now playing %s (%d Hz)\n", g_songs[idx], rate);
            }
        }
        if (!dec || !LOAD(g_turn_song)) { sleep_ms(10); continue; }
        if (ring_space() < 2048) { sleep_ms(5); continue; }
        {
            int produced = 0, ended = 0;
            double step = (double)rate / 48000.0;
            while (produced < 1024) {
                while (fr >= 1.0 && at + 1 < have) { fr -= 1.0; at++; }
                if (at + 1 >= have) {
                    int16_t l0 = have > 0 ? src[at * 2] : 0, l1 = have > 0 ? src[at * 2 + 1] : 0;
                    long n = music_decoder_read(dec, src + 2, 4095);
                    if (n <= 0) { ended = 1; break; }
                    src[0] = l0; src[1] = l1;
                    have = n + 1;
                    at = 0;
                    continue;
                }
                {
                    float a0 = src[at * 2], a1 = src[at * 2 + 1], b0 = src[(at + 1) * 2], b1 = src[(at + 1) * 2 + 1];
                    float l = (a0 + (b0 - a0) * (float)fr) * gain, r = (a1 + (b1 - a1) * (float)fr) * gain;
                    if (l > 32767.f) l = 32767.f;
                    if (l < -32768.f) l = -32768.f;
                    if (r > 32767.f) r = 32767.f;
                    if (r < -32768.f) r = -32768.f;
                    push_frame((int16_t)l, (int16_t)r);
                    produced++;
                    fr += step;
                }
            }
            if (ended) {
                music_decoder_close(dec); dec = NULL;
                STORE(g_have_song, 0);
                adv_seen = LOAD(g_advance) - 1;      /* the song is over: the next in the list */
                fprintf(stderr, "[MUSIC] song over\n");
            }
        }
    }
    return NULL;
}

#if defined(_WIN32)
static DWORD WINAPI thread_entry(LPVOID a) { player_main(a); return 0; }
#endif

static void start_thread(void)
{
#if defined(_WIN32)
    HANDLE h = CreateThread(NULL, 0, thread_entry, NULL, 0, NULL);
    if (h) { CloseHandle(h); g_thread_up = 1; }
#else
    pthread_t t;
    if (pthread_create(&t, NULL, player_main, NULL) == 0) { pthread_detach(t); g_thread_up = 1; }
#endif
}

/* ------------------------------------------------------------------ the game thread */
static uint32_t player_of(int i)
{
    uint32_t h = MEM32(k_handle_at[i]);
    if (h == 0xFFFFFFFFu || h == 0) return 0;
    return guest_call(sub_001335B0, g_ecx, 1, &h);
}

static void player_volume(uint32_t player, int volume)
{
    uint32_t args[2];
    args[0] = player;
    args[1] = (uint32_t)volume;
    guest_call(sub_00132BA0, g_ecx, 2, args);
}

static uint32_t g_muted_player[PLAYERS];
static int g_kept[PLAYERS];
static int g_muted;
static uint32_t g_last_handle[PLAYERS];

static void init_once(void)
{
    const char *root;
    time_t t = time(NULL);
    g_scanned = 1;
#if defined(__PROSPERO__)
    root = ps5_root();
    snprintf(g_dir, sizeof g_dir, "%s/mods/music", root ? root : ".");
#else
    root = getenv("DEFJAM_DATA");
    snprintf(g_dir, sizeof g_dir, "%s/mods/music", root && *root ? root : ".");
#endif
    scan(g_dir, 0);
    if (g_nsongs > 1) qsort(g_songs, (size_t)g_nsongs, sizeof g_songs[0], cmp_path);
    g_rng = 0x9E3779B97F4A7C15ull ^ (unsigned long long)t ^ ((unsigned long long)(size_t)&g_rng << 7);
    if (!g_rng) g_rng = 88172645463325252ull;
    fprintf(stderr, "[MUSIC] %d song%s loaded from %s\n", g_nsongs, g_nsongs == 1 ? "" : "s", g_dir);
    if (g_nsongs > 0) start_thread();
}

static void orig_advance_tick(void)
{
    static int waited;
    uint32_t count = MEM32(PL_COUNT), state = MEM32(PL_STATE), loading = MEM32(PL_LOADING), mode = MEM32(AUDIO_MODE), idx;
    if (!MEM8(PL_ON) || !count || count > 36 || (mode != 1 && mode != 2)) { STORE(g_orig_advance, 0); waited = 0; return; }
    if (state != 1 || loading == 1 || loading == 2) {          /* a song is ending or loading: wait */
        if (++waited > 300) { STORE(g_orig_advance, 0); waited = 0; }
        return;
    }
    STORE(g_orig_advance, 0);
    waited = 0;
    idx = MEM32(PL_INDEX) % count;
    if (MEM8(PL_HOLD)) MEM32(PL_INDEX) = (idx + 1) % count; else MEM32(PL_INDEX) = idx;
    MEMF(PL_TIMER) = MEMF(PL_LENGTH) + 1.0f;
    MEM32(PL_STATE) = 2;
    fprintf(stderr, "[MUSIC] the game's own music: next song (playlist %u songs, #%u -> #%u, %s)\n", count, idx, (idx + 1) % count,
            mode == 2 ? "fight" : "menus");
}

void custom_music_frame(void)
{
    int i, present = 0, want, v;
    uint32_t pl[PLAYERS];
    if (!g_scanned) init_once();
    if (g_nsongs <= 0 || !g_thread_up) return;
    v = (int)MEM32(MUSIC_ASKED);
    STORE(g_vol, v < 0 ? 0 : v > 100 ? 100 : v);
    for (i = 0; i < PLAYERS; i++) {
        uint32_t h = MEM32(k_handle_at[i]);
        pl[i] = player_of(i);
        if (pl[i]) present = 1;
        if (pl[i] && h != g_last_handle[i]) {
            /* a new stream: the first one is the title's; from the second on the list takes over */
            STORE(g_opens, LOAD(g_opens) + 1);
            if (LOAD(g_opens) == 2) STORE(g_advance, LOAD(g_advance) + 1);     /* only the first: later tracks keep what plays */
        }
        g_last_handle[i] = pl[i] ? h : 0;
    }
    STORE(g_game_music, present);
    if (LOAD(g_orig_advance) && present && !LOAD(g_turn_song)) orig_advance_tick();
    want = present && LOAD(g_turn_song) && LOAD(g_have_song);
    if (want) {
        for (i = 0; i < PLAYERS; i++) {
            int now;
            if (!pl[i]) continue;
            now = (int)(int8_t)MEM8(pl[i] + 4u);
            if (now == 0 && pl[i] == g_muted_player[i]) continue;
            if (pl[i] != g_muted_player[i] || now != 0) { g_muted_player[i] = pl[i]; g_kept[i] = now; }
            if (now != 0) player_volume(pl[i], 0);
        }
        g_muted = 1;
    } else if (g_muted) {
        for (i = 0; i < PLAYERS; i++) {
            uint32_t p = player_of(i);
            if (p && p == g_muted_player[i] && MEM8(p + 4u) == 0 && g_kept[i] > 0) player_volume(p, g_kept[i]);
            g_muted_player[i] = 0;
        }
        g_muted = 0;
    }
}

/* ------------------------------------------------------------------ the APU thread */
void custom_music_mix(int16_t (*buf)[2], int n)
{
    unsigned r, w, avail;
    int i;
    float vol;
    if (!g_thread_up) return;
    if (__atomic_exchange_n(&g_flush, 0, __ATOMIC_ACQ_REL)) STORE(g_rr, LOAD(g_rw));
    if (!LOAD(g_turn_song) || !LOAD(g_game_music)) return;
    r = LOAD(g_rr);
    w = LOAD(g_rw);
    avail = w - r;
    if (avail > (unsigned)n) avail = (unsigned)n;
    vol = (float)LOAD(g_vol) / 100.0f;
    for (i = 0; i < (int)avail; i++) {
        int l = buf[i][0] + (int)(g_ring[(r + (unsigned)i) % RING_FRAMES][0] * vol);
        int rr = buf[i][1] + (int)(g_ring[(r + (unsigned)i) % RING_FRAMES][1] * vol);
        buf[i][0] = (int16_t)(l > 32767 ? 32767 : l < -32768 ? -32768 : l);
        buf[i][1] = (int16_t)(rr > 32767 ? 32767 : rr < -32768 ? -32768 : rr);
    }
    STORE(g_rr, r + avail);
}

/* ------------------------------------------------------------------ the menu */
void custom_music_skip(void)
{
    if (g_nsongs <= 0 || !g_thread_up) return;
    STORE(g_forced, 1);
    STORE(g_skip, 1);
}

int custom_music_count(void) { return g_nsongs; }

void custom_music_status(char *out, size_t size)
{
    if (g_nsongs <= 0) {
        snprintf(out, size, "MUSIC  NO SONGS LOADED   DROP FILES IN MODS/MUSIC");
        return;
    }
    if (LOAD(g_have_song)) {
        char now[128];
        lock(); snprintf(now, sizeof now, "%s", g_now[0]); unlock();
        snprintf(out, size, "MUSIC  %d SONG%s LOADED   NOW: %s", g_nsongs, g_nsongs == 1 ? "" : "S", now);
    } else {
        snprintf(out, size, "MUSIC  %d SONG%s LOADED   %s", g_nsongs, g_nsongs == 1 ? "" : "S",
                 LOAD(g_opens) >= 2 ? "THE GAME'S OWN MUSIC HAS THE TURN" : "STARTS AFTER THE TITLE");
    }
}
