/**
 * @file    cli_help_texts.inc
 * @brief   Embedded command help texts.
 * @author  cshsoft (csh@icworkshop.com)
 * @copyright MIT License (commercial use permitted)
 *
 * SPDX-License-Identifier: MIT
 */
// Generated from the shared CLI sources. Do not edit by hand.

struct PowerWriterHelpEntry { const char* command; const char* text; };
static const PowerWriterHelpEntry g_powerwriter_help_table[] = {
    {"", R"POWERWRITER_AT(usage: powerwriter_at_commander [-h] [-V] [--port PORT] [--baud BAUD]
                                [--encrypt] [--encrypt-key HEX]
                                [--encrypt-iv HEX] [--debug] [--quiet]
                                <command> ...

PowerWriter AT Commander command-line edition (built on the PowerWriter AT protocol core)

positional arguments:
  <command>
    list             List serial ports
    doctor           Check the dynamic library and serial port environment
    about            Show the PowerWriter AT interface introduction
    guide            Show API call order and dependencies
    info             Read writer information
    config-get       Read writer configuration
    config-set       Modify writer configuration
    set-baud         Set the device AT baud rate
    connect          Connect to the target chip
    status           Query target chip connection status
    id               Read target chip ID
    read             Read target memory
    write            Write target memory
    write-prepare    Send write prepare command
    erase            Full-chip erase the target chip
    erase-sector     Erase target sector
    ob-read          Read target OptionByte
    ob-write-vendor  Write vendor default OptionByte
    ob-write-user    Write user OptionByte
    reset            Reset the target chip
    project-info     Query offline project information
    project-load     Load offline project
    project-disable  Disable offline project
    offline-start    Start offline programming
    offline-status   Query offline programming status once
    project-switch   Switch offline project
    broadcast        Send broadcast data
    factory-sram     Run factory SRAM firmware
    factory-flash    Run factory Flash firmware
    benchmark        Sample workflow (corresponds to the C benchmark)

Extension commands (chip-specific / custom firmware support):
  extension i2c-write         Write data to an I2C slave (extension command)
  extension i2c-read          Read data from an I2C slave (extension command)
  extension target-checksum   Read the target checksum (extension command)
  extension power-on-reset    Execute a board-level PowerOnReset action (extension command)
  extension enter-test-mode   Enter the target test mode (extension command)
  extension bus-recover       Recover the target bus (extension command)
  extension offline-start-with-barcode (alias: barcode-start)
                              Start offline programming with a barcode value or QR/barcode image

Legacy top-level extension commands (i2c-write, i2c-read, target-checksum,
power-on-reset, enter-test-mode, bus-recover, offline-start-with-barcode,
barcode-start) remain accepted for compatibility.

options:
  -h, --help         show this help message and exit
  -V, --version      show program's version number and exit
  --port PORT        Serial port, e.g. COM3 or /dev/ttyACM0
  --baud BAUD        Baud rate (default 9600)
  --encrypt          Enable AES128-CBC encrypted communication
  --encrypt-key HEX  AES key: 32 hex digits (requires --encrypt)
  --encrypt-iv HEX   AES IV: 32 hex digits (requires --encrypt)
  --debug            Output communication debug logs
  --quiet            Only output warnings and errors

Extension commands are grouped under `extension` (for example `extension i2c-write ...`, `extension target-checksum ...`, `extension offline-start-with-barcode ...`); legacy top-level forms are still accepted. C++ CLI style is also supported: -info, -read -addr ... -s ..., -prj-ld -f ...; run `-help` for details. In subcommand mode, destructive operations require --yes.
)POWERWRITER_AT"},
    {"list", R"POWERWRITER_AT(usage: powerwriter_at_commander list [-h] [--powerwriter]

options:
  -h, --help     show this help message and exit
  --powerwriter  Only list detected PowerWriter devices
)POWERWRITER_AT"},
    {"doctor", R"POWERWRITER_AT(usage: powerwriter_at_commander doctor [-h]

options:
  -h, --help  show this help message and exit
)POWERWRITER_AT"},
    {"about", R"POWERWRITER_AT(usage: powerwriter_at_commander about [-h]

options:
  -h, --help  show this help message and exit
)POWERWRITER_AT"},
    {"guide", R"POWERWRITER_AT(usage: powerwriter_at_commander guide [-h]

options:
  -h, --help  show this help message and exit
)POWERWRITER_AT"},
    {"info", R"POWERWRITER_AT(usage: powerwriter_at_commander info [-h] [--port PORT] [--baud BAUD]
                                     [--encrypt] [--encrypt-key HEX]
                                     [--encrypt-iv HEX] [--debug] [--quiet]
                                     [--config]

options:
  -h, --help         show this help message and exit
  --port PORT        Serial port, e.g. COM3 or /dev/ttyACM0
  --baud BAUD        Baud rate (default 9600)
  --encrypt          Enable AES128-CBC encrypted communication
  --encrypt-key HEX  AES key: 32 hex digits (requires --encrypt)
  --encrypt-iv HEX   AES IV: 32 hex digits (requires --encrypt)
  --debug            Output communication debug logs
  --quiet            Only output warnings and errors
  --config           Also read the configuration
)POWERWRITER_AT"},
    {"config-get", R"POWERWRITER_AT(usage: powerwriter_at_commander config-get [-h] [--port PORT] [--baud BAUD]
                                           [--encrypt] [--encrypt-key HEX]
                                           [--encrypt-iv HEX] [--debug]
                                           [--quiet]

options:
  -h, --help         show this help message and exit
  --port PORT        Serial port, e.g. COM3 or /dev/ttyACM0
  --baud BAUD        Baud rate (default 9600)
  --encrypt          Enable AES128-CBC encrypted communication
  --encrypt-key HEX  AES key: 32 hex digits (requires --encrypt)
  --encrypt-iv HEX   AES IV: 32 hex digits (requires --encrypt)
  --debug            Output communication debug logs
  --quiet            Only output warnings and errors
)POWERWRITER_AT"},
    {"config-set", R"POWERWRITER_AT(usage: powerwriter_at_commander config-set [-h] [--port PORT] [--baud BAUD]
                                           [--encrypt] [--encrypt-key HEX]
                                           [--encrypt-iv HEX] [--debug]
                                           [--quiet]
                                           [--erase-type {chip,none,sector}]
                                           [--vext {1.8,3.3,5.0,external}]
                                           [--clock {1,10,2,20,5}]
                                           [--buzzer {0,1,off,on}]
                                           [--ob-update {0,1,2,3}]
                                           [--auto {0,1,off,on}]
                                           [--in-debounce IN_DEBOUNCE]
                                           [--out-debounce OUT_DEBOUNCE]
                                           [--disable-power-ap {0,1,off,on}]
                                           [--run-ap {0,1,off,on}]
                                           [--power-on-debounce POWER_ON_DEBOUNCE]
                                           [--power-off-debounce POWER_OFF_DEBOUNCE]
                                           [--reset-pin {0,1,2,3,4,5,6,7}]

options:
  -h, --help            show this help message and exit
  --port PORT           Serial port, e.g. COM3 or /dev/ttyACM0
  --baud BAUD           Baud rate (default 9600)
  --encrypt             Enable AES128-CBC encrypted communication
  --encrypt-key HEX     AES key: 32 hex digits (requires --encrypt)
  --encrypt-iv HEX      AES IV: 32 hex digits (requires --encrypt)
  --debug               Output communication debug logs
  --quiet               Only output warnings and errors
  --erase-type {chip,none,sector}
                        Erase mode
  --vext {1.8,3.3,5.0,external}
                        Output VEXT
  --clock {1,10,2,20,5}
                        Target clock
  --buzzer {0,1,off,on}
                        Buzzer
  --ob-update {0,1,2,3}
                        OptionByte update mode
  --auto {0,1,off,on}   Target auto-detect
  --in-debounce IN_DEBOUNCE
                        Insert debounce (ms)
  --out-debounce OUT_DEBOUNCE
                        Remove debounce (ms)
  --disable-power-ap {0,1,off,on}
                        Power off after programming
  --run-ap {0,1,off,on}
                        Run after programming
  --power-on-debounce POWER_ON_DEBOUNCE
                        Power-on debounce (ms)
  --power-off-debounce POWER_OFF_DEBOUNCE
                        Power-off debounce (ms)
  --reset-pin {0,1,2,3,4,5,6,7}
                        Reset pin control mode (0-7, same as online reset)
)POWERWRITER_AT"},
    {"set-baud", R"POWERWRITER_AT(usage: powerwriter_at_commander set-baud [-h] [--port PORT] [--baud BAUD]
                                         [--encrypt] [--encrypt-key HEX]
                                         [--encrypt-iv HEX] [--debug] [--quiet]
                                         baudrate

positional arguments:
  baudrate           New AT baud rate, e.g. 115200

options:
  -h, --help         show this help message and exit
  --port PORT        Serial port, e.g. COM3 or /dev/ttyACM0
  --baud BAUD        Baud rate (default 9600)
  --encrypt          Enable AES128-CBC encrypted communication
  --encrypt-key HEX  AES key: 32 hex digits (requires --encrypt)
  --encrypt-iv HEX   AES IV: 32 hex digits (requires --encrypt)
  --debug            Output communication debug logs
  --quiet            Only output warnings and errors
)POWERWRITER_AT"},
    {"connect", R"POWERWRITER_AT(usage: powerwriter_at_commander connect [-h] [--port PORT] [--baud BAUD]
                                        [--encrypt] [--encrypt-key HEX]
                                        [--encrypt-iv HEX] [--debug] [--quiet]

options:
  -h, --help         show this help message and exit
  --port PORT        Serial port, e.g. COM3 or /dev/ttyACM0
  --baud BAUD        Baud rate (default 9600)
  --encrypt          Enable AES128-CBC encrypted communication
  --encrypt-key HEX  AES key: 32 hex digits (requires --encrypt)
  --encrypt-iv HEX   AES IV: 32 hex digits (requires --encrypt)
  --debug            Output communication debug logs
  --quiet            Only output warnings and errors
)POWERWRITER_AT"},
    {"status", R"POWERWRITER_AT(usage: powerwriter_at_commander status [-h] [--port PORT] [--baud BAUD]
                                       [--encrypt] [--encrypt-key HEX]
                                       [--encrypt-iv HEX] [--debug] [--quiet]

options:
  -h, --help         show this help message and exit
  --port PORT        Serial port, e.g. COM3 or /dev/ttyACM0
  --baud BAUD        Baud rate (default 9600)
  --encrypt          Enable AES128-CBC encrypted communication
  --encrypt-key HEX  AES key: 32 hex digits (requires --encrypt)
  --encrypt-iv HEX   AES IV: 32 hex digits (requires --encrypt)
  --debug            Output communication debug logs
  --quiet            Only output warnings and errors
)POWERWRITER_AT"},
    {"id", R"POWERWRITER_AT(usage: powerwriter_at_commander id [-h] [--port PORT] [--baud BAUD] [--encrypt]
                                   [--encrypt-key HEX] [--encrypt-iv HEX]
                                   [--debug] [--quiet]

options:
  -h, --help         show this help message and exit
  --port PORT        Serial port, e.g. COM3 or /dev/ttyACM0
  --baud BAUD        Baud rate (default 9600)
  --encrypt          Enable AES128-CBC encrypted communication
  --encrypt-key HEX  AES key: 32 hex digits (requires --encrypt)
  --encrypt-iv HEX   AES IV: 32 hex digits (requires --encrypt)
  --debug            Output communication debug logs
  --quiet            Only output warnings and errors
)POWERWRITER_AT"},
    {"read", R"POWERWRITER_AT(usage: powerwriter_at_commander read [-h] [--port PORT] [--baud BAUD]
                                     [--encrypt] [--encrypt-key HEX]
                                     [--encrypt-iv HEX] [--debug] [--quiet]
                                     [-o OUTPUT]
                                     address size

positional arguments:
  address               Start address, supports 0x prefix
  size                  Read length

options:
  -h, --help            show this help message and exit
  --port PORT           Serial port, e.g. COM3 or /dev/ttyACM0
  --baud BAUD           Baud rate (default 9600)
  --encrypt             Enable AES128-CBC encrypted communication
  --encrypt-key HEX     AES key: 32 hex digits (requires --encrypt)
  --encrypt-iv HEX      AES IV: 32 hex digits (requires --encrypt)
  --debug               Output communication debug logs
  --quiet               Only output warnings and errors
  -o OUTPUT, --output OUTPUT
                        Save to file (default: print hex)
)POWERWRITER_AT"},
    {"write", R"POWERWRITER_AT(usage: powerwriter_at_commander write [-h] [--port PORT] [--baud BAUD]
                                      [--encrypt] [--encrypt-key HEX]
                                      [--encrypt-iv HEX] [--debug] [--quiet]
                                      [--verify] [--no-prepare] [-y]
                                      address file

positional arguments:
  address            Start address
  file               Binary file to write

options:
  -h, --help         show this help message and exit
  --port PORT        Serial port, e.g. COM3 or /dev/ttyACM0
  --baud BAUD        Baud rate (default 9600)
  --encrypt          Enable AES128-CBC encrypted communication
  --encrypt-key HEX  AES key: 32 hex digits (requires --encrypt)
  --encrypt-iv HEX   AES IV: 32 hex digits (requires --encrypt)
  --debug            Output communication debug logs
  --quiet            Only output warnings and errors
  --verify           Verify after writing
  --no-prepare       Do not send the write prepare command
  -y, --yes          Skip confirmation
)POWERWRITER_AT"},
    {"i2c-write", R"POWERWRITER_AT(usage: powerwriter_at_commander i2c-write [-h] [--port PORT] [--baud BAUD]
                                          [--encrypt] [--encrypt-key HEX]
                                          [--encrypt-iv HEX] [--debug] [--quiet]
                                          --slave ADDRESS
                                          [--access-address ADDRESS]
                                          [--access-address-length N]
                                          [--ten-bit] [--data HEX | -f FILE]
                                          [--length N] [--clock KHZ]
                                          [--timeout MS] [--index N]

Write data to an I2C slave through the I2C pass-through extension command.
Without --data or --data-file, only the access-address prefix or address probe is sent.

Extension command for specific chips only. I2C pass-through is available only on PowerWriter devices with specific custom firmware for specific custom chips; confirm support with technical support before use. It is not guaranteed on all devices.

options:
  -h, --help            show this help message and exit
  --port PORT           Serial port, e.g. COM3 or /dev/ttyACM0
  --baud BAUD           Baud rate (default 9600)
  --encrypt             Enable AES128-CBC encrypted communication
  --encrypt-key HEX     AES key: 32 hex digits (requires --encrypt)
  --encrypt-iv HEX      AES IV: 32 hex digits (requires --encrypt)
  --debug               Output communication debug logs
  --quiet               Only output warnings and errors
  --slave ADDRESS       I2C slave address (7-bit 0x00..0x7F, or 10-bit
                        0x000..0x3FF with --ten-bit)
  --access-address ADDRESS, --register ADDRESS
                        I2C access address prefix (register, command, or memory
                        address; default 0)
  --access-address-length N, --register-length N
                        I2C access address length in bytes, 0..4 (default 1)
  --ten-bit             Use a 10-bit slave address
  --data HEX            Write data as hexadecimal text, e.g. "01 02 0A"
  -f FILE, --data-file FILE
                        Binary file containing the write data
  --length N            Number of input bytes to write (default: all input
                        bytes)
  --clock KHZ           I2C clock in kHz, 0..3400 (default 100; 0 = device
                        default)
  --timeout MS          I2C bus timeout in ms, 0..60000 (default 1000; 0 =
                        device default)
  --index N             Device-side auxiliary index 0..0xFFFFFFFF (default 0;
                        e.g. channel index for one-to-many programmers; passed
                        to PowerWriter only, never to the I2C slave)
)POWERWRITER_AT"},
    {"i2c-read", R"POWERWRITER_AT(usage: powerwriter_at_commander i2c-read [-h] [--port PORT] [--baud BAUD]
                                         [--encrypt] [--encrypt-key HEX]
                                         [--encrypt-iv HEX] [--debug] [--quiet]
                                         --slave ADDRESS
                                         [--access-address ADDRESS]
                                         [--access-address-length N] [--ten-bit]
                                         --length N [--no-repeated-start]
                                         [--clock KHZ] [--timeout MS]
                                         [--index N] [-o FILE]

Read data from an I2C slave through the I2C pass-through extension command.
The read phase uses Repeated START by default; --no-repeated-start uses STOP+START.

Extension command for specific chips only. I2C pass-through is available only on PowerWriter devices with specific custom firmware for specific custom chips; confirm support with technical support before use. It is not guaranteed on all devices.

options:
  -h, --help            show this help message and exit
  --port PORT           Serial port, e.g. COM3 or /dev/ttyACM0
  --baud BAUD           Baud rate (default 9600)
  --encrypt             Enable AES128-CBC encrypted communication
  --encrypt-key HEX     AES key: 32 hex digits (requires --encrypt)
  --encrypt-iv HEX      AES IV: 32 hex digits (requires --encrypt)
  --debug               Output communication debug logs
  --quiet               Only output warnings and errors
  --slave ADDRESS       I2C slave address (7-bit 0x00..0x7F, or 10-bit
                        0x000..0x3FF with --ten-bit)
  --access-address ADDRESS, --register ADDRESS
                        I2C access address prefix (register, command, or memory
                        address; default 0)
  --access-address-length N, --register-length N
                        I2C access address length in bytes, 0..4 (default 1)
  --ten-bit             Use a 10-bit slave address
  --length N            Number of bytes to read, 1..256
  --no-repeated-start   Use STOP+START instead of Repeated START
  --clock KHZ           I2C clock in kHz, 0..3400 (default 100; 0 = device
                        default)
  --timeout MS          I2C bus timeout in ms, 0..60000 (default 1000; 0 =
                        device default)
  --index N             Device-side auxiliary index 0..0xFFFFFFFF (default 0;
                        e.g. channel index for one-to-many programmers; passed
                        to PowerWriter only, never to the I2C slave)
  -o FILE, --output FILE
                        Save the read data to a file (default: print hex dump)
)POWERWRITER_AT"},
    {"target-checksum", R"POWERWRITER_AT(usage: powerwriter_at_commander target-checksum [-h] [--port PORT] [--baud BAUD]
                                                [--encrypt] [--encrypt-key HEX]
                                                [--encrypt-iv HEX] [--debug]
                                                [--quiet] [--timeout MS]
                                                [--index N]

Read the 4-byte checksum value from the target chip through the extension command.
The operation timeout defaults to 3000 ms and may be set up to 120000 ms.

Extension command for specific chips only. Target checksum reading is available only on PowerWriter devices with specific custom firmware for specific custom chips; confirm support with technical support before use. It is not guaranteed on all devices.

options:
  -h, --help         show this help message and exit
  --port PORT        Serial port, e.g. COM3 or /dev/ttyACM0
  --baud BAUD        Baud rate (default 9600)
  --encrypt          Enable AES128-CBC encrypted communication
  --encrypt-key HEX  AES key: 32 hex digits (requires --encrypt)
  --encrypt-iv HEX   AES IV: 32 hex digits (requires --encrypt)
  --debug            Output communication debug logs
  --quiet            Only output warnings and errors
  --timeout MS       Target checksum operation timeout in ms, 0..120000 (default
                     3000; 0 = device default)
  --index N          Device-side auxiliary index 0..0xFFFFFFFF (default 0; e.g.
                     channel index for one-to-many programmers; passed to
                     PowerWriter only, never to the target chip)
)POWERWRITER_AT"},
    {"power-on-reset", R"POWERWRITER_AT(usage: powerwriter_at_commander power-on-reset [-h] [--port PORT] [--baud BAUD]
                                               [--encrypt] [--encrypt-key HEX]
                                               [--encrypt-iv HEX] [--debug]
                                               [--quiet] [--timeout MS]
                                               [--index N]

Execute a board-level PowerOnReset action on the target through the extension command.
The operation timeout defaults to 3000 ms and may be set up to 120000 ms.

Extension command for specific chips only. Target action commands are available only on PowerWriter devices with specific custom firmware for specific custom chips; confirm support with technical support before use. It is not guaranteed on all devices.

options:
  -h, --help         show this help message and exit
  --port PORT        Serial port, e.g. COM3 or /dev/ttyACM0
  --baud BAUD        Baud rate (default 9600)
  --encrypt          Enable AES128-CBC encrypted communication
  --encrypt-key HEX  AES key: 32 hex digits (requires --encrypt)
  --encrypt-iv HEX   AES IV: 32 hex digits (requires --encrypt)
  --debug            Output communication debug logs
  --quiet            Only output warnings and errors
  --timeout MS       Device-side action timeout in ms, 0..120000 (default 3000;
                     0 = device default)
  --index N          Device-side auxiliary index 0..0xFFFFFFFF (default 0; e.g.
                     channel index for one-to-many programmers; passed to
                     PowerWriter only, never to the target chip)
)POWERWRITER_AT"},
    {"enter-test-mode", R"POWERWRITER_AT(usage: powerwriter_at_commander enter-test-mode [-h] [--port PORT] [--baud BAUD]
                                                [--encrypt] [--encrypt-key HEX]
                                                [--encrypt-iv HEX] [--debug]
                                                [--quiet] [--timeout MS]
                                                [--index N] [--mode N]

Enter the target test mode through the extension command.
The operation timeout defaults to 3000 ms and may be set up to 120000 ms.

Extension command for specific chips only. Target action commands are available only on PowerWriter devices with specific custom firmware for specific custom chips; confirm support with technical support before use. It is not guaranteed on all devices.

options:
  -h, --help         show this help message and exit
  --port PORT        Serial port, e.g. COM3 or /dev/ttyACM0
  --baud BAUD        Baud rate (default 9600)
  --encrypt          Enable AES128-CBC encrypted communication
  --encrypt-key HEX  AES key: 32 hex digits (requires --encrypt)
  --encrypt-iv HEX   AES IV: 32 hex digits (requires --encrypt)
  --debug            Output communication debug logs
  --quiet            Only output warnings and errors
  --timeout MS       Device-side action timeout in ms, 0..120000 (default 3000;
                     0 = device default)
  --index N          Device-side auxiliary index 0..0xFFFFFFFF (default 0;
                     passed to PowerWriter only, never to the target chip)
  --mode N           Device-defined test mode selector 0..0xFFFFFFFF (default 0
                     = firmware default test mode)
)POWERWRITER_AT"},
    {"bus-recover", R"POWERWRITER_AT(usage: powerwriter_at_commander bus-recover [-h] [--port PORT] [--baud BAUD]
                                            [--encrypt] [--encrypt-key HEX]
                                            [--encrypt-iv HEX] [--debug]
                                            [--quiet] [--timeout MS] [--index N]
                                            [--bus N] [--scl-pulses N]

Recover the target bus (default I2C) through the extension command.
The operation timeout defaults to 3000 ms and may be set up to 120000 ms.

Extension command for specific chips only. Target action commands are available only on PowerWriter devices with specific custom firmware for specific custom chips; confirm support with technical support before use. It is not guaranteed on all devices.

options:
  -h, --help         show this help message and exit
  --port PORT        Serial port, e.g. COM3 or /dev/ttyACM0
  --baud BAUD        Baud rate (default 9600)
  --encrypt          Enable AES128-CBC encrypted communication
  --encrypt-key HEX  AES key: 32 hex digits (requires --encrypt)
  --encrypt-iv HEX   AES IV: 32 hex digits (requires --encrypt)
  --debug            Output communication debug logs
  --quiet            Only output warnings and errors
  --timeout MS       Device-side action timeout in ms, 0..120000 (default 3000;
                     0 = device default)
  --index N          Device-side auxiliary index 0..0xFFFFFFFF (default 0;
                     passed to PowerWriter only, never to the target chip)
  --bus N            Device-defined bus selector 0..0xFFFFFFFF (default 0 = I2C)
  --scl-pulses N     SCL pulse count 0..255 (default 9; 0 = device default)
)POWERWRITER_AT"},
    {"write-prepare", R"POWERWRITER_AT(usage: powerwriter_at_commander write-prepare [-h] [--port PORT] [--baud BAUD]
                                              [--encrypt] [--encrypt-key HEX]
                                              [--encrypt-iv HEX] [--debug]
                                              [--quiet]
                                              total

positional arguments:
  total              Total number of bytes planned to write

options:
  -h, --help         show this help message and exit
  --port PORT        Serial port, e.g. COM3 or /dev/ttyACM0
  --baud BAUD        Baud rate (default 9600)
  --encrypt          Enable AES128-CBC encrypted communication
  --encrypt-key HEX  AES key: 32 hex digits (requires --encrypt)
  --encrypt-iv HEX   AES IV: 32 hex digits (requires --encrypt)
  --debug            Output communication debug logs
  --quiet            Only output warnings and errors
)POWERWRITER_AT"},
    {"erase", R"POWERWRITER_AT(usage: powerwriter_at_commander erase [-h] [--port PORT] [--baud BAUD]
                                      [--encrypt] [--encrypt-key HEX]
                                      [--encrypt-iv HEX] [--debug] [--quiet]
                                      [--timeout TIMEOUT] [-y]

options:
  -h, --help         show this help message and exit
  --port PORT        Serial port, e.g. COM3 or /dev/ttyACM0
  --baud BAUD        Baud rate (default 9600)
  --encrypt          Enable AES128-CBC encrypted communication
  --encrypt-key HEX  AES key: 32 hex digits (requires --encrypt)
  --encrypt-iv HEX   AES IV: 32 hex digits (requires --encrypt)
  --debug            Output communication debug logs
  --quiet            Only output warnings and errors
  --timeout TIMEOUT  Timeout (ms)
  -y, --yes
)POWERWRITER_AT"},
    {"erase-sector", R"POWERWRITER_AT(usage: powerwriter_at_commander erase-sector [-h] [--port PORT] [--baud BAUD]
                                             [--encrypt] [--encrypt-key HEX]
                                             [--encrypt-iv HEX] [--debug]
                                             [--quiet] [--timeout TIMEOUT] [-y]
                                             address size

positional arguments:
  address
  size

options:
  -h, --help         show this help message and exit
  --port PORT        Serial port, e.g. COM3 or /dev/ttyACM0
  --baud BAUD        Baud rate (default 9600)
  --encrypt          Enable AES128-CBC encrypted communication
  --encrypt-key HEX  AES key: 32 hex digits (requires --encrypt)
  --encrypt-iv HEX   AES IV: 32 hex digits (requires --encrypt)
  --debug            Output communication debug logs
  --quiet            Only output warnings and errors
  --timeout TIMEOUT
  -y, --yes
)POWERWRITER_AT"},
    {"ob-read", R"POWERWRITER_AT(usage: powerwriter_at_commander ob-read [-h] [--port PORT] [--baud BAUD]
                                        [--encrypt] [--encrypt-key HEX]
                                        [--encrypt-iv HEX] [--debug] [--quiet]
                                        [-o OUTPUT]

options:
  -h, --help            show this help message and exit
  --port PORT           Serial port, e.g. COM3 or /dev/ttyACM0
  --baud BAUD           Baud rate (default 9600)
  --encrypt             Enable AES128-CBC encrypted communication
  --encrypt-key HEX     AES key: 32 hex digits (requires --encrypt)
  --encrypt-iv HEX      AES IV: 32 hex digits (requires --encrypt)
  --debug               Output communication debug logs
  --quiet               Only output warnings and errors
  -o OUTPUT, --output OUTPUT
                        Save to file
)POWERWRITER_AT"},
    {"ob-write-vendor", R"POWERWRITER_AT(usage: powerwriter_at_commander ob-write-vendor [-h] [--port PORT] [--baud BAUD]
                                                [--encrypt] [--encrypt-key HEX]
                                                [--encrypt-iv HEX] [--debug]
                                                [--quiet] [--timeout TIMEOUT]
                                                [-y]

options:
  -h, --help         show this help message and exit
  --port PORT        Serial port, e.g. COM3 or /dev/ttyACM0
  --baud BAUD        Baud rate (default 9600)
  --encrypt          Enable AES128-CBC encrypted communication
  --encrypt-key HEX  AES key: 32 hex digits (requires --encrypt)
  --encrypt-iv HEX   AES IV: 32 hex digits (requires --encrypt)
  --debug            Output communication debug logs
  --quiet            Only output warnings and errors
  --timeout TIMEOUT
  -y, --yes
)POWERWRITER_AT"},
    {"ob-write-user", R"POWERWRITER_AT(usage: powerwriter_at_commander ob-write-user [-h] [--port PORT] [--baud BAUD]
                                              [--encrypt] [--encrypt-key HEX]
                                              [--encrypt-iv HEX] [--debug]
                                              [--quiet] [--timeout TIMEOUT] [-y]

options:
  -h, --help         show this help message and exit
  --port PORT        Serial port, e.g. COM3 or /dev/ttyACM0
  --baud BAUD        Baud rate (default 9600)
  --encrypt          Enable AES128-CBC encrypted communication
  --encrypt-key HEX  AES key: 32 hex digits (requires --encrypt)
  --encrypt-iv HEX   AES IV: 32 hex digits (requires --encrypt)
  --debug            Output communication debug logs
  --quiet            Only output warnings and errors
  --timeout TIMEOUT
  -y, --yes
)POWERWRITER_AT"},
    {"reset", R"POWERWRITER_AT(usage: powerwriter_at_commander reset [-h] [--port PORT] [--baud BAUD]
                                      [--encrypt] [--encrypt-key HEX]
                                      [--encrypt-iv HEX] [--debug] [--quiet]
                                      [--type TYPE]

options:
  -h, --help         show this help message and exit
  --port PORT        Serial port, e.g. COM3 or /dev/ttyACM0
  --baud BAUD        Baud rate (default 9600)
  --encrypt          Enable AES128-CBC encrypted communication
  --encrypt-key HEX  AES key: 32 hex digits (requires --encrypt)
  --encrypt-iv HEX   AES IV: 32 hex digits (requires --encrypt)
  --debug            Output communication debug logs
  --quiet            Only output warnings and errors
  --type TYPE        Reset type name or value (default hw-core-reset)
)POWERWRITER_AT"},
    {"project-info", R"POWERWRITER_AT(usage: powerwriter_at_commander project-info [-h] [--port PORT] [--baud BAUD]
                                             [--encrypt] [--encrypt-key HEX]
                                             [--encrypt-iv HEX] [--debug]
                                             [--quiet]

options:
  -h, --help         show this help message and exit
  --port PORT        Serial port, e.g. COM3 or /dev/ttyACM0
  --baud BAUD        Baud rate (default 9600)
  --encrypt          Enable AES128-CBC encrypted communication
  --encrypt-key HEX  AES key: 32 hex digits (requires --encrypt)
  --encrypt-iv HEX   AES IV: 32 hex digits (requires --encrypt)
  --debug            Output communication debug logs
  --quiet            Only output warnings and errors
)POWERWRITER_AT"},
    {"project-load", R"POWERWRITER_AT(usage: powerwriter_at_commander project-load [-h] [--port PORT] [--baud BAUD]
                                             [--encrypt] [--encrypt-key HEX]
                                             [--encrypt-iv HEX] [--debug]
                                             [--quiet] [--name NAME]
                                             [--password PASSWORD]
                                             [--name-encoding {auto,gbk,utf-8}]
                                             [-y]
                                             file

positional arguments:
  file                  Project file (.pkg)

options:
  -h, --help            show this help message and exit
  --port PORT           Serial port, e.g. COM3 or /dev/ttyACM0
  --baud BAUD           Baud rate (default 9600)
  --encrypt             Enable AES128-CBC encrypted communication
  --encrypt-key HEX     AES key: 32 hex digits (requires --encrypt)
  --encrypt-iv HEX      AES IV: 32 hex digits (requires --encrypt)
  --debug               Output communication debug logs
  --quiet               Only output warnings and errors
  --name NAME           Project name in the writer (defaults to the file name)
  --password PASSWORD   Project password
  --name-encoding {auto,gbk,utf-8}
  -y, --yes
)POWERWRITER_AT"},
    {"project-disable", R"POWERWRITER_AT(usage: powerwriter_at_commander project-disable [-h] [--port PORT] [--baud BAUD]
                                                [--encrypt] [--encrypt-key HEX]
                                                [--encrypt-iv HEX] [--debug]
                                                [--quiet] [-y]

options:
  -h, --help         show this help message and exit
  --port PORT        Serial port, e.g. COM3 or /dev/ttyACM0
  --baud BAUD        Baud rate (default 9600)
  --encrypt          Enable AES128-CBC encrypted communication
  --encrypt-key HEX  AES key: 32 hex digits (requires --encrypt)
  --encrypt-iv HEX   AES IV: 32 hex digits (requires --encrypt)
  --debug            Output communication debug logs
  --quiet            Only output warnings and errors
  -y, --yes
)POWERWRITER_AT"},
    {"offline-start", R"POWERWRITER_AT(usage: powerwriter_at_commander offline-start [-h] [--port PORT] [--baud BAUD]
                                              [--encrypt] [--encrypt-key HEX]
                                              [--encrypt-iv HEX] [--debug]
                                              [--quiet] [-y]

options:
  -h, --help         show this help message and exit
  --port PORT        Serial port, e.g. COM3 or /dev/ttyACM0
  --baud BAUD        Baud rate (default 9600)
  --encrypt          Enable AES128-CBC encrypted communication
  --encrypt-key HEX  AES key: 32 hex digits (requires --encrypt)
  --encrypt-iv HEX   AES IV: 32 hex digits (requires --encrypt)
  --debug            Output communication debug logs
  --quiet            Only output warnings and errors
  -y, --yes
)POWERWRITER_AT"},
    {"offline-start-with-barcode", R"POWERWRITER_AT(usage: powerwriter_at_commander offline-start-with-barcode [-h] [--port PORT]
                                                           [--baud BAUD]
                                                           [--encrypt]
                                                           [--encrypt-key HEX]
                                                           [--encrypt-iv HEX]
                                                           [--debug] [--quiet]
                                                           (--code CODE | --image FILE)
                                                           [--type TYPE]
                                                           [--program MODE]
                                                           --address ADDR
                                                           [--align]
                                                           [--align-to BYTES]
                                                           [--padding BYTE] [-y]

options:
  -h, --help         show this help message and exit
  --port PORT        Serial port, e.g. COM3 or /dev/ttyACM0
  --baud BAUD        Baud rate (default 9600)
  --encrypt          Enable AES128-CBC encrypted communication
  --encrypt-key HEX  AES key: 32 hex digits (requires --encrypt)
  --encrypt-iv HEX   AES IV: 32 hex digits (requires --encrypt)
  --debug            Output communication debug logs
  --quiet            Only output warnings and errors
  --code CODE        Barcode text value
  --image FILE       Decode the value from a QR/barcode image (Python edition
                     only)
  --type TYPE        Barcode type: bcd8421-compressed-big, bcd8421-compressed-
                     little, bcd8421-uncompressed-big, bcd8421-uncompressed-
                     little, decimal-big, decimal-little, four-char-big,
                     hexadecimal-big, hexadecimal-little, string-big, string-
                     little (or numeric 0-10)
  --program MODE     program-only (0) = write barcode only; with-offline (1) =
                     offline programming, writing the barcode during the process
                     (default: with-offline; numeric 0/1 also accepted)
  --address ADDR     Barcode write address (required; example 0x08001000).
                     Verify the target memory map first; never use 0x08000000
                     (interrupt vector table) or the firmware will be corrupted
  --align            Enable barcode data alignment
  --align-to BYTES   Align to this many bytes (default 4)
  --padding BYTE     Alignment padding byte (default 0xFF)
  -y, --yes
)POWERWRITER_AT"},
    {"offline-status", R"POWERWRITER_AT(usage: powerwriter_at_commander offline-status [-h] [--port PORT] [--baud BAUD]
                                               [--encrypt] [--encrypt-key HEX]
                                               [--encrypt-iv HEX] [--debug]
                                               [--quiet]

options:
  -h, --help         show this help message and exit
  --port PORT        Serial port, e.g. COM3 or /dev/ttyACM0
  --baud BAUD        Baud rate (default 9600)
  --encrypt          Enable AES128-CBC encrypted communication
  --encrypt-key HEX  AES key: 32 hex digits (requires --encrypt)
  --encrypt-iv HEX   AES IV: 32 hex digits (requires --encrypt)
  --debug            Output communication debug logs
  --quiet            Only output warnings and errors
)POWERWRITER_AT"},
    {"project-switch", R"POWERWRITER_AT(usage: powerwriter_at_commander project-switch [-h] [--port PORT] [--baud BAUD]
                                               [--encrypt] [--encrypt-key HEX]
                                               [--encrypt-iv HEX] [--debug]
                                               [--quiet] [--password PASSWORD]
                                               [--reload]
                                               [--name-encoding {auto,gbk,utf-8}]
                                               name

positional arguments:
  name                  Project name

options:
  -h, --help            show this help message and exit
  --port PORT           Serial port, e.g. COM3 or /dev/ttyACM0
  --baud BAUD           Baud rate (default 9600)
  --encrypt             Enable AES128-CBC encrypted communication
  --encrypt-key HEX     AES key: 32 hex digits (requires --encrypt)
  --encrypt-iv HEX      AES IV: 32 hex digits (requires --encrypt)
  --debug               Output communication debug logs
  --quiet               Only output warnings and errors
  --password PASSWORD
  --reload              Reload project progress
  --name-encoding {auto,gbk,utf-8}
)POWERWRITER_AT"},
    {"broadcast", R"POWERWRITER_AT(usage: powerwriter_at_commander broadcast [-h] [--port PORT] [--baud BAUD]
                                          [--encrypt] [--encrypt-key HEX]
                                          [--encrypt-iv HEX] [--debug] [--quiet]
                                          [--hex] [--dir {cdc2uart,uart2cdc}]
                                          [--keep-frame] [--wait-rsp]
                                          [--timeout TIMEOUT]
                                          data

positional arguments:
  data                  Text or hexadecimal data

options:
  -h, --help            show this help message and exit
  --port PORT           Serial port, e.g. COM3 or /dev/ttyACM0
  --baud BAUD           Baud rate (default 9600)
  --encrypt             Enable AES128-CBC encrypted communication
  --encrypt-key HEX     AES key: 32 hex digits (requires --encrypt)
  --encrypt-iv HEX      AES IV: 32 hex digits (requires --encrypt)
  --debug               Output communication debug logs
  --quiet               Only output warnings and errors
  --hex                 Parse data as hexadecimal
  --dir {cdc2uart,uart2cdc}
  --keep-frame          Forward the complete AT frame
  --wait-rsp            Wait for the device response
  --timeout TIMEOUT     Response wait timeout (ms)
)POWERWRITER_AT"},
    {"factory-sram", R"POWERWRITER_AT(usage: powerwriter_at_commander factory-sram [-h] [--port PORT] [--baud BAUD]
                                             [--encrypt] [--encrypt-key HEX]
                                             [--encrypt-iv HEX] [--debug]
                                             [--quiet] [--timeout TIMEOUT]

options:
  -h, --help         show this help message and exit
  --port PORT        Serial port, e.g. COM3 or /dev/ttyACM0
  --baud BAUD        Baud rate (default 9600)
  --encrypt          Enable AES128-CBC encrypted communication
  --encrypt-key HEX  AES key: 32 hex digits (requires --encrypt)
  --encrypt-iv HEX   AES IV: 32 hex digits (requires --encrypt)
  --debug            Output communication debug logs
  --quiet            Only output warnings and errors
  --timeout TIMEOUT
)POWERWRITER_AT"},
    {"factory-flash", R"POWERWRITER_AT(usage: powerwriter_at_commander factory-flash [-h] [--port PORT] [--baud BAUD]
                                              [--encrypt] [--encrypt-key HEX]
                                              [--encrypt-iv HEX] [--debug]
                                              [--quiet] [--timeout TIMEOUT]

options:
  -h, --help         show this help message and exit
  --port PORT        Serial port, e.g. COM3 or /dev/ttyACM0
  --baud BAUD        Baud rate (default 9600)
  --encrypt          Enable AES128-CBC encrypted communication
  --encrypt-key HEX  AES key: 32 hex digits (requires --encrypt)
  --encrypt-iv HEX   AES IV: 32 hex digits (requires --encrypt)
  --debug            Output communication debug logs
  --quiet            Only output warnings and errors
  --timeout TIMEOUT
)POWERWRITER_AT"},
    {"benchmark", R"POWERWRITER_AT(usage: powerwriter_at_commander benchmark [-h] [--port PORT] [--baud BAUD]
                                          [--encrypt] [--encrypt-key HEX]
                                          [--encrypt-iv HEX] [--debug] [--quiet]
                                          [--destructive] [-y]
                                          [--project PROJECT]
                                          [--project-name PROJECT_NAME]

options:
  -h, --help            show this help message and exit
  --port PORT           Serial port, e.g. COM3 or /dev/ttyACM0
  --baud BAUD           Baud rate (default 9600)
  --encrypt             Enable AES128-CBC encrypted communication
  --encrypt-key HEX     AES key: 32 hex digits (requires --encrypt)
  --encrypt-iv HEX      AES IV: 32 hex digits (requires --encrypt)
  --debug               Output communication debug logs
  --quiet               Only output warnings and errors
  --destructive         Run the full workflow: erase/write/OptionByte/offline
                        project
  -y, --yes             Skip confirmation
  --project PROJECT     Offline project file
  --project-name PROJECT_NAME
                        Project name to load into the writer
)POWERWRITER_AT"},
    {"barcode-start", R"POWERWRITER_AT(usage: powerwriter_at_commander offline-start-with-barcode [-h] [--port PORT]
                                                           [--baud BAUD]
                                                           [--encrypt]
                                                           [--encrypt-key HEX]
                                                           [--encrypt-iv HEX]
                                                           [--debug] [--quiet]
                                                           (--code CODE | --image FILE)
                                                           [--type TYPE]
                                                           [--program MODE]
                                                           --address ADDR
                                                           [--align]
                                                           [--align-to BYTES]
                                                           [--padding BYTE] [-y]

options:
  -h, --help         show this help message and exit
  --port PORT        Serial port, e.g. COM3 or /dev/ttyACM0
  --baud BAUD        Baud rate (default 9600)
  --encrypt          Enable AES128-CBC encrypted communication
  --encrypt-key HEX  AES key: 32 hex digits (requires --encrypt)
  --encrypt-iv HEX   AES IV: 32 hex digits (requires --encrypt)
  --debug            Output communication debug logs
  --quiet            Only output warnings and errors
  --code CODE        Barcode text value
  --image FILE       Decode the value from a QR/barcode image (Python edition
                     only)
  --type TYPE        Barcode type: bcd8421-compressed-big, bcd8421-compressed-
                     little, bcd8421-uncompressed-big, bcd8421-uncompressed-
                     little, decimal-big, decimal-little, four-char-big,
                     hexadecimal-big, hexadecimal-little, string-big, string-
                     little (or numeric 0-10)
  --program MODE     program-only (0) = write barcode only; with-offline (1) =
                     offline programming, writing the barcode during the process
                     (default: with-offline; numeric 0/1 also accepted)
  --address ADDR     Barcode write address (required; example 0x08001000).
                     Verify the target memory map first; never use 0x08000000
                     (interrupt vector table) or the firmware will be corrupted
  --align            Enable barcode data alignment
  --align-to BYTES   Align to this many bytes (default 4)
  --padding BYTE     Alignment padding byte (default 0xFF)
  -y, --yes
)POWERWRITER_AT"},
    {"extension", R"POWERWRITER_AT(usage: powerwriter_at_commander extension [-h] <extension-command> ...

Extension commands (chip-specific / custom firmware support):
  i2c-write                   Write data to an I2C slave (extension command)
  i2c-read                    Read data from an I2C slave (extension command)
  target-checksum             Read the target checksum (extension command)
  power-on-reset              Execute a board-level PowerOnReset action (extension command)
  enter-test-mode             Enter the target test mode (extension command)
  bus-recover                 Recover the target bus (extension command)
  offline-start-with-barcode  Start offline programming with a barcode value or QR/barcode image
  barcode-start               Alias of offline-start-with-barcode

Run `powerwriter_at_commander extension <extension-command> --help` for
command-specific options. Legacy top-level command forms remain accepted for
compatibility, and the C++ style flat flags (-i2c-write, -i2c-read,
-target-checksum, -barcode-start) also remain supported.

I2C pass-through warning:
Extension command for specific chips only. I2C pass-through is available only on PowerWriter devices with specific custom firmware for specific custom chips; confirm support with technical support before use. It is not guaranteed on all devices.

Target checksum warning:
Extension command for specific chips only. Target checksum reading is available only on PowerWriter devices with specific custom firmware for specific custom chips; confirm support with technical support before use. It is not guaranteed on all devices.

Target action warning:
Extension command for specific chips only. Target action commands are available only on PowerWriter devices with specific custom firmware for specific custom chips; confirm support with technical support before use. It is not guaranteed on all devices.
)POWERWRITER_AT"},
};
static const char g_powerwriter_cpp_help[] = R"POWERWRITER_AT(PowerWriter AT Commander (C++ CLI compatible flags)
===================================================
Usage:
  powerwriter_at_commander [--port COMx] [--baud 9600] [-command [args]]
  Add --encrypt --encrypt-key HEX --encrypt-iv HEX for encrypted devices.

