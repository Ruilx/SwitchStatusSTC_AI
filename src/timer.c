#include "timer.h"

/* 1ms system tick counter */
volatile uint16_t g_tick_ms = 0;

/* ---------------------------------------------------------
 * TIMER0 reload value for 1ms interrupt at 24MHz
 * Using 1T mode (AUXR.7 = T0x12 = 1):
 *   Reload = 65536 - (SYS_CLK_HZ / 1000)
 *          = 65536 - 24000 = 41536 = 0xA280
 * --------------------------------------------------------- */
#define T0_RELOAD_H     0xA2
#define T0_RELOAD_L     0x80

/* ---------------------------------------------------------
 * timer_init()
 * TIMER0: 16-bit auto-reload, 1T mode, 1ms interrupt
 * TIMER1: Used as UART1 baud rate generator (configured in uart.c)
 * --------------------------------------------------------- */
void timer_init(void)
{
    /* TIMER0 - 16-bit auto-reload mode (mode 0) */
    TMOD &= 0xF0;       /* Clear T0 mode bits (mode 0 = auto-reload) */

    /* Enable 1T mode for TIMER0 (T0x12 bit in AUXR) */
    AUXR |= 0x80;       /* T0x12 = 1: TIMER0 runs at SYS_CLK (no /12) */

    /* Load initial count */
    TH0 = T0_RELOAD_H;
    TL0 = T0_RELOAD_L;

    /* Enable TIMER0 interrupt */
    ET0 = 1;

    /* Start TIMER0 */
    TR0 = 1;
}

/* ---------------------------------------------------------
 * TIMER0 ISR - fires every 1ms
 * --------------------------------------------------------- */
void timer0_isr(void) __interrupt 1
{
    g_tick_ms++;
}

/* ---------------------------------------------------------
 * timer_elapsed()
 * --------------------------------------------------------- */
uint8_t timer_elapsed(uint16_t start_tick, uint16_t duration_ms)
{
    return (uint16_t)(g_tick_ms - start_tick) >= duration_ms;
}

/* ---------------------------------------------------------
 * timer_get_tick()
 * Disable interrupts momentarily for atomic 16-bit read
 * --------------------------------------------------------- */
uint16_t timer_get_tick(void)
{
    uint16_t t;
    EA = 0;
    t = g_tick_ms;
    EA = 1;
    return t;
}
