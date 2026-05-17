#include "eeprom.h"
#include "i2c_slave.h"

/* ---------------------------------------------------------
 * IAP (In-Application Programming) helpers
 * STC8G IAP registers: standard (non-extended) SFRs
 *
 * IAP_CMD values:
 *   0x01 = byte read
 *   0x02 = byte program (write 1->0)
 *   0x03 = sector erase (512 bytes)
 *
 * IAP_CONTR:
 *   bit7 = IAPEN (1 = enable IAP)
 *   bit6 = SWBS  (0 = start from application code)
 *   bit5 = SWRST (0 normally)
 *   bits[2:0] = wait time (set for 24MHz: 0x05)
 *
 * Trigger sequence: write 0x5A then 0xA5 to IAP_TRIG
 * --------------------------------------------------------- */

#define IAP_WAIT_24MHZ  0x05

static void iap_enable(void)
{
    IAP_CONTR = (uint8_t)(0x80 | IAP_WAIT_24MHZ);
    IAP_TPS   = 24;     /* Wait clock = SYS_CLK_HZ / 1,000,000 = 24 */
}

static void iap_disable(void)
{
    IAP_CONTR = 0x00;
    IAP_CMD   = 0x00;
    IAP_TRIG  = 0x00;
    IAP_ADDRH = 0xFF;
    IAP_ADDRL = 0xFF;
}

static void iap_trigger(void)
{
    IAP_TRIG = 0x5A;
    IAP_TRIG = 0xA5;
    /* Short NOP delay - compiler may optimize; use _nop_() if available */
    __asm nop __endasm;
    __asm nop __endasm;
}

static uint8_t iap_read_byte(uint16_t addr)
{
    uint8_t ea_save = EA;
    uint8_t dat;
    EA = 0;
    IAP_ADDRH = (uint8_t)(addr >> 8);
    IAP_ADDRL = (uint8_t)(addr & 0xFF);
    IAP_CMD   = 0x01;
    iap_trigger();
    dat = IAP_DATA;
    EA = ea_save;
    return dat;
}

static void iap_program_byte(uint16_t addr, uint8_t dat)
{
    uint8_t ea_save = EA;
    EA = 0;
    IAP_ADDRH = (uint8_t)(addr >> 8);
    IAP_ADDRL = (uint8_t)(addr & 0xFF);
    IAP_DATA  = dat;
    IAP_CMD   = 0x02;
    iap_trigger();
    EA = ea_save;
}

static void iap_erase_sector(uint16_t addr)
{
    uint8_t ea_save = EA;
    EA = 0;
    /* Align address to sector boundary */
    IAP_ADDRH = (uint8_t)(addr >> 8);
    IAP_ADDRL = (uint8_t)(addr & 0xFF);
    IAP_CMD   = 0x03;
    iap_trigger();
    EA = ea_save;
}

/* ---------------------------------------------------------
 * eeprom_read_uid()
 * Read self-managed UID from EEPROM sector 1 (EEPROM_UID_ADDR).
 * Layout: [magic_byte][uid0][uid1]...[uid6]
 * Returns 1 if EEPROM_UID_MAGIC present, 0 if not programmed.
 * --------------------------------------------------------- */
uint8_t eeprom_read_uid(uint8_t *uid)
{
    uint8_t magic;
    uint8_t i;

    iap_enable();
    magic = iap_read_byte(EEPROM_UID_ADDR);
    for (i = 0; i < CHIP_UID_LEN; i++) {
        uid[i] = iap_read_byte((uint16_t)(EEPROM_UID_ADDR + 1 + i));
    }
    iap_disable();

    if (magic != EEPROM_UID_MAGIC) {
        for (i = 0; i < CHIP_UID_LEN; i++) uid[i] = 0xFF;
        return 0;
    }
    return 1;
}

/* ---------------------------------------------------------
 * eeprom_write_uid()
 * Erase UID sector and write magic + 7 UID bytes.
 * --------------------------------------------------------- */
void eeprom_write_uid(const uint8_t *uid)
{
    uint8_t i;
    iap_enable();
    iap_erase_sector(EEPROM_UID_ADDR);
    iap_program_byte(EEPROM_UID_ADDR, EEPROM_UID_MAGIC);
    for (i = 0; i < CHIP_UID_LEN; i++) {
        iap_program_byte((uint16_t)(EEPROM_UID_ADDR + 1 + i), uid[i]);
    }
    iap_disable();
}

/* ---------------------------------------------------------
 * eeprom_load_config()
 * --------------------------------------------------------- */
uint8_t eeprom_load_config(void)
{
    EepromConfig_t cfg;
    uint8_t *p = (uint8_t *)&cfg;
    uint8_t i;

    iap_enable();
    for (i = 0; i < (uint8_t)EEPROM_CONFIG_SIZE; i++) {
        p[i] = iap_read_byte((uint16_t)(EEPROM_CONFIG_ADDR + i));
    }
    iap_disable();

    if (cfg.magic != EEPROM_MAGIC) {
        /* No valid config - keep register defaults set by i2c_slave_init() */
        return 0;
    }

    /* Apply loaded values to I2C register array */
    i2c_regs[REG_LONG_THRESH] = cfg.long_thresh;
    i2c_regs[REG_DBL_THRESH]  = cfg.dbl_thresh;
    i2c_regs[REG_XLONG_CFG]   = cfg.xlong_cfg;
    i2c_regs[REG_BTN_ENABLE]  = cfg.btn_enable;
    i2c_regs[REG_BOOT_CFG]    = cfg.boot_cfg;
    i2c_regs[REG_CONTROL]     = cfg.control;

    return 1;
}

/* ---------------------------------------------------------
 * eeprom_save_config()
 * Compare current register values with stored config.
 * Only write if something changed (reduce EEPROM wear).
 * --------------------------------------------------------- */
void eeprom_save_config(void)
{
    EepromConfig_t old_cfg;
    EepromConfig_t new_cfg;
    uint8_t *p = (uint8_t *)&old_cfg;
    uint8_t i;
    uint8_t changed = 0;

    /* Read current EEPROM content */
    iap_enable();
    for (i = 0; i < (uint8_t)EEPROM_CONFIG_SIZE; i++) {
        p[i] = iap_read_byte((uint16_t)(EEPROM_CONFIG_ADDR + i));
    }
    iap_disable();

    /* Build new config from current register values */
    new_cfg.magic       = EEPROM_MAGIC;
    new_cfg.long_thresh = i2c_regs[REG_LONG_THRESH];
    new_cfg.dbl_thresh  = i2c_regs[REG_DBL_THRESH];
    new_cfg.xlong_cfg   = i2c_regs[REG_XLONG_CFG];
    new_cfg.btn_enable  = i2c_regs[REG_BTN_ENABLE];
    new_cfg.boot_cfg    = i2c_regs[REG_BOOT_CFG];
    new_cfg.control     = i2c_regs[REG_CONTROL];

    /* Compare */
    p = (uint8_t *)&new_cfg;
    {
        uint8_t *q = (uint8_t *)&old_cfg;
        for (i = 0; i < (uint8_t)EEPROM_CONFIG_SIZE; i++) {
            if (p[i] != q[i]) {
                changed = 1;
                break;
            }
        }
    }

    if (!changed) {
        return;
    }

    /* Erase sector then write new config byte by byte */
    iap_enable();
    iap_erase_sector(EEPROM_CONFIG_ADDR);
    for (i = 0; i < (uint8_t)EEPROM_CONFIG_SIZE; i++) {
        iap_program_byte((uint16_t)(EEPROM_CONFIG_ADDR + i), p[i]);
    }
    iap_disable();
}
