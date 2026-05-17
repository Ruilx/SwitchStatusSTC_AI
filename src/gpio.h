#ifndef __GPIO_H__
#define __GPIO_H__

#include "../include/STC8G.h"
#include "../include/config.h"

/* ---------------------------------------------------------
 * GPIO Initialization
 * Call once at startup before enabling interrupts
 * --------------------------------------------------------- */
void gpio_init(void);

/* ---------------------------------------------------------
 * OUT Pin Control (P5.5, Open-Drain)
 * --------------------------------------------------------- */
void out_set(uint8_t on);   /* 1 = P-MOS ON (P5.5 low), 0 = P-MOS OFF (P5.5 high-Z) */
uint8_t out_get(void);      /* Returns current OUT state */

#endif /* __GPIO_H__ */
