/* SPDX-License-Identifier: GPL-3.0-or-later */
/* [ps5 port] Offline Towers: what towers.c asked of FFNY Online's netplay and settings, answered for a game with no
 * network. Towers is sweeax-exe's (github.com/sweeax-exe/ffny-online, GPL-3.0-or-later). */
#ifndef DEFJAM_TOWERS_OFFLINE_H
#define DEFJAM_TOWERS_OFFLINE_H
static inline int netplay_active(void) { return 0; }
static inline int netplay_rerunning(void) { return 0; }
static inline int recomp_settings_get(const char *section, const char *key, int dflt) { (void)section; (void)key; return dflt; }
/* an atomic exchange that needs nothing from the Win32 layer on the console */
#if defined(_WIN32)
#define tw_xchg(p, v) InterlockedExchange((p), (v))
#else
#define tw_xchg(p, v) ((LONG)__atomic_exchange_n((p), (LONG)(v), __ATOMIC_SEQ_CST))
#endif
#endif
