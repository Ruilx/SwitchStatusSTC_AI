#include "i2c_slave.h"
#include "gpio.h"

/* ---------------------------------------------------------
 * I2C Register File
 * All register access from Master goes through this array.
 * --------------------------------------------------------- */
__xdata uint8_t i2c_regs[REG_MAP_SIZE];

/* Current register pointer set by master write */
static uint8_t reg_ptr = 0;

/* ---------------------------------------------------------
 * i2c_slave_init()
 * Extended SFR access (EAXSFR) required for all I2C SFRs.
 *
 * I2C pins: SCL=P3.2, SDA=P3.3 (default mapping)
 * I2CCFG:
 *   bit7  = ENI2C  (1 = enable I2C)
 *   bit6  = MSSL   (0 = slave mode)
 * I2CSLADR:
 *   bits[7:1] = slave address
 *   bit0      = MA (0 = general call disabled)
 * I2CSLCR:
 *   bit7 = ESTAI  (1 = enable START interrupt)
 *   bit6 = ERXI   (1 = enable RX interrupt)
 *   bit5 = ETXI   (1 = enable TX interrupt)
 *   bit4 = ESTOI  (1 = enable STOP interrupt)
 * --------------------------------------------------------- */
void i2c_slave_init(void)
{
    uint8_t i;

    /* Initialize register defaults */
    for (i = 0; i < REG_MAP_SIZE; i++) {
        i2c_regs[i] = 0x00;
    }
    i2c_regs[REG_DEVICE_ID]    = DEVICE_ID_VALUE;
    i2c_regs[REG_BTN_ENABLE]   = BTN_EN_ALL;
    i2c_regs[REG_LONG_THRESH]  = BTN_LONG_THRESH_DEF;
    i2c_regs[REG_DBL_THRESH]   = BTN_DBL_THRESH_DEF;
    i2c_regs[REG_XLONG_CFG]    = (uint8_t)(BTN_XLONG_MULT_DEF << 4);

    ENABLE_EAXSFR();

    /* Set slave address (7-bit shifted into [7:1]) */
    I2CSLADR = (uint8_t)(I2C_SLAVE_ADDR << 1);

    /* Enable I2C, slave mode, all slave interrupts */
    /* I2CSLCR: B6=ESTAI, B5=ERXI, B4=ETXI, B3=ESTOI -> 0x78 */
    I2CSLCR = 0x78;    /* ESTAI|ERXI|ETXI|ESTOI = 1 */
    I2CCFG  = 0x80;    /* ENI2C=1, MSSL=0 (slave) */

    DISABLE_EAXSFR();

    /* Enable I2C interrupt via IE2 */
    IE2 |= 0x40;       /* I2C interrupt enable bit in IE2 */
}

/* ---------------------------------------------------------
 * i2c_update_status()
 * --------------------------------------------------------- */
void i2c_update_status(void)
{
    uint8_t st = 0;
    if (out_get()) {
        st |= STATUS_OUT_BIT;
    }
    if (i2c_regs[REG_BTN_EVENT] != BTN_EVT_NONE) {
        st |= STATUS_BTN_BIT;
    }
    i2c_regs[REG_STATUS] = st;
}

/* ---------------------------------------------------------
 * I2C Slave ISR (interrupt 24)
 *
 * I2CSLST flags (corrected per datasheet):
 *   bit6 = STAIF  - START condition received, address matched
 *   bit5 = RXIF   - received 1 byte from master
 *   bit4 = TXIF   - sent 1 byte to master (master sent ACK/NAK)
 *   bit3 = STOIF  - STOP condition detected
 *   bit1 = SLACK1 - ACK received from master (for TX)
 *   bit0 = SLACK0 - ACK to send to master (0=ACK, 1=NAK)
 *
 * Protocol:
 *   Master WRITE: [S][ADDR+W][REG_PTR][DATA...][P]
 *   Master READ:  [S][ADDR+W][REG_PTR][Sr][ADDR+R][DATA...][P]
 *
 * Flag clearing: write 0 to the flag bit in I2CSLST.
 * Clock stretching is released when the flag is cleared.
 * ACK to master: set SLACK0=0 before clearing RXIF.
 * --------------------------------------------------------- */

/* Track whether the next received byte is the register pointer */
static uint8_t first_byte = 1;

void i2c_slave_isr(void) __interrupt 24
{
    uint8_t st;

    ENABLE_EAXSFR();

    st = I2CSLST;

    /* --- START condition: master addressed us --- */
    if (st & 0x40) {    /* STAIF = bit6 */
        first_byte = 1;
        /* Pre-load TX register with current reg_ptr data for reads */
        if (reg_ptr < REG_MAP_SIZE) {
            I2CTXD = i2c_regs[reg_ptr];
        } else {
            I2CTXD = 0xFF;
        }
        I2CSLST &= ~0x40;   /* Clear STAIF to release clock stretch */
    }

    /* --- RX: master sent a byte to us --- */
    if (st & 0x20) {    /* RXIF = bit5 */
        uint8_t rxd = I2CRXD;

        if (first_byte) {
            /* First byte after START = register pointer */
            reg_ptr = rxd;
            first_byte = 0;
            /* Pre-load TX for potential subsequent read */
            if (reg_ptr < REG_MAP_SIZE) {
                I2CTXD = i2c_regs[reg_ptr];
            } else {
                I2CTXD = 0xFF;
            }
        } else {
            /* Subsequent bytes = data write */
            if (reg_ptr >= REG_MAP_SIZE) {
                /* Out of range, ignore */
            } else if (reg_ptr == REG_DEVICE_ID || reg_ptr == REG_STATUS ||
                       reg_ptr == REG_UID_BASE) {
                /* Read-only registers, ignore write */
                reg_ptr++;
            } else {
                i2c_regs[reg_ptr] = rxd;

                /* Side effects on specific register writes */
                if (reg_ptr == REG_CONTROL) {
                    out_set(rxd & 0x01);
                    i2c_update_status();
                } else if (reg_ptr == REG_BTN_EVENT && rxd == 0x00) {
                    i2c_update_status();
                }
                reg_ptr++;
            }
        }

        /* Send ACK: SLACK0=0, then clear RXIF to release clock stretch */
        I2CSLST &= ~0x01;   /* SLACK0=0: ACK */
        I2CSLST &= ~0x20;   /* Clear RXIF */
    }

    /* --- TX: master clocked out a byte we sent --- */
    if (st & 0x10) {    /* TXIF = bit4 */
        /* Handle read-and-clear for REG_BTN_EVENT */
        if (reg_ptr == REG_BTN_EVENT) {
            i2c_regs[REG_BTN_EVENT] = BTN_EVT_NONE;
            i2c_update_status();
        }
        reg_ptr++;
        /* Preload next byte for master */
        if (reg_ptr < REG_MAP_SIZE) {
            I2CTXD = i2c_regs[reg_ptr];
        } else {
            I2CTXD = 0xFF;
        }
        I2CSLST &= ~0x10;   /* Clear TXIF to release clock stretch */
    }

    /* --- STOP condition --- */
    if (st & 0x08) {    /* STOIF = bit3 */
        first_byte = 1;
        I2CSLST &= ~0x08;   /* Clear STOIF */
    }

    DISABLE_EAXSFR();
}
