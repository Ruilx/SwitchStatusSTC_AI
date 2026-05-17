#ifndef __BUTTON_H__
#define __BUTTON_H__

#include "../include/STC8G.h"
#include "../include/config.h"

/* ---------------------------------------------------------
 * Button State Machine States
 * --------------------------------------------------------- */
typedef enum {
    BTN_STATE_IDLE = 0,
    BTN_STATE_DEBOUNCE,
    BTN_STATE_PRESSED,
    BTN_STATE_WAIT_RELEASE,
    BTN_STATE_CLASSIFY
} BtnState_t;

/* ---------------------------------------------------------
 * Button Initialization
 * Called once after gpio_init() and timer_init()
 * --------------------------------------------------------- */
void button_init(void);

/* ---------------------------------------------------------
 * Button Tick - call once per ms from main loop (or timer ISR)
 * Drives the state machine and detects events
 * --------------------------------------------------------- */
void button_tick(void);

/* ---------------------------------------------------------
 * P5.4 Port Interrupt Handler
 * Called from ISR; signals state machine of pin change
 * --------------------------------------------------------- */
void button_pin_isr(void);

#endif /* __BUTTON_H__ */
