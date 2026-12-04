/* SPDX-License-Identifier: GPL-3.0-or-later
 * [ps5 port] FFNY Studio fighters on PS5: serves the composed game files FFNY Online's launcher builds on PC
 * (content_files.h). The file list format, files.ini, is FFNY Online's (setup/mods.py compose, by sweeax-exe);
 * netplay_open_fight_file is the PS5 side of the function of that name in FFNY Online's src/hooks/netplay.c. */
#define _CRT_SECURE_NO_WARNINGS
#include "host.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <sys/stat.h>
#include "content_files.h"

#define CF_MAX_FILES 64
#define CF_PATH 512

static char g_dir[CF_PATH];                 /* the content-files folder, "" when off */
static char g_files[CF_MAX_FILES][128];     /* files.ini's entries that exist, forward slashes */
static int g_n;
static int g_started;

#if defined(__PROSPERO__)
extern const char *ps5_root(void);
extern const char *ps5_game_dir(void);
#endif

static void default_dir(char *out, size_t size)
{
    const char *data = getenv("DEFJAM_DATA");
#if defined(__PROSPERO__)
    (void)data;
    snprintf(out, size, "%s/mods/content-files", ps5_root());
#else
    if (data && *data)
        snprintf(out, size, "%s/mods/content-files", data);
    else
        snprintf(out, size, "mods/content-files");
#endif
}

static const char *game_dir(void)
{
#if defined(__PROSPERO__)
    return ps5_game_dir();
#else
    return "game";
#endif
}

static void forward_slashes(char *s)
{
    for (; *s; s++) if (*s == '\\') *s = '/';
}

static int exists(const char *path)
{
    struct stat st;
    return stat(path, &st) == 0 && (st.st_mode & S_IFMT) == S_IFREG;
}

static int same_text(const char *a, const char *b)
{
    for (; *a && *b; a++, b++)
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) return 0;
    return *a == *b;
}

/* The entry this game path names, or -1. name: relative ("assets/djv2.sod") or a host path that ends in
 * "/<entry>"; compared without case, as the game's own lookups are. */
static int find_entry(const char *name)
{
    size_t n = strlen(name);
    int i;
    for (i = 0; i < g_n; i++) {
        size_t m = strlen(g_files[i]);
        if (n == m && same_text(name, g_files[i])) return i;
        if (n > m && name[n - m - 1] == '/' && same_text(name + n - m, g_files[i])) return i;
    }
    return -1;
}

#if !defined(_WIN32)
extern void (*g_xbox_host_path_override)(char *host_path, size_t size);
static void (*g_next_override)(char *host_path, size_t size);

/* [ps5 port] "CPU strength boost": the menu picks which prebuilt AI archive the game is given.
 * content-files/assets/ai/ai_boost1.viv (Hard), ai_boost2.viv (1.5x), ai_boost3.viv (2x), built by make_hard_ai.py.
 * Off gives the game's own ai.viv, even when files.ini lists one. */
extern int recomp_settings_get(const char *section, const char *key, int def);
static int is_ai_archive(const char *p)
{
    static const char tail[] = "assets/ai/ai.viv";
    size_t n = strlen(p), m = sizeof tail - 1;
    return n >= m && same_text(p + n - m, tail) && (n == m || p[n - m - 1] == '/');
}

/* The runtime's last word on a host path the game opens (kernel_path.c): a listed file comes from content-files.
 * Anything else goes on to the override that was there before (ps5_text.c's misc.viv). */
static void serve_content(char *host_path, size_t size)
{
    size_t dn = strlen(g_dir);
    int i;
    if (is_ai_archive(host_path) && strncmp(host_path, g_dir, dn) != 0) {
        int level = recomp_settings_get("game", "cpu_boost", 0);
        char alt[CF_PATH];
        if (level >= 1 && level <= 3) {
            int alen = snprintf(alt, sizeof alt, "%s/assets/ai/ai_boost%d.viv", g_dir, level);
            if (alen > 0 && (size_t)alen < sizeof alt && (size_t)alen < size && exists(alt)) {
                static unsigned told_ai;
                if (told_ai++ < 4) fprintf(stderr, "[CONTENT] CPU boost %d: %s -> %s\n", level, host_path, alt);
                snprintf(host_path, size, "%s", alt);
                return;
            }
            fprintf(stderr, "[CONTENT] CPU boost %d: %s is missing, the game's own AI is used\n", level, alt);
        }
        if (g_next_override) g_next_override(host_path, size);
        return;
    }
    if (g_n && strncmp(host_path, g_dir, dn) != 0 && (i = find_entry(host_path)) >= 0
            && dn + 1 + strlen(g_files[i]) < size) {
        static unsigned told;
        char from[CF_PATH];
        snprintf(from, sizeof from, "%s", host_path);
        snprintf(host_path, size, "%s/%s", g_dir, g_files[i]);
        if (told++ < 32) fprintf(stderr, "[CONTENT] %s -> %s\n", from, host_path);
        return;
    }
    if (g_next_override) g_next_override(host_path, size);
}
#endif