Commands:
  -info                Read writer information
  -cfg                 Read writer configuration
  -setcfg -f FILE      Write configuration from a JSON file
  -setbaud -b BAUD     Set the AT baud rate
  -connect             Connect to the target chip
  -status              Query target status (poll for up to 5 seconds)
  -cid                 Read the target chip ID
  -read -addr ADDR -s SIZE
                       Read target memory
  -erase -t MS         Full-chip erase
  -erase -t MS -addr ADDR -s SIZE
                       Sector erase
  -write -addr ADDR -f FILE
                       Write target memory (only .bin is supported currently)
  -read-ob             Read the target OptionByte
  -write-vob -t MS     Write the vendor default OptionByte
  -write-uob -t MS     Write the user OptionByte
  -reset -type TYPE    Reset the target
  -prj-info            Query offline project
  -prj-ld -f FILE [-pwd PWD]
                       Load offline project
  -prj-sw -mode 0|1 -f FILE [-pwd PWD]
                       Switch offline project (1=reload)
  -prj-dis             Disable offline project
  -start               Start offline programming
  -offline-status      Query offline programming status once
  -factory-sram-fw -t MS
  -factory-flash-fw -t MS
  -bcst -data TEXT | -f FILE -dir usbtouart|uarttousb [-kf true|false] [-wtrsp true|false] [-t MS]
  -sleep -t MS         Host wait
  -scan                Scan for PowerWriter devices

