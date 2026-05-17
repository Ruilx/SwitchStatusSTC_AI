#include "gpio.h"

/* Current OUT state (1=on, 0=off) */
static uint8_t g_out_state = 0;

/* ---------------------------------------------------------
 * gpio_init()
 * Configure all IO pins for this project:
 *   P5.4 - Quasi-bidirectional (default), INT2 external interrupt (falling edge)
 *   P5.5 - Open-drain output (P-MOS control)
 *   P3.0 - Quasi-bidirectional (UART RxD)
 *   P3.1 - Quasi-bidirectional (UART TxD)
 *   P3.2 - Quasi-bidirectional (I2C SCL, managed by I2C hardware)
 *   P3.3 - Quasi-bidirectional (I2C SDA, managed by I2C hardware)
 *
 * STC8G GPIO Mode Table (M1:M0):
 *   00 = Quasi-bidirectional (default, with weak pull-up)
 *   01 = Push-pull output
 *   10 = Input-only / High-impedance
 *   11 = Open-drain output
 * --------------------------------------------------------- */
void gpio_init(void)
{
    /* --- Configure system clock to 24MHz internal IRC --- */
    ENABLE_EAXSFR();
    CLKSEL  = 0x00;     /* Select internal IRC as clock source */
    CLKDIV  = 0x00;     /* No division, full speed */
    HIRCCR  = 0x80;     /* Enable 24MHz IRC */
    DISABLE_EAXSFR();

    /* --- P5.4 (BTN): Quasi-bidirectional with internal pull-up (default) --- */
    /* M1=0, M0=0 -> quasi-bidirectional. No change needed, reset default. */
    P5M1 &= ~(1 << 4);
    P5M0 &= ~(1 << 4);

    /* Enable internal pull-up on P5.4 via extended SFR */
    ENABLE_EAXSFR();
    P5PU |= (1 << 4);
    DISABLE_EAXSFR();

    /* --- P5.4 (INT2): Enable external interrupt 2, falling edge --- */
    /* INTCLKO (8FH) B4 = EX2: enable INT2. INT2 is fixed falling-edge trigger. */
    INTCLKO |= 0x10;

    /* --- P5.5 (OUT): Open-drain output, default high-Z (P-MOS OFF) --- */
    /* M1=1, M0=1 -> Open-drain. Writing P55=1 -> high-Z, P55=0 -> pull low */
    P5M1 |= (1 << 5);
    P5M0 |= (1 << 5);
    P55 = 1;            /* Start with P-MOS OFF (high-Z) */
    g_out_state = 0;

    /* --- P3.0/P3.1 (UART): Quasi-bidirectional (default) --- */
    P3M1 &= ~(0x03);
    P3M0 &= ~(0x03);

    /* --- P3.2/P3.3 (I2C SCL/SDA): Quasi-bidirectional (managed by I2C HW) --- */
    P3M1 &= ~(0x0C);
    P3M0 &= ~(0x0C);

    /* Global interrupt enable is set in main() after all init */
    /* INT2 is enabled via INTCLKO above; no IE2 bit needed for INT2 */
}

/* ---------------------------------------------------------
 * out_set()
 * --------------------------------------------------------- */
void out_set(uint8_t on)
{
    if (on) {
        P55 = 0;        /* Pull low -> P-MOS ON */
        g_out_state = 1;
    } else {
        P55 = 1;        /* High-Z -> P-MOS OFF */
        g_out_state = 0;
    }
}

/* ---------------------------------------------------------
 * out_get()
 * --------------------------------------------------------- */
uint8_t out_get(void)
{
    return g_out_state;
}
