/* SPDX-License-Identifier: GPL-3.0-or-later
 * Based on FFNY Online's src/patches/online_guard.h, Copyright (c) 2026 sweeax-exe (FFNY Online).
 *
 * [ps5 port] The PS5 port has no online play, so nothing is ever locked: the community-fighter code from FFNY
 * Online (src/hooks/fighter_bank_hooks.c) binds its banks as it does offline on PC. FFNY Online's own version asks
 * its netplay state here; keep this one a plain 0 until the PS5 port has netplay of its own. */
#ifndef DEFJAM_ONLINE_GUARD_H
#define DEFJAM_ONLINE_GUARD_H

static inline int ffny_online_locked(void)
{
    return 0;
}

#endif
