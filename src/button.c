#include "button.h"
#include "timer.h"
#include "i2c_slave.h"
#include "uart.h"
#include "gpio.h"

/* ---------------------------------------------------------
 * Internal state
 * --------------------------------------------------------- */
static BtnState_t   g_state         = BTN_STATE_IDLE;
static uint16_t     g_state_tick    = 0;    /* Tick when state was entered */
static uint16_t     g_press_tick    = 0;    /* Tick when button was pressed */
static uint16_t     g_release_tick  = 0;    /* Tick of last release (for dbl) */
static uint8_t      g_press_count   = 0;    /* Press count for double detection */
static volatile uint8_t g_pin_event = 0;    /* Set by ISR on pin change */

/* ---------------------------------------------------------
 * Internal: post a button event to I2C registers + UART
 * --------------------------------------------------------- */
static void post_event(uint8_t event)
{
    uint8_t mask = i2c_regs[REG_BTN_ENABLE];

    /* Check event is enabled */
    switch (event) {
        case BTN_EVT_SHORT:     if (!(mask & BTN_EN_SHORT))     return; break;
        case BTN_EVT_LONG:      if (!(mask & BTN_EN_LONG))      return; break;
        case BTN_EVT_DOUBLE:    if (!(mask & BTN_EN_DOUBLE))    return; break;
        case BTN_EVT_EXTRALONG: if (!(mask & BTN_EN_EXTRALONG)) return; break;
        default: return;
    }

    i2c_regs[REG_BTN_EVENT] = event;
    i2c_update_status();
    uart_send_event(event);

    /* Extra-long: optionally toggle OUT */
    if (event == BTN_EVT_EXTRALONG) {
        if (i2c_regs[REG_XLONG_CFG] & 0x01) {
            out_set(!out_get());
            i2c_update_status();
        }
    }
}

/* ---------------------------------------------------------
 * button_init()
 * --------------------------------------------------------- */
void button_init(void)
{
    g_state       = BTN_STATE_IDLE;
    g_pin_event   = 0;
    g_press_count = 0;
}

/* ---------------------------------------------------------
 * button_pin_isr()
 * Called from Port5 ISR; sets g_pin_event flag
 * --------------------------------------------------------- */
void button_pin_isr(void)
{
    g_pin_event = 1;
    /* Clear port interrupt flag */
    ENABLE_EAXSFR();
    P5INTF &= ~(1 << 4);
    DISABLE_EAXSFR();
}

/* ---------------------------------------------------------
 * button_tick()
 * Call once per ms. Drives the button state machine.
 *
 * Physical: P5.4 active-low (button pressed -> P54 = 0)
 *           with internal pull-up enabled
 * --------------------------------------------------------- */
void button_tick(void)
{
    uint16_t now         = timer_get_tick();
    uint8_t  pin_pressed = (P54 == 0);     /* Active-low button */
    uint16_t long_ms;
    uint16_t xlong_ms;
    uint16_t dbl_ms;
    uint8_t  xlong_mult;

    /* Get thresholds from I2C registers */
    long_ms    = (uint16_t)i2c_regs[REG_LONG_THRESH]  * 100U;
    dbl_ms     = (uint16_t)i2c_regs[REG_DBL_THRESH]   * 10U;
    xlong_mult = (i2c_regs[REG_XLONG_CFG] >> 4) & 0x0F;
    if (xlong_mult < 2) xlong_mult = 2;    /* Minimum 2x long */
    xlong_ms   = long_ms * xlong_mult;

    switch (g_state) {

    case BTN_STATE_IDLE:
        if (g_pin_event || pin_pressed) {
            g_pin_event  = 0;
            g_state      = BTN_STATE_DEBOUNCE;
            g_state_tick = now;
        }
        break;

    case BTN_STATE_DEBOUNCE:
        if (timer_elapsed(g_state_tick, BTN_DEBOUNCE_MS)) {
            if (pin_pressed) {
                /* Confirmed press */
                g_press_tick = now;
                g_state      = BTN_STATE_PRESSED;
                g_state_tick = now;
            } else {
                /* Noise/bounce - back to idle */
                g_state = BTN_STATE_IDLE;
            }
        }
        break;

    case BTN_STATE_PRESSED:
        if (!pin_pressed) {
            /* Released - go classify */
            g_release_tick = now;
            g_state        = BTN_STATE_CLASSIFY;
            g_state_tick   = now;
        } else if (timer_elapsed(g_press_tick, xlong_ms)) {
            /* Extra-long press detected while still held */
            post_event(BTN_EVT_EXTRALONG);
            g_state = BTN_STATE_WAIT_RELEASE;
        } else if (timer_elapsed(g_press_tick, long_ms)) {
            /* Long press detected while held - will also check xlong */
            /* Do nothing here - wait for extralong or release */
        }
        break;

    case BTN_STATE_WAIT_RELEASE:
        /* Consumed event; wait for button to release */
        if (!pin_pressed) {
            g_state = BTN_STATE_IDLE;
        }
        break;

    case BTN_STATE_CLASSIFY:
        if (pin_pressed) {
            /* Pressed again during double-click window */
            g_press_count++;
            g_press_tick = now;
            g_state      = BTN_STATE_PRESSED;
            g_state_tick = now;
        } else if (timer_elapsed(g_state_tick, dbl_ms)) {
            /* Double-click window expired - classify based on press time */
            uint16_t held_ms = (uint16_t)(g_release_tick - g_press_tick);

            if (g_press_count >= 1) {
                /* Two presses detected within window */
                post_event(BTN_EVT_DOUBLE);
                g_press_count = 0;
            } else if (held_ms >= long_ms) {
                post_event(BTN_EVT_LONG);
            } else {
                post_event(BTN_EVT_SHORT);
            }
            g_state = BTN_STATE_IDLE;
        }
        break;

    default:
        g_state = BTN_STATE_IDLE;
        break;
    }

    /* Consume pin event if we didn't use it */
    g_pin_event = 0;
}
