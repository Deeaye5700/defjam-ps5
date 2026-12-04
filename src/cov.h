#pragma once
#include <stdint.h>
extern uint8_t g_cov[2][0x800000];
extern int g_cov_hold;
#define COV(a) (g_cov[g_cov_hold][(a) & 0x7FFFFF] = 1)
void cov_tick(void);