Extension commands (chip-specific / custom firmware support):
  Grouped subcommand form (preferred):
    extension i2c-write ...             Write to an I2C slave
    extension i2c-read ...              Read from an I2C slave
    extension target-checksum ...       Read the target chip 4-byte checksum value
    extension power-on-reset ...        Execute a board-level PowerOnReset action
    extension enter-test-mode ...       Enter the target test mode
    extension bus-recover ...           Recover the target bus (default I2C)
    extension offline-start-with-barcode ... (alias: barcode-start)
                                        Start offline programming with a barcode
  Legacy flat flags (still accepted for compatibility):
    -i2c-write -slave ADDR [-access-address ADDR] [-access-address-length N] [-tenbit]
               [-data HEX | -f FILE] [-len N] [-clock KHZ] [-t MS] [-index N]
    -i2c-read -slave ADDR -s LENGTH [-access-address ADDR] [-access-address-length N] [-tenbit]
              [-no-rs] [-clock KHZ] [-t MS] [-index N] [-o FILE]
    -target-checksum [-t MS] [-index N]
    -barcode-start -code CODE | -image FILE -addr ADDR [-barcode-type TYPE] [-program MODE]
                   [-align] [-align-to N] [-padding N]

Arguments:
  -f FILE   file                  -pwd PWD  project password
  -b BAUD   baud rate             -type N   reset type
  -addr N   address               -s N      length
  -t MS     timeout               -data S   broadcast text
  -dir S    broadcast direction   -kf B     forward full AT frame
  -wtrsp B  wait for response     -mode N   0=continue, 1=reload
  -fw-num N (ignored; only .bin firmware is supported)

