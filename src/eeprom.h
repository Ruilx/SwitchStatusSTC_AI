#ifndef __EEPROM_H__
#define __EEPROM_H__

#include "../include/STC8G.h"
#include "../include/config.h"

/* ---------------------------------------------------------
 * Config structure stored in EEPROM
 * Keep __packed__ alignment for byte-accurate IAP writes
 * --------------------------------------------------------- */
typedef struct {
    uint16_t magic;             /* EEPROM_MAGIC (0xA55A) - validity check */
    uint8_t  long_thresh;       /* REG_LONG_THRESH default */
    uint8_t  dbl_thresh;        /* REG_DBL_THRESH default */
    uint8_t  xlong_cfg;         /* REG_XLONG_CFG default */
    uint8_t  btn_enable;        /* REG_BTN_ENABLE default */
    uint8_t  boot_cfg;          /* REG_BOOT_CFG default */
    uint8_t  control;           /* REG_CONTROL last value */
} __attribute__((packed)) EepromConfig_t;

/* Size of config area written to EEPROM */
#define EEPROM_CONFIG_SIZE  sizeof(EepromConfig_t)

/* ---------------------------------------------------------
 * Read 7-byte self-managed UID from EEPROM sector 1
 * Returns 1 if valid UID found, 0 if UID not yet programmed (buf filled with 0xFF)
 * uid: output buffer, must be CHIP_UID_LEN bytes
 * --------------------------------------------------------- */
uint8_t eeprom_read_uid(uint8_t *uid);

/* ---------------------------------------------------------
 * Write 7-byte UID to EEPROM sector 1
 * Erases sector, writes magic byte + 7 UID bytes
 * --------------------------------------------------------- */
void eeprom_write_uid(const uint8_t *uid);

/* ---------------------------------------------------------
 * Load config from EEPROM into i2c_regs[]
 * Returns 1 if valid config was loaded, 0 if defaults used
 * --------------------------------------------------------- */
uint8_t eeprom_load_config(void);

/* ---------------------------------------------------------
 * Save current i2c_regs[] config values to EEPROM
 * Only writes if values have changed (avoids unnecessary wear)
 * --------------------------------------------------------- */
void eeprom_save_config(void);

#endif /* __EEPROM_H__ */
