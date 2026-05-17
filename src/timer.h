#ifndef __TIMER_H__
#define __TIMER_H__

#include "../include/STC8G.h"
#include "../include/config.h"

/* ---------------------------------------------------------
 * System tick counter (incremented every 1ms by TIMER0 ISR)
 * Declared volatile; read from main loop and ISRs.
 * --------------------------------------------------------- */
extern volatile uint16_t g_tick_ms;

/* ---------------------------------------------------------
 * Timer Initialization
 * --------------------------------------------------------- */
void timer_init(void);

/* ---------------------------------------------------------
 * Millisecond elapsed helper
 * Returns 1 if (g_tick_ms - start) >= duration_ms
 * Safe against rollover for durations up to 65535ms
 * --------------------------------------------------------- */
uint8_t timer_elapsed(uint16_t start_tick, uint16_t duration_ms);

/* ---------------------------------------------------------
 * Get current tick snapshot (atomic read)
 * --------------------------------------------------------- */
uint16_t timer_get_tick(void);

#endif /* __TIMER_H__ */
