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
    list                List serial ports
    doctor              Check the dynamic library and serial port environment
    about               Show the PowerWriter AT interface introduction
    guide               Show API call order and dependencies
    info                Read writer information
    config-get          Read writer configuration
    config-set          Modify writer configuration
    set-baud            Set the device AT baud rate
    connect             Connect to the target chip
    status              Query target chip connection status
    id                  Read target chip ID
    read                Read target memory
    write               Write target memory
    write-prepare       Send write prepare command
    erase               Full-chip erase the target chip
    erase-sector        Erase target sector
    ob-read             Read target OptionByte
    ob-write-vendor     Write vendor default OptionByte
    ob-write-user       Write user OptionByte
    reset               Reset the target chip
    project-info        Query offline project information
    project-load        Load offline project
    project-disable     Disable offline project
    offline-start       Start offline programming
    offline-start-with-barcode (barcode-start)
                        Start offline programming with a barcode value or
                        QR/barcode image
    offline-status      Query offline programming status once
    project-switch      Switch offline project
    broadcast           Send broadcast data
    factory-sram        Run factory SRAM firmware
    factory-flash       Run factory Flash firmware
    benchmark           Sample workflow (corresponds to the C benchmark)

options:
  -h, --help            show this help message and exit
  -V, --version         show program's version number and exit
  --port PORT           Serial port, e.g. COM3 or /dev/ttyACM0
  --baud BAUD           Baud rate (default 9600)
  --encrypt             Enable AES128-CBC encrypted communication
  --encrypt-key HEX     AES key: 32 hex digits (requires --encrypt)
  --encrypt-iv HEX      AES IV: 32 hex digits (requires --encrypt)
  --debug               Output communication debug logs
  --quiet               Only output warnings and errors

C++ CLI style is also supported: -info, -read -addr ... -s ..., -prj-ld -f ...; run `-help` for details. In subcommand mode, destructive operations require --yes. Barcode examples: offline-start-with-barcode --code 1234567890 --address 0x08001000 -y; offline-start-with-barcode --image qr.png --address 0x08001000 -y.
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
  -barcode-start -code CODE | -image FILE -addr ADDR [-barcode-type TYPE] [-program MODE] [-align] [-align-to N] [-padding N]
                       Start offline programming with a barcode
  -offline-status      Query offline programming status once
  -factory-sram-fw -t MS
  -factory-flash-fw -t MS
  -bcst -data TEXT | -f FILE -dir usbtouart|uarttousb [-kf true|false] [-wtrsp true|false] [-t MS]
  -sleep -t MS         Host wait
  -scan                Scan for PowerWriter devices

Arguments:
  -f FILE   file                  -pwd PWD  project password
  -b BAUD   baud rate             -type N   reset type
  -addr N   address               -s N      length
  -t MS     timeout               -data S   broadcast text
  -dir S    broadcast direction   -kf B     forward full AT frame
  -wtrsp B  wait for response     -mode N   0=continue, 1=reload
  -fw-num N (ignored; only .bin firmware is supported)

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
  powerwriter_at_commander -barcode-start -code 1234567890 -barcode-type string-little -program with-offline -addr 0x08001000
  powerwriter_at_commander -barcode-start -image qr.png -addr 0x08001000 -y
  powerwriter_at_commander -offline-status

Note: the original subcommands (info, read, write, etc.) are still available.
)POWERWRITER_AT";
static const char g_powerwriter_version[] = "PowerWriter AT Commander 1.0.0";
