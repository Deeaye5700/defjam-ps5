/* SPDX-License-Identifier: GPL-3.0-or-later
 * [ps5 port] What FFNY Online's community-fighter code (new_fighters.c, fighter_bank_hooks.c; by sweeax-exe,
 * github.com/sweeax-exe/ffny-online) calls that lives elsewhere in FFNY Online and that this port does not have.
 *
 * - Skins (fighter_skins.c in FFNY Online: extra outfits on a stock fighter, chosen in a window of the PC
 *   overlay) are not ported yet: a fighter pack in skin mode keeps the stock look here. New fighters, the
 *   fighters Studio adds with a cell of their own, do not need them.
 * - The camera occluder fade (FFNY Online's venue camera polish) is visual only and not part of this port. */
#include <stdint.h>
#include <stdio.h>

void fighter_skins_after_funccall(const char *text)
{
    (void)text;
}

void defjam_occluder_note_call(const char *text)
{
    (void)text;
}
