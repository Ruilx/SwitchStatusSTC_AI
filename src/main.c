#include "../include/STC8G.h"
#include "../include/config.h"
#include "gpio.h"
#include "timer.h"
#include "uart.h"
#include "i2c_slave.h"
#include "button.h"
#include "eeprom.h"
#include <string.h>

/* ---------------------------------------------------------
 * Command processing
 * Supported commands (case-insensitive, ASCII over UART):
 *
 *   GET STATUS              -> OK <out_state> <btn_event_pending>
 *   GET CONFIG              -> OK <long> <dbl> <xlong> <en> <boot>
 *   GET EVENT               -> OK <last_btn_event>
 *   GET UID                 -> OK <7 hex bytes space-separated> | ERR 2 (not set)
 *   SET OUT 0|1             -> OK
 *   SET UID <B0> ... <B6>   -> OK (7 hex bytes space-separated, e.g. AA BB CC DD EE FF 00)
 *   SET CONFIG LONG <val>   -> OK
 *   SET CONFIG DBL <val>    -> OK
 *   SET CONFIG XLONG <val>  -> OK
 *   SET CONFIG EN <val>     -> OK
 *   SET CONFIG BOOT <val>   -> OK
 *   SAVE CONFIG             -> OK
 *
 * Response format: "OK [data]\r\n" or "ERR <code>\r\n"
 * --------------------------------------------------------- */

#define CMD_BUF_LEN  UART_RX_BUF_SIZE

static __xdata char cmd[CMD_BUF_LEN];

/* Simple case-insensitive prefix compare */
static uint8_t cmd_starts(const char *prefix)
{
    uint8_t i = 0;
    while (prefix[i]) {
        char c = cmd[i];
        if (c >= 'a' && c <= 'z') c -= 32;
        if (c != prefix[i]) return 0;
        i++;
    }
    return 1;
}

/* Parse unsigned decimal from string pointer */
static uint8_t parse_uint8(const char *s)
{
    uint8_t v = 0;
    while (*s >= '0' && *s <= '9') {
        v = (uint8_t)(v * 10 + (*s - '0'));
        s++;
    }
    return v;
}

/* Send hex byte */
static void send_hex_byte(uint8_t b)
{
    const char hex[] = "0123456789ABCDEF";
    uart_send_byte(hex[b >> 4]);
    uart_send_byte(hex[b & 0x0F]);
}

/* ---------------------------------------------------------
 * process_command()
 * Parse and execute one command line in cmd[]
 * --------------------------------------------------------- */