int content_files_start(const char *dir)
{
    const char *env = getenv("RECOMP_CONTENT_FILES");
    char ini[CF_PATH], line[512], path[CF_PATH];
    FILE *f;
    int listed = 0, missing = 0, in_section = 0;
    if (g_started) return g_n;
    g_started = 1;
    if (env && (!strcmp(env, "off") || !strcmp(env, "0"))) {
        fprintf(stderr, "[CONTENT] RECOMP_CONTENT_FILES=%s: the content files are off\n", env);
        return 0;
    }
    if (dir && *dir) snprintf(g_dir, sizeof g_dir, "%s", dir);
    else if (env && *env) snprintf(g_dir, sizeof g_dir, "%s", env);
    else default_dir(g_dir, sizeof g_dir);
    forward_slashes(g_dir);
    { size_t n = strlen(g_dir); while (n > 1 && g_dir[n - 1] == '/') g_dir[--n] = 0; }

    snprintf(ini, sizeof ini, "%s/files.ini", g_dir);
    if (!(f = fopen(ini, "r"))) {
        fprintf(stderr, "[CONTENT] no %s: no FFNY Studio fighters (copy FFNY Online's mod-manager/content-files "
                "folder there)\n", ini);
        g_dir[0] = 0;
        return 0;
    }
    while (fgets(line, sizeof line, f)) {
        char *s = line, *e;
        while (*s == ' ' || *s == '\t') s++;
        e = s + strlen(s);
        while (e > s && (e[-1] == '\n' || e[-1] == '\r' || e[-1] == ' ' || e[-1] == '\t')) *--e = 0;
        if (!*s || *s == ';' || *s == '#') continue;
        if (*s == '[') { in_section = !strcmp(s, "[content-files]"); continue; }
        if (!in_section) continue;
        if (!strncmp(s, "schema=", 7) && atoi(s + 7) != 1)
            fprintf(stderr, "[CONTENT] files.ini schema %s (this build reads 1); reading it anyway\n", s + 7);
        if (!strncmp(s, "applied=", 8) && s[8])
            fprintf(stderr, "[CONTENT] packs in this set: %s\n", s + 8);
        if (strncmp(s, "file=", 5) || !s[5]) continue;
        listed++;
        s += 5;
        forward_slashes(s);
        while (*s == '/') s++;
        if (strstr(s, "..") || strlen(s) >= sizeof g_files[0]) {
            fprintf(stderr, "[CONTENT] skipped an entry that is not a plain game path: %s\n", s);
            continue;
        }
        snprintf(path, sizeof path, "%s/%s", g_dir, s);
        if (!exists(path)) {
            fprintf(stderr, "[CONTENT] listed but not there: %s\n", path);
            missing++;
            continue;
        }
        if (g_n < CF_MAX_FILES && find_entry(s) < 0)
            snprintf(g_files[g_n++], sizeof g_files[0], "%s", s);
    }
    fclose(f);
    fprintf(stderr, "[CONTENT] %s: %d of %d listed files served%s\n", g_dir, g_n, listed,
            missing ? " (copy the whole content-files folder: some are missing)" : "");
#if !defined(_WIN32)
    {   /* [ps5 port] always: the CPU boost needs no listed file */
        g_next_override = g_xbox_host_path_override;
        g_xbox_host_path_override = serve_content;
    }
#else
    if (g_n)
        fprintf(stderr, "[CONTENT] this Windows build does not redirect game files; the files are read by the "
                "fighter code only\n");
#endif
    return g_n;
}

int content_files_count(void)
{
    return g_n;
}

FILE *netplay_open_fight_file(const char *name, int *overridden)
{
    char rel[256], path[CF_PATH];
    FILE *f = NULL;
    int i;
    *overridden = 0;
    snprintf(rel, sizeof rel, "%s", name);
    forward_slashes(rel);
    if (g_n && (i = find_entry(rel)) >= 0) {
        snprintf(path, sizeof path, "%s/%s", g_dir, g_files[i]);
        if ((f = fopen(path, "rb")) != NULL) {
            *overridden = 1;
            return f;
        }
    }
    snprintf(path, sizeof path, "%s/%s", game_dir(), rel);
    f = fopen(path, "rb");
#if !defined(_WIN32)
    if (!f) {
        /* the game's files keep the disc's case; GameData may not (the runtime matches case as it opens) */
        char *slash = strrchr(path, '/');
        if (slash) {
            char *c;
            for (c = slash + 1; *c; c++) *c = (char)tolower((unsigned char)*c);
            f = fopen(path, "rb");
        }
    }
#endif
    return f;
}
