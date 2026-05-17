#include "uart.h"
#include "gpio.h"
#include "i2c_slave.h"
#include <string.h>

/* ---------------------------------------------------------
 * TIMER1 baud rate generator reload value
 * 1T mode (T1x12=1), mode 2 (8-bit auto-reload):
 *   Reload = 256 - (SYS_CLK_HZ / (4 * UART_BAUD))
 *          = 256 - (24000000 / (4 * 115200))
 *          = 256 - 52 = 204 = 0xCC
 * --------------------------------------------------------- */
#define T1_BAUD_RELOAD  0xCC

/* ---------------------------------------------------------
 * Ring Buffers (in XRAM)
 * --------------------------------------------------------- */
static __xdata uint8_t rx_buf[UART_RX_BUF_SIZE];
static __xdata uint8_t tx_buf[UART_TX_BUF_SIZE];

static volatile uint8_t rx_head = 0;    /* Write index (ISR writes) */
static volatile uint8_t rx_tail = 0;    /* Read index (main reads) */
static volatile uint8_t tx_head = 0;    /* Write index (main writes) */
static volatile uint8_t tx_tail = 0;    /* Read index (ISR reads) */
static volatile uint8_t tx_busy = 0;    /* 1 = TX in progress */

/* Command line buffer */
static __xdata char cmd_buf[UART_RX_BUF_SIZE];
static volatile uint8_t cmd_len = 0;
static volatile uint8_t cmd_ready = 0;

/* ---------------------------------------------------------
 * uart_init()
 * --------------------------------------------------------- */
void uart_init(void)
{
    /* TIMER1: 8-bit auto-reload mode (TMOD mode 2) */
    TMOD &= 0x0F;           /* Clear T1 mode bits */
    TMOD |= 0x20;           /* T1 mode 2: 8-bit auto-reload */

    AUXR |= 0x40;           /* T1x12=1: Timer1 runs at SYS_CLK (1T) */

    TH1 = T1_BAUD_RELOAD;
    TL1 = T1_BAUD_RELOAD;

    TR1 = 1;                /* Start Timer1 */

    /* UART1: mode 1 (8-bit, 1 stop bit), enable RX */
    SCON = 0x50;

    /* Enable UART1 interrupt */
    ES = 1;
}

/* ---------------------------------------------------------
 * uart_send_byte()
 * --------------------------------------------------------- */
void uart_send_byte(uint8_t ch)
{
    uint8_t next;

    /* Wait if TX buffer is full */
    do {
        next = (uint8_t)(tx_head + 1) % UART_TX_BUF_SIZE;
    } while (next == tx_tail);

    tx_buf[tx_head] = ch;
    tx_head = next;

    /* Kick off transmission if idle */
    EA = 0;
    if (!tx_busy) {
        tx_busy = 1;
        SBUF = tx_buf[tx_tail];
        tx_tail = (uint8_t)(tx_tail + 1) % UART_TX_BUF_SIZE;
    }
    EA = 1;
}

/* ---------------------------------------------------------
 * uart_send_str()
 * --------------------------------------------------------- */
void uart_send_str(const char *s)
{
    while (*s) {
        uart_send_byte((uint8_t)*s++);
    }
}

/* ---------------------------------------------------------
 * uart_cmd_available()
 * --------------------------------------------------------- */
uint8_t uart_cmd_available(void)
{
    return cmd_ready;
}

/* ---------------------------------------------------------
 * uart_cmd_get()
 * --------------------------------------------------------- */
void uart_cmd_get(char *buf, uint8_t len)
{
    uint8_t n = (cmd_len < len - 1) ? cmd_len : (uint8_t)(len - 1);
    uint8_t i;
    for (i = 0; i < n; i++) {
        buf[i] = cmd_buf[i];
    }
    buf[n] = '\0';
    cmd_ready = 0;
    cmd_len = 0;
}

/* ---------------------------------------------------------
 * uart_send_event()
 * --------------------------------------------------------- */
void uart_send_event(uint8_t event)
{
    switch (event) {
        case BTN_EVT_SHORT:     uart_send_str("EVT BTN SHORT\r\n");     break;
        case BTN_EVT_LONG:      uart_send_str("EVT BTN LONG\r\n");      break;
        case BTN_EVT_DOUBLE:    uart_send_str("EVT BTN DOUBLE\r\n");    break;
        case BTN_EVT_EXTRALONG: uart_send_str("EVT BTN EXTRALONG\r\n"); break;
        default: break;
    }
}

/* ---------------------------------------------------------
 * UART1 ISR (interrupt 4)
 * --------------------------------------------------------- */
void uart1_isr(void) __interrupt 4
{
    if (RI) {
        uint8_t ch;
        uint8_t next;
        RI = 0;
        ch = SBUF;

        /* Accumulate command line; ignore \r */
        if (ch == '\n') {
            if (cmd_len > 0 && !cmd_ready) {
                cmd_ready = 1;
            }
        } else if (ch != '\r') {
            if (cmd_len < (UART_RX_BUF_SIZE - 1)) {
                cmd_buf[cmd_len++] = (char)ch;
            }
        }

        /* Also store raw byte in ring buffer (for future use) */
        next = (uint8_t)(rx_head + 1) % UART_RX_BUF_SIZE;
        if (next != rx_tail) {
            rx_buf[rx_head] = ch;
            rx_head = next;
        }
    }

    if (TI) {
        TI = 0;
        if (tx_tail != tx_head) {
            SBUF = tx_buf[tx_tail];
            tx_tail = (uint8_t)(tx_tail + 1) % UART_TX_BUF_SIZE;
        } else {
            tx_busy = 0;
        }
    }
}
