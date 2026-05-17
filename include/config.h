#ifndef __CONFIG_H__
#define __CONFIG_H__

/* =========================================================
 * SwitchStatusSTC - Global Configuration
 * MCU: STC8G1K08-36I-SOP8
 * ========================================================= */

/* ---------------------------------------------------------
 * Extended SFR Access (EAXFR)
 * Required before accessing registers at 0xFD00~0xFFFF:
 *   I2C, Port Interrupts, Clock, Pull-up config, etc.
 * --------------------------------------------------------- */
#define ENABLE_EAXSFR()     (P_SW2 |= 0x80)
#define DISABLE_EAXSFR()    (P_SW2 &= ~0x80)

/* ---------------------------------------------------------
 * System Clock
 * Using internal IRC at 24MHz
 * --------------------------------------------------------- */
#define SYS_CLK_HZ          24000000UL

/* ---------------------------------------------------------
 * UART
 * --------------------------------------------------------- */
#define UART_BAUD           115200UL
#define UART_RX_BUF_SIZE    64
#define UART_TX_BUF_SIZE    64

/* ---------------------------------------------------------
 * I2C Slave
 * Placeholder address - adjust before final hardware test
 * --------------------------------------------------------- */
#define I2C_SLAVE_ADDR      0x55    /* 7-bit slave address (placeholder) */

/* ---------------------------------------------------------
 * I2C Register Map
 * --------------------------------------------------------- */
#define REG_DEVICE_ID       0x00    /* R    Fixed device identifier (0xA5) */
#define REG_STATUS          0x01    /* R    bit0=OUT state, bit1=button event pending */
#define REG_CONTROL         0x02    /* R/W  bit0: write 1->pull OUT low, 0->high-Z */
#define REG_BTN_EVENT       0x03    /* R/W  0=none,1=short,2=long,3=double,4=extralong (write 0 to clear) */
#define REG_BTN_ENABLE      0x04    /* R/W  bit0=short,bit1=long,bit2=double,bit3=extralong enable */
#define REG_LONG_THRESH     0x05    /* R/W  Long press threshold (unit: 100ms, default=10 -> 1s) */
#define REG_DBL_THRESH      0x06    /* R/W  Double-click window (unit: 10ms, default=25 -> 250ms) */
#define REG_XLONG_CFG       0x07    /* R/W  bit0=toggle OUT on extralong; bits[7:4]=multiplier(2=2x) */
#define REG_BOOT_CFG        0x08    /* R/W  bit0=pull OUT low on power-up */
#define REG_UID_BASE        0x10    /* R    7-byte chip UID at 0x10~0x16 */

#define REG_MAP_SIZE        0x17    /* Total register map size */

#define DEVICE_ID_VALUE     0xA5

/* ---------------------------------------------------------
 * Status Register Bits (REG_STATUS)
 * --------------------------------------------------------- */
#define STATUS_OUT_BIT      0x01    /* bit0: current OUT pin state (1=low/on, 0=high-Z/off) */
#define STATUS_BTN_BIT      0x02    /* bit1: unread button event pending */

/* ---------------------------------------------------------
 * Button Event Values (REG_BTN_EVENT)
 * --------------------------------------------------------- */
#define BTN_EVT_NONE        0x00
#define BTN_EVT_SHORT       0x01
#define BTN_EVT_LONG        0x02
#define BTN_EVT_DOUBLE      0x03
#define BTN_EVT_EXTRALONG   0x04

/* ---------------------------------------------------------
 * Button Enable Mask Bits (REG_BTN_ENABLE)
 * --------------------------------------------------------- */
#define BTN_EN_SHORT        0x01
#define BTN_EN_LONG         0x02
#define BTN_EN_DOUBLE       0x04
#define BTN_EN_EXTRALONG    0x08
#define BTN_EN_ALL          0x0F

/* ---------------------------------------------------------
 * Button Default Thresholds
 * --------------------------------------------------------- */
#define BTN_DEBOUNCE_MS     20      /* Debounce time in ms */
#define BTN_LONG_THRESH_DEF 10      /* Default long press: 10 x 100ms = 1000ms */
#define BTN_DBL_THRESH_DEF  25      /* Default double-click window: 25 x 10ms = 250ms */
#define BTN_XLONG_MULT_DEF  3       /* Default extralong multiplier: 3x long thresh = 3s */

/* ---------------------------------------------------------
 * EEPROM (IAP) Configuration Storage
 * STC8G1K08 EEPROM: 4KB, address 0x0000~0x0FFF
 * Sector 0 (0x0000~0x01FF): device config
 * Sector 1 (0x0200~0x03FF): chip UID (self-managed, 7 bytes)
 * --------------------------------------------------------- */
#define EEPROM_CONFIG_ADDR  0x0000  /* Start address of config in EEPROM */
#define EEPROM_UID_ADDR     0x0200  /* Start address of UID in EEPROM (sector 1) */
#define EEPROM_MAGIC        0xA55A  /* Config validity marker */
#define EEPROM_UID_MAGIC    0xB4    /* UID sector validity marker (1 byte prefix) */
#define EEPROM_SECTOR_SIZE  512     /* IAP erase sector size for STC8G */

/* ---------------------------------------------------------
 * Chip UID (self-managed, stored in EEPROM sector 1)
 * --------------------------------------------------------- */
#define CHIP_UID_LEN        7       /* 7-byte self-managed UID */

/* ---------------------------------------------------------
 * OUT Pin Control Helpers
 * P5.5: Open-drain mode (M1=1, M0=0)
 *   Write 0 to P55 -> pulls low -> P-MOS ON
 *   Write 1 to P55 -> high-Z via external pull-up -> P-MOS OFF
 * --------------------------------------------------------- */
#define OUT_ON()            (P55 = 0)   /* Enable output (P-MOS ON) */
#define OUT_OFF()           (P55 = 1)   /* Disable output (P-MOS OFF) */

/* ---------------------------------------------------------
 * Boolean helpers
 * --------------------------------------------------------- */

typedef unsigned char  uint8_t;
typedef unsigned short uint16_t;
typedef unsigned long  uint32_t;
typedef signed char    int8_t;
typedef signed short   int16_t;

#endif /* __CONFIG_H__ */