I2C extension arguments (-i2c-write / -i2c-read):
  -slave ADDR   I2C slave address (7-bit 0x00..0x7F; 10-bit 0x000..0x3FF with -tenbit)
  -access-address ADDR
                I2C access address prefix (register, command, or memory address; default 0)
                Legacy alias: -register ADDR
  -access-address-length N
                I2C access address length in bytes, 0..4 (default 1)
                Legacy alias: -reglen N
  -len N        Number of input bytes to write (default: all input bytes)
  -clock KHZ    I2C SCL clock in kHz, 0..3400 (default 100; 0 = device default)
  -t MS         I2C bus timeout in ms, 0..60000 (default 1000; 0 = device default)
  -tenbit       Use a 10-bit I2C slave address
  -no-rs        Use STOP+START instead of Repeated START for the read phase
  -index N      Device-side auxiliary index 0..0xFFFFFFFF (default 0);
                passed to PowerWriter only, not to the I2C slave
  -o FILE       Save the read data to a file (default: print hex dump)

I2C extension warning:
Extension command for specific chips only. I2C pass-through is available only on PowerWriter devices with specific custom firmware for specific custom chips; confirm support with technical support before use. It is not guaranteed on all devices.

Target checksum extension arguments (-target-checksum):
  -t MS         Device-side operation timeout in ms, 0..120000 (default 3000; 0 = device default)
  -index N      Device-side auxiliary index 0..0xFFFFFFFF (default 0);
                passed to PowerWriter only, not to the target chip

