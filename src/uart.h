#ifndef __UART_H__
#define __UART_H__

#include "../include/STC8G.h"
#include "../include/config.h"

/* ---------------------------------------------------------
 * UART Initialization
 * - TIMER1 as baud rate generator (1T, mode 2 auto-reload)
 * - UART1 mode 1 (8-bit, no parity)
 * - Baud: UART_BAUD defined in config.h
 * --------------------------------------------------------- */
void uart_init(void);

/* ---------------------------------------------------------
 * Send one byte (blocks if TX buffer full)
 * --------------------------------------------------------- */
void uart_send_byte(uint8_t ch);

/* ---------------------------------------------------------
 * Send null-terminated string
 * --------------------------------------------------------- */
void uart_send_str(const char *s);

/* ---------------------------------------------------------
 * Check if a complete command line is available
 * Returns 1 if a line ending with \r or \n has been received
 * --------------------------------------------------------- */
uint8_t uart_cmd_available(void);

/* ---------------------------------------------------------
 * Copy the received command line into buf (max len bytes)
 * Clears the internal pending flag after copy
 * --------------------------------------------------------- */
void uart_cmd_get(char *buf, uint8_t len);

/* ---------------------------------------------------------
 * Send button event notification to host
 * event: BTN_EVT_SHORT / LONG / DOUBLE / EXTRALONG
 * --------------------------------------------------------- */
void uart_send_event(uint8_t event);

#endif /* __UART_H__ */