static void process_command(void)
{
    /* Normalize: convert lowercase to uppercase in-place */
    uint8_t i;
    for (i = 0; cmd[i]; i++) {
        if (cmd[i] >= 'a' && cmd[i] <= 'z') cmd[i] -= 32;
    }

    /* GET STATUS */
    if (cmd_starts("GET STATUS")) {
        uart_send_str("OK ");
        uart_send_byte('0' + out_get());
        uart_send_byte(' ');
        uart_send_byte((i2c_regs[REG_BTN_EVENT] != BTN_EVT_NONE) ? '1' : '0');
        uart_send_str("\r\n");
        return;
    }

    /* GET CONFIG */
    if (cmd_starts("GET CONFIG")) {
        uart_send_str("OK ");
        send_hex_byte(i2c_regs[REG_LONG_THRESH]);
        uart_send_byte(' ');
        send_hex_byte(i2c_regs[REG_DBL_THRESH]);
        uart_send_byte(' ');
        send_hex_byte(i2c_regs[REG_XLONG_CFG]);
        uart_send_byte(' ');
        send_hex_byte(i2c_regs[REG_BTN_ENABLE]);
        uart_send_byte(' ');
        send_hex_byte(i2c_regs[REG_BOOT_CFG]);
        uart_send_str("\r\n");
        return;
    }

    /* GET EVENT */
    if (cmd_starts("GET EVENT")) {
        uint8_t ev = i2c_regs[REG_BTN_EVENT];
        uart_send_str("OK ");
        uart_send_byte('0' + ev);
        uart_send_str("\r\n");
        /* Clear event after read */
        i2c_regs[REG_BTN_EVENT] = BTN_EVT_NONE;
        i2c_update_status();
        return;
    }

    /* GET UID */
    if (cmd_starts("GET UID")) {
        __xdata uint8_t uid[CHIP_UID_LEN];
        uint8_t j;
        if (!eeprom_read_uid(uid)) {
            uart_send_str("ERR 2\r\n");  /* UID not programmed */
        } else {
            uart_send_str("OK ");
            for (j = 0; j < CHIP_UID_LEN; j++) {
                send_hex_byte(uid[j]);
                if (j < CHIP_UID_LEN - 1) uart_send_byte(' ');
            }
            uart_send_str("\r\n");
        }
        return;
    }

    /* SET UID <B0> <B1> <B2> <B3> <B4> <B5> <B6> (7 hex bytes) */
    if (cmd_starts("SET UID ")) {
        /* Parse 7 hex bytes from cmd[8] onwards, space-separated */
        __xdata uint8_t uid[CHIP_UID_LEN];
        const char *p = &cmd[8];
        uint8_t j;
        uint8_t ok = 1;
        for (j = 0; j < CHIP_UID_LEN; j++) {
            uint8_t hi, lo;
            /* Skip space */
            while (*p == ' ') p++;
            if (!*p || !*(p+1)) { ok = 0; break; }
            /* High nibble */
            hi = (*p >= 'A' && *p <= 'F') ? (*p - 'A' + 10) :
                 (*p >= '0' && *p <= '9') ? (*p - '0') : 0xFF;
            p++;
            /* Low nibble */
            lo = (*p >= 'A' && *p <= 'F') ? (*p - 'A' + 10) :
                 (*p >= '0' && *p <= '9') ? (*p - '0') : 0xFF;
            p++;
            if (hi == 0xFF || lo == 0xFF) { ok = 0; break; }
            uid[j] = (uint8_t)((hi << 4) | lo);
        }
        if (ok) {
            eeprom_write_uid(uid);
            /* Reload into I2C registers */
            for (j = 0; j < CHIP_UID_LEN; j++) {
                i2c_regs[REG_UID_BASE + j] = uid[j];
            }
            uart_send_str("OK\r\n");
        } else {
            uart_send_str("ERR 1\r\n");
        }
        return;
    }

    /* SET OUT 0|1 */
    if (cmd_starts("SET OUT ")) {
        char val = cmd[8];
        if (val == '0' || val == '1') {
            out_set(val - '0');
            i2c_regs[REG_CONTROL] = (val - '0');
            i2c_update_status();
            uart_send_str("OK\r\n");
        } else {
            uart_send_str("ERR 1\r\n");
        }
        return;
    }

    /* SET CONFIG LONG <val> */
    if (cmd_starts("SET CONFIG LONG ")) {
        uint8_t v = parse_uint8(&cmd[16]);
        if (v == 0) v = 1;
        i2c_regs[REG_LONG_THRESH] = v;
        uart_send_str("OK\r\n");
        return;
    }

    /* SET CONFIG DBL <val> */
    if (cmd_starts("SET CONFIG DBL ")) {
        uint8_t v = parse_uint8(&cmd[15]);
        if (v == 0) v = 1;
        i2c_regs[REG_DBL_THRESH] = v;
        uart_send_str("OK\r\n");
        return;
    }

    /* SET CONFIG XLONG <val> */
    if (cmd_starts("SET CONFIG XLONG ")) {
        uint8_t v = parse_uint8(&cmd[17]);
        i2c_regs[REG_XLONG_CFG] = v;
        uart_send_str("OK\r\n");
        return;
    }

    /* SET CONFIG EN <val> */
    if (cmd_starts("SET CONFIG EN ")) {
        uint8_t v = parse_uint8(&cmd[14]);
        i2c_regs[REG_BTN_ENABLE] = v & BTN_EN_ALL;
        uart_send_str("OK\r\n");
        return;
    }

    /* SET CONFIG BOOT <val> */
    if (cmd_starts("SET CONFIG BOOT ")) {
        uint8_t v = parse_uint8(&cmd[16]);
        i2c_regs[REG_BOOT_CFG] = v & 0x01;
        uart_send_str("OK\r\n");
        return;
    }

    /* SAVE CONFIG */
    if (cmd_starts("SAVE CONFIG")) {
        eeprom_save_config();
        uart_send_str("OK\r\n");
        return;
    }

    uart_send_str("ERR 0\r\n");
}

/* ---------------------------------------------------------
 * INT2 ISR (vector 10) - P5.4 falling edge
 * INT2 is enabled via INTCLKO EX2 bit; fixed falling-edge trigger.
 * --------------------------------------------------------- */
void int2_isr(void) __interrupt 10
{
    button_pin_isr();
}

/* ---------------------------------------------------------
 * main()
 * --------------------------------------------------------- */
void main(void)
{
    /* 1. Clock + GPIO (sets internal 24MHz IRC) */
    gpio_init();

    /* 2. Timer0: 1ms tick */
    timer_init();

    /* 3. UART1: 115200 baud (uses Timer1) */
    uart_init();

    /* 4. I2C Slave: address 0x55 */
    i2c_slave_init();

    /* 5. Load EEPROM config -> apply to i2c_regs[] */
    eeprom_load_config();

    /* 6. Load self-managed UID from EEPROM into I2C registers at REG_UID_BASE */
    {
        uint8_t j;
        __xdata uint8_t uid[CHIP_UID_LEN];
        eeprom_read_uid(uid);   /* fills 0xFF if not programmed */
        for (j = 0; j < CHIP_UID_LEN; j++) {
            i2c_regs[REG_UID_BASE + j] = uid[j];
        }
    }

    /* 7. Apply boot config: auto pull-low OUT on startup */
    if (i2c_regs[REG_BOOT_CFG] & 0x01) {
        out_set(1);
        i2c_regs[REG_CONTROL] = 0x01;
    }

    /* 8. Init button state machine */
    button_init();

    /* 9. Update initial I2C status register */
    i2c_update_status();

    /* 10. Enable global interrupts */
    EA = 1;

    uart_send_str("SwitchStatusSTC Ready\r\n");

    /* ----- Main Loop ----- */
    while (1) {
        /* Process UART commands */
        if (uart_cmd_available()) {
            uart_cmd_get(cmd, CMD_BUF_LEN);
            process_command();
        }

        /* Drive button state machine (1ms resolution via g_tick_ms) */
        {
            static uint16_t last_tick = 0;
            uint16_t now = timer_get_tick();
            if (now != last_tick) {
                last_tick = now;
                button_tick();
            }
        }
    }
}
