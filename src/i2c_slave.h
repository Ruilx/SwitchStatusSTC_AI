#ifndef __I2C_SLAVE_H__
#define __I2C_SLAVE_H__

#include "../include/STC8G.h"
#include "../include/config.h"

/* ---------------------------------------------------------
 * I2C register file accessible to other modules
 * --------------------------------------------------------- */
extern __xdata uint8_t i2c_regs[REG_MAP_SIZE];

/* ---------------------------------------------------------
 * I2C Slave Initialization
 * Call after GPIO init and before enabling global interrupts
 * --------------------------------------------------------- */
void i2c_slave_init(void);

/* ---------------------------------------------------------
 * Update I2C STATUS register to reflect current state
 * Called after OUT state or button event changes
 * --------------------------------------------------------- */
void i2c_update_status(void);

#endif /* __I2C_SLAVE_H__ */