Target checksum extension warning:
Extension command for specific chips only. Target checksum reading is available only on PowerWriter devices with specific custom firmware for specific custom chips; confirm support with technical support before use. It is not guaranteed on all devices.

Target action extension arguments (power-on-reset / enter-test-mode / bus-recover):
  --timeout MS  Device-side action timeout in ms, 0..120000 (default 3000; 0 = device default)
  --index N     Device-side auxiliary index 0..0xFFFFFFFF (default 0);
                passed to PowerWriter only, never to the target chip
  --mode N      (enter-test-mode) Device-defined test mode 0..0xFFFFFFFF
                (default 0 = firmware default test mode)
  --bus N       (bus-recover) Device-defined bus selector 0..0xFFFFFFFF
                (default 0 = I2C)
  --scl-pulses N
                (bus-recover) SCL pulse count 0..255 (default 9; 0 = device default)

Target action extension warning:
Extension command for specific chips only. Target action commands are available only on PowerWriter devices with specific custom firmware for specific custom chips; confirm support with technical support before use. It is not guaranteed on all devices.

Barcode arguments (-barcode-start):
  -code S      Barcode text value
  -image F     QR/barcode image file
  -barcode-type T
               Barcode value type (name or 0-10):
               string-little (0), string-big (1),
               bcd8421-compressed-little (2), bcd8421-compressed-big (3),
               bcd8421-uncompressed-little (4), bcd8421-uncompressed-big (5),
               decimal-little (6), decimal-big (7),
               hexadecimal-little (8), hexadecimal-big (9),
               four-char-big (10)
  -program M   Barcode programming mode (name or number):
               program-only (0)  = write the barcode only
               with-offline (1)  = offline programming, writing the barcode
                                   during the process
               Default: with-offline
  -addr N      Barcode write address (required; example 0x08001000)
               Verify the target memory map first. Never use 0x08000000:
               it is the interrupt vector table and will corrupt the firmware.
  -align       Enable barcode data alignment
  -align-to N  Alignment size in bytes (default 4)
  -padding N   Alignment padding byte (default 0xFF)

