# SwitchStatusSTC

SwitchStatusSTC is a small STC8G1K08 firmware for a switch / load controller built around an STC8G1K08-36I-SOP8 MCU. It combines a button input, an open-drain output for P-MOS control, an I2C slave register map, and an ASCII UART command interface into a compact 8051-based application.

The project is built with PlatformIO and SDCC, using the `intel_mcs51` platform and the custom STC8G board definition included in this repository.

## Features

- Button input on P5.4 with interrupt-driven edge detection
- Open-drain output on P5.5 for P-MOS gate control
- I2C slave interface with a small register map
- UART ASCII command interface at 115200 baud
- 1 ms system tick based on Timer0
- EEPROM-backed configuration storage
- Self-managed 7-byte UID stored in EEPROM

## Hardware Overview

Target MCU: STC8G1K08-36I-SOP8

Pin usage:

- P5.4: Button input, active-low, INT2 source
- P5.5: Open-drain output, low = ON, high-Z = OFF
- P3.0: UART RxD
- P3.1: UART TxD
- P3.2: I2C SCL
- P3.3: I2C SDA

The firmware configures the internal IRC clock to 24 MHz.

## Build and Upload

This project targets PlatformIO with the `intel_mcs51` platform and SDCC.

### Build

```bash
pio run
```

### Upload

The upload flow uses `stcgal` in manual power-cycle mode.

```bash
pio run -t upload
```

By default, the project uses `COM3` and `115200` baud in `platformio.ini`. Adjust `upload_port` if your STC programmer is mapped to a different COM port.

## Firmware Architecture

The firmware is split into small modules:

- `gpio`: clock setup and pin mode configuration
- `timer`: 1 ms system tick
- `uart`: command parser, transmit/receive buffering, event output
- `i2c_slave`: register-based I2C slave implementation
- `button`: button state machine and press classification
- `eeprom`: IAP helpers, configuration load/save, UID storage
- `main`: startup sequence and command dispatch

## UART Command Interface

Commands are ASCII text and are case-insensitive. Each command line ends with `\r`, `\n`, or `\r\n`.

### Read Commands

- `GET STATUS`  
	Returns the current output state and whether a button event is pending.

- `GET CONFIG`  
	Returns the current configuration values.

- `GET EVENT`  
	Returns the last button event and clears it.

- `GET UID`  
	Returns the self-managed 7-byte UID stored in EEPROM.

### Write Commands

- `SET OUT 0` or `SET OUT 1`  
	Controls the output state immediately.

- `SET UID <B0> <B1> <B2> <B3> <B4> <B5> <B6>`  
	Stores a custom 7-byte UID in EEPROM. Each byte must be written as two hexadecimal characters.

- `SET CONFIG LONG <value>`  
	Sets the long-press threshold in units of 100 ms.

- `SET CONFIG DBL <value>`  
	Sets the double-click window in units of 10 ms.

- `SET CONFIG XLONG <value>`  
	Sets the extra-long configuration byte.

- `SET CONFIG EN <mask>`  
	Sets the button event enable mask.

- `SET CONFIG BOOT <value>`  
	Sets the boot output behavior.

- `SAVE CONFIG`  
	Writes the current configuration to EEPROM.

### UART Responses

Success:

- `OK`
- `OK <data>`

Errors:

- `ERR 0` for unknown command
- `ERR 1` for invalid arguments
- `ERR 2` for UID not programmed

## I2C Slave Register Map

The firmware exposes a register-based I2C slave interface.

| Address | Name | Access | Description |
| --- | --- | --- | --- |
| `0x00` | `REG_DEVICE_ID` | R | Fixed device ID, value `0xA5` |
| `0x01` | `REG_STATUS` | R | Status bits: output state, button event pending |
| `0x02` | `REG_CONTROL` | R/W | Output control, bit0 = 1 pulls P5.5 low |
| `0x03` | `REG_BTN_EVENT` | R/W | Button event value, cleared on read |
| `0x04` | `REG_BTN_ENABLE` | R/W | Event enable mask |
| `0x05` | `REG_LONG_THRESH` | R/W | Long-press threshold in 100 ms units |
| `0x06` | `REG_DBL_THRESH` | R/W | Double-click window in 10 ms units |
| `0x07` | `REG_XLONG_CFG` | R/W | Extra-long configuration |
| `0x08` | `REG_BOOT_CFG` | R/W | Boot behavior configuration |
| `0x10`-`0x16` | `REG_UID_BASE` | R | Self-managed 7-byte UID |

## EEPROM Layout

The firmware uses the internal STC8G EEPROM via IAP.

- `0x0000` - configuration block
- `0x0200` - self-managed UID block

The UID block uses a small validity marker followed by 7 bytes of user-defined data.

## Notes

- The firmware enables extended SFR access when touching registers in the `0xFD00` to `0xFFFF` range.
- INT2 is used for the P5.4 button input, and it is enabled through `INTCLKO`.
- The I2C slave implementation is register-driven and keeps the output and event state synchronized with the UART interface.
- The project is intended for the STC8G1K08 SOP8 package and should be verified on the target board before final use.

## Repository Layout

```text
.
├─ boards/
├─ include/
├─ src/
├─ data/
├─ docs/
├─ test/
├─ platformio.ini
└─ README.md
```

## License

No explicit license has been provided in this repository.