Examples:
  powerwriter_at_commander -info
  powerwriter_at_commander -read -addr 0x08000000 -s 0x100
  powerwriter_at_commander -write -addr 0x08000000 -f app.bin
  powerwriter_at_commander -prj-ld -f stm32f071.pkg
  powerwriter_at_commander -start
  powerwriter_at_commander -offline-status
  powerwriter_at_commander extension i2c-write -slave 0x49 -access-address 0x10 -data "A5 5A 3C"
  powerwriter_at_commander extension i2c-read -slave 0x49 -access-address 0x10 -s 3
  powerwriter_at_commander extension target-checksum -t 3000 -index 0
  powerwriter_at_commander extension power-on-reset --timeout 3000 --index 0
  powerwriter_at_commander extension enter-test-mode --timeout 3000 --index 0 --mode 0
  powerwriter_at_commander extension bus-recover --timeout 3000 --index 0 --bus 0 --scl-pulses 9
  powerwriter_at_commander extension offline-start-with-barcode -code 1234567890 -barcode-type string-little -program with-offline -addr 0x08001000
  # Legacy flat flags remain accepted:
  powerwriter_at_commander -i2c-write -slave 0x49 -access-address 0x10 -data "A5 5A 3C"
  powerwriter_at_commander -target-checksum -t 3000 -index 0
  powerwriter_at_commander -barcode-start -image qr.png -addr 0x08001000 -y

Note: the original subcommands (info, read, write, etc.) are still available.
)POWERWRITER_AT";
static const char g_powerwriter_version[] = "PowerWriter AT Commander 1.0.0";
