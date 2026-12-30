# PowerWriter AT Commander (Python) User Manual

> [!IMPORTANT]
> PowerWriter AT is disabled by default. Before using this tool, open the PowerWriter client software and enable AT under **Settings → Device Preferences**. Otherwise, the device may not be discovered or the AT serial connection cannot be established.

> [!WARNING]
> Extension command for specific chips only. I2C pass-through is available only on PowerWriter devices with specific custom firmware for specific custom chips; confirm support with technical support before use. It is not guaranteed on all devices.
>
> Target checksum reading is also an extension command, available only on PowerWriter devices with specific custom firmware for specific custom chips; confirm support with technical support before use. It is not guaranteed on all devices.
>
> Target action commands (PowerOnReset / EnterTestMode / BusRecover) are also extension commands, available only on PowerWriter devices with specific custom firmware for specific custom chips; confirm support with technical support before use. It is not guaranteed on all devices.

> Version 1.0.0. The Windows / Linux / macOS native C++ CLIs and the C# CLI follow the
> same command behavior. Platform-specific notes are in each directory's README and in
> [CLI Reference](../../../doc/CLI_REFERENCE.md).

## 1. Overview

- **CLI**: subcommand style and C++-style flat flags covering information, configuration,
  online read/write/erase, OptionByte, reset, offline projects, broadcast, factory tests and the
  sample workflow; extension commands are grouped under the `extension` command set.
- **GUI**: device information, configuration, online operations, offline programming,
  **Extensions** (sub-tabs: I2C Pass-through, Target Checksum, Extension Actions, Barcode Start), broadcast, sample
  workflow and logs.
- **I2C pass-through (extension command)**: the `extension i2c-write` / `extension i2c-read` CLI
  commands (legacy `i2c-write` / `i2c-read` remain accepted) and the GUI **Extensions → I2C Pass-through**
  page provide standard I2C read/write pass-through. Only specific chips/devices and firmware support
  it; confirm with technical support before use.
- **Target checksum (extension command)**: the `extension target-checksum` CLI command (legacy
  `target-checksum` / `-target-checksum` remain accepted) and the GUI **Extensions → Target Checksum**
  page read the target chip's 4-byte checksum value, with an adjustable timeout (default 3000 ms,
  max 120000 ms) and a device-side Index. Only specific chips/devices and firmware support it;
  confirm with technical support before use.
- **Extension actions (extension commands)**: the `extension power-on-reset`, `extension enter-test-mode`
  and `extension bus-recover` CLI commands and the GUI **Extensions → Extension Actions** page provide
  board-level PowerOnReset, enter test mode and bus recovery. Combined with I2C pass-through and target
  checksum they support online programming, data reading and verification flows for custom target chips.
  Only specific chips/devices and firmware support them; confirm with technical support before use.
- **Barcode start (extension scenario)**: the `extension offline-start-with-barcode` CLI command
  (alias `extension barcode-start`; legacy forms remain accepted) and the GUI **Extensions → Barcode
  Start** sub-tab start offline programming with a barcode.
- **Protocol core**: framing, CRC32, AES128-CBC, timeouts and response validation are
  implemented once in the C core.
- **Encrypted sessions**: `--encrypt` with optional key/IV.
- **Test transport**: `--port tcp://host:port` connects to the device simulator without
  hardware.

## 2. Files and artifacts

| Path | Purpose |
| --- | --- |
| `powerwriter_at_cli.py` | CLI entry point |
| `powerwriter_at_gui.py` | GUI entry point |
| `powerwriter_at/` | Python package: client, ffi, transport, models, i18n |
| `csrc/` | bridge sources compiled into the shared library |
| `tools/` | simulator, golden capture/verify, comparison and batch tools |
| `tests/` | unit tests |
| `docs/` | this manual and images |
| `i18n/` | GUI language resources |
| `assets/` | demo project |
| `lib/<platform>/<arch>/` | bridge shared library (build output) |
| `build/`, `dist/` | build and packaging outputs |

## 3. Before you start

1. Enable AT mode in the device preferences.
2. Connect the PowerWriter over USB. Serial ports are usually `/dev/ttyACM*` or
   `/dev/ttyUSB*` on Linux, `/dev/cu.usbmodem*` on macOS and `COMx` on Windows.
3. On Linux, ensure the user can access the serial device (usually the `dialout` group).
4. Before any online operation or offline programming, a valid offline project matching
   the target chip must already be loaded (`project-info` reports `valid`).
5. Project-name encoding: PWX1 uses UTF-8; PW200/PW300 use GB2312/GBK. The CLI defaults
   to `auto`; use `--name-encoding` to override.

## 4. Command line

### 4.1 Help and version

```bash
python powerwriter_at_cli.py --help
python powerwriter_at_cli.py info --help
python powerwriter_at_cli.py -help
python powerwriter_at_cli.py -V
```

### 4.2 Global options

| Option | Description |
| --- | --- |
| `--port PORT` | Serial port or `tcp://host:port` |
| `--baud BAUD` | AT baud rate, default 9600 |
| `--encrypt` | Enable AES128-CBC |
| `--encrypt-key HEX` | 16-byte key (32 hex digits) |
| `--encrypt-iv HEX` | 16-byte IV |
| `--debug` / `--quiet` | Debug logs / suppress `[Info]` |
| `-V`, `--version` | Show the version |
| `-h`, `--help` | Show help |

`-y` / `--yes` is not a global option. It belongs to destructive subcommands only (write, erase, erase-sector, ob-write-*, project-load, project-disable, offline-start, offline-start-with-barcode and benchmark) and must follow the subcommand, for example `write 0x08000000 app.bin -y`.

Encrypted session example:

```bash
python powerwriter_at_cli.py --encrypt \
  --encrypt-key 00112233445566778899AABBCCDDEEFF \
  --encrypt-iv 0102030405060708090A0B0C0D0E0F10 \
  --port COM23 info
```

### 4.3 Finding devices

```bash
python powerwriter_at_cli.py list
python powerwriter_at_cli.py list --powerwriter
```

Without `--port`, a single detected PowerWriter is selected automatically; multiple
devices cause a prompt and exit code 2.

### 4.4 Subcommands

| Group | Commands |
| --- | --- |
| System | `list`, `doctor`, `about`, `guide`, `info`, `config-get`, `config-set`, `set-baud` |
| Online | `connect`, `status`, `id`, `read`, `write`, `write-prepare`, `erase`, `erase-sector`, `ob-read`, `ob-write-vendor`, `ob-write-user`, `reset` |
| Offline | `project-info`, `project-load`, `project-disable`, `offline-start`, `offline-status`, `project-switch` |
| Other | `broadcast`, `factory-sram`, `factory-flash`, `benchmark` |
| Extension command set | `extension i2c-write`, `extension i2c-read` (see section 4.9), `extension target-checksum` (see section 4.10), `extension power-on-reset` / `extension enter-test-mode` / `extension bus-recover` (see section 4.11), `extension offline-start-with-barcode` (alias `extension barcode-start`); only for specific chips/devices or extension scenarios |

See [CLI Reference](../../../doc/CLI_REFERENCE.md) for the complete parameter contract. Legacy top-level commands `i2c-write`, `i2c-read`, `target-checksum`, `power-on-reset`, `enter-test-mode`, `bus-recover`, `offline-start-with-barcode`, `barcode-start` and the C++ flat flags remain accepted as compatibility aliases; `extension --help` lists the extension group and its warnings separately.

Common examples:

```bash
python powerwriter_at_cli.py --port COM23 info --config
python powerwriter_at_cli.py --port COM23 connect
python powerwriter_at_cli.py --port COM23 status
python powerwriter_at_cli.py --port COM23 id
python powerwriter_at_cli.py --port COM23 read 0x08000000 256
python powerwriter_at_cli.py --port COM23 read 0x08000000 4096 -o readback.bin
python powerwriter_at_cli.py --port COM23 erase-sector 0x08001000 4096 -y
python powerwriter_at_cli.py --port COM23 write 0x08001000 app.bin --verify -y
python powerwriter_at_cli.py --port COM23 ob-read
python powerwriter_at_cli.py --port COM23 reset --type hw-core-reset
```

Offline project:

```bash
python powerwriter_at_cli.py --port COM23 project-load project.pkg -y
python powerwriter_at_cli.py --port COM23 project-info
python powerwriter_at_cli.py --port COM23 offline-start -y
python powerwriter_at_cli.py --port COM23 offline-status
python powerwriter_at_cli.py --port COM23 extension offline-start-with-barcode \
  --code 1234567890 --address 0x08001000 -y
```

On legacy firmware `project-info` prints project status, size and CRC32. New firmware additionally prints
the project name, readback state, option-byte checksum, firmware count, total checksum and each firmware's
name, address, size, CRC32 and checksum.

The Python GUI project information area displays each metadata item and each firmware entry on its own line;
it stays at a fixed height of up to 7 visible lines with a vertical scrollbar, so many firmwares or long names
do not push the rest of the page out of view. Legacy firmware keeps the original status/size/CRC32 display.

### 4.5 C++-style flat flags

Legacy flat flags remain available for migration; for extension commands the flat flags `-i2c-write`, `-i2c-read`, `-target-checksum`, `-barcode-start` remain compatible, while new scripts should use `extension ...`:

```bash
python powerwriter_at_cli.py --port COM23 -info
python powerwriter_at_cli.py --port COM23 -read -addr 0x08000000 -s 16
python powerwriter_at_cli.py --port COM23 -write -addr 0x08001000 -f app.bin
python powerwriter_at_cli.py --port COM23 -prj-ld -f project.pkg
python powerwriter_at_cli.py --port COM23 -start
python powerwriter_at_cli.py --port COM23 -bcst -data hello -dir usbtouart
python powerwriter_at_cli.py --port COM23 -i2c-write -slave 0x50 -access-address 0x10 -data A5
python powerwriter_at_cli.py --port COM23 -i2c-read -slave 0x50 -access-address 0x10 -s 4
```

### 4.6 Recommended flow

1. `info --config` to confirm the device and target configuration.
2. `project-info` to confirm a valid offline project.
3. `connect` → `status` → `id` to confirm the target chip.
4. `read` / `erase-sector` / `write --verify` for online work.
5. `project-load` → `offline-start` → `offline-status` for offline programming.

### 4.7 `-setcfg` JSON example

```json
{
  "names": {"vendor": "STM32", "series": "STM32F0 Series", "model": "STM32F071xB"},
  "base config": {"erase": 1, "vext": 1, "clock": 1, "buzzer": true, "option byte type": 3},
  "offline config": {"limit enable": false, "limit number": 1, "auto": false,
                     "in debounce(ms)": 250, "out debounce(ms)": 250},
  "output config": {"disable power after programming": false,
                    "run target after programming": false,
                    "power on debounce(ms)": 100, "power off debounce(ms)": 100,
                    "reset pin ctrl": 3}
}
```

```bash
python powerwriter_at_cli.py --port COM23 -setcfg -f config.json
```

### 4.8 Behavior

- Exit codes: 0 success; 1 device/execution/file error or cancellation; 2 argument parsing error;
  130 interrupted. Runtime value checks (invalid reset type, read length not greater than 0)
  and write verification failures return 1.
- Destructive commands require `-y` in non-interactive environments.
- Progress goes to stderr; results go to stdout.
- `--port tcp://...` is for tests and the simulator only.

### 4.9 I2C pass-through (extension command)

> [!WARNING]
> Extension command for specific chips only. I2C pass-through is available only on PowerWriter devices with specific custom firmware for specific custom chips; confirm support with technical support before use. It is not guaranteed on all devices.

Extension commands are grouped under the `extension` command set: `extension i2c-write`, `extension i2c-read`, `extension target-checksum`, and `extension offline-start-with-barcode` (alias `extension barcode-start`); run `extension --help` for the extension command list. Legacy top-level forms and C++ flat flags remain accepted as compatibility aliases.

`extension i2c-write` and `extension i2c-read` (legacy `i2c-write` / `i2c-read` remain accepted) send one standard I2C transaction through the device extension command
`ATCmdI2cTransfer` (501): 7/10-bit addressing, 0..4 access-address prefix bytes, up to 256 write or read bytes,
Repeated START or STOP+START. Devices/firmware without the extension report NotSupported.
See the [CLI Reference](../../../doc/CLI_REFERENCE.md) for the full contract and the
[I2C pass-through device guide](../../../doc/I2C_PASSTHROUGH_DEVICE.md) for device firmware details.

**Common options:**

| Command | Option | Description |
| --- | --- | --- |
| `i2c-write` | `--slave ADDR` (required) | Unshifted slave address; add `--ten-bit` for 10-bit addresses |
| | `--access-address ADDR` / `--access-address-length N` | Access-address prefix value (default 0) and byte count (default 1, 0..4, sent MSB first; legacy aliases `--register` / `--register-length`) |
| | `--data HEX` or `-f FILE` | Inline hex data or binary file (mutually exclusive); neither means no data |
| | `--length N` | Optional bytes to write (0..256, default all input) |
| | `--clock KHZ` / `--timeout MS` | Defaults 100 kHz / 1000 ms (0 selects the device default); max 3400 kHz / 60000 ms |
| | `--index N` | Device-side auxiliary index, 0..0xFFFFFFFF, default 0; passed to PowerWriter firmware only, never sent to the I2C slave |
| `i2c-read` | `--slave ADDR` (required) | Slave address; add `--ten-bit` for 10-bit addresses |
| | `--access-address ADDR` / `--access-address-length N` | Same as write (legacy aliases `--register` / `--register-length`) |
| | `--length N` (required) | Bytes to read, 1..256 |
| | `--no-repeated-start` | Use STOP + START for the read phase (default: Repeated START) |
| | `-o FILE` | Save read data as a binary file; otherwise print a hex dump |
| | `--clock KHZ` / `--timeout MS` | Same as write |
| | `--index N` | Same as write; device-side auxiliary index (for example a channel index on a one-to-many programmer) |

`--index` (flat flag `-index`) is passed to PowerWriter device firmware only. It may represent a channel index on a
multi-channel/one-to-many programmer or any other device-defined auxiliary value. It never appears in the I2C bus
data and does not change the transaction; firmware that does not use it ignores it (device policy may reject a value
with invalid-parameter/not-supported). Values outside 0..0xFFFFFFFF fail with `I2C index must be 0..0xFFFFFFFF`
and are not sent.

**Examples:**

```bash
# Single-byte write, continuous write, single/continuous read
python powerwriter_at_cli.py --port COM23 extension i2c-write --slave 0x50 --access-address 0x10 --data A5
python powerwriter_at_cli.py --port COM23 extension i2c-write --slave 0x50 \
  --access-address 0x1234 --access-address-length 2 --data DEADBEEF
python powerwriter_at_cli.py --port COM23 extension i2c-read --slave 0x50 --access-address 0x10 --length 4

# Access-address-only write (no data), then direct read reusing the pointer; address probe
python powerwriter_at_cli.py --port COM23 extension i2c-write --slave 0x50 --access-address 0x10
python powerwriter_at_cli.py --port COM23 extension i2c-read --slave 0x50 --access-address-length 0 --length 4
python powerwriter_at_cli.py --port COM23 extension i2c-write --slave 0x50 --access-address-length 0

# Direct raw write/read (no access-address prefix)
python powerwriter_at_cli.py --port COM23 extension i2c-write --slave 0x50 --access-address-length 0 --data 0102
python powerwriter_at_cli.py --port COM23 extension i2c-read --slave 0x50 --access-address-length 0 --length 8

# Repeated START versus STOP + START
python powerwriter_at_cli.py --port COM23 extension i2c-read --slave 0x50 --access-address 0x10 --length 4
python powerwriter_at_cli.py --port COM23 extension i2c-read --slave 0x50 --access-address 0x10 --length 4 --no-repeated-start

# 10-bit address
python powerwriter_at_cli.py --port COM23 extension i2c-write --slave 0x2A5 --ten-bit --data 01

# Write the first 16 bytes of a binary file; save read data to a file
python powerwriter_at_cli.py --port COM23 extension i2c-write --slave 0x50 --access-address 0x20 \
  -f payload.bin --length 16 --clock 400 --timeout 2000
python powerwriter_at_cli.py --port COM23 extension i2c-read --slave 0x50 --access-address 0x20 --length 16 -o readback.bin

# Device-side auxiliary index (for example channel 2 on a one-to-many programmer; passed to the device only)
python powerwriter_at_cli.py --port COM23 extension i2c-write --slave 0x50 --access-address 0x10 --data A5 --index 2
python powerwriter_at_cli.py --port COM23 extension i2c-read --slave 0x50 --access-address 0x10 --length 4 --index 2
python powerwriter_at_cli.py --port COM23 extension i2c-write --slave 0x50 --access-address 0x10 --data A5 -index 0xFFFFFFFF
```

**Output and limitations:**

- Write success prints `I2C write complete: slave=0x%X, access-address=0x%X, access-address-length=%d, data=%d byte(s), clock=%u kHz, timeout=%u ms, index=%u`
  (effective clock/timeout values; `access-address=0x0` when access-address-length is 0; `index` is the device-side index used);
- Read/log output also records the index used; out-of-range `--index` fails with `I2C index must be 0..0xFFFFFFFF`;
- Read success: `Saved %d bytes to %s` with `-o`, otherwise a hex dump at base 0;
- One call transfers at most 256 read/write bytes (write phase up to 4 prefix + 256 data bytes) with
  **no automatic chunking**; split larger transfers in your application;
- I2C writes take effect on the bus immediately and have no confirmation prompt;
- Failures (out-of-range parameters, `index` outside 0..0xFFFFFFFF, device NACK/timeout/bus error/not supported, etc.)
  print an error and exit with code 1; argument parse errors (missing required options, `--data` with `-f`, etc.) exit 2.

**Renesas RRW30100 usage sketch** (slave 0x49; register order only, board-level voltage/timing applies):

```bash
# Unlock: 0x31=0x3E, 0x32=0x59
python powerwriter_at_cli.py --port COM23 extension i2c-write --slave 0x49 --access-address 0x31 --data 3E
python powerwriter_at_cli.py --port COM23 extension i2c-write --slave 0x49 --access-address 0x32 --data 59
# Byte-mode OTP write: 0x46=0x10; address 0x44/0x45; data 0x40; status 0x33, FIFO 0x37
python powerwriter_at_cli.py --port COM23 extension i2c-write --slave 0x49 --access-address 0x46 --data 10
python powerwriter_at_cli.py --port COM23 extension i2c-write --slave 0x49 --access-address 0x44 --data 0000
python powerwriter_at_cli.py --port COM23 extension i2c-write --slave 0x49 --access-address 0x40 --data 5A
python powerwriter_at_cli.py --port COM23 extension i2c-read  --slave 0x49 --access-address 0x33 --length 1
# OTP word read: write address low/high + 0x20 to 0x44..0x46, then read 4 bytes at 0x40
python powerwriter_at_cli.py --port COM23 extension i2c-write --slave 0x49 --access-address 0x44 --data 000020
python powerwriter_at_cli.py --port COM23 extension i2c-read  --slave 0x49 --access-address 0x40 --length 4
# RAM mode: length-1 at 0x36/0x37, 0x46=0xE0, 4-byte words at 0x40..0x43, status 0x48
python powerwriter_at_cli.py --port COM23 extension i2c-write --slave 0x49 --access-address 0x36 --data 00
python powerwriter_at_cli.py --port COM23 extension i2c-write --slave 0x49 --access-address 0x37 --data 0F
python powerwriter_at_cli.py --port COM23 extension i2c-write --slave 0x49 --access-address 0x46 --data E0
python powerwriter_at_cli.py --port COM23 extension i2c-write --slave 0x49 --access-address 0x40 --data 10203040
python powerwriter_at_cli.py --port COM23 extension i2c-read  --slave 0x49 --access-address 0x48 --length 1
# CRC: 0x46=0xA0, poll 0x46 for 0xA6/0xA4, CRC registers 0x52..0x55
python powerwriter_at_cli.py --port COM23 extension i2c-write --slave 0x49 --access-address 0x46 --data A0
python powerwriter_at_cli.py --port COM23 extension i2c-read  --slave 0x49 --access-address 0x46 --length 1
python powerwriter_at_cli.py --port COM23 extension i2c-read  --slave 0x49 --access-address 0x52 --length 4
```

### 4.10 Target checksum (extension command)

> [!WARNING]
> Target checksum reading is an extension command, available only on PowerWriter devices with specific custom firmware for specific custom chips; confirm support with technical support before use. It is not guaranteed on all devices.

`extension target-checksum` (legacy `target-checksum` / `-target-checksum` remain accepted) reads the target chip's **4-byte checksum value** through extension command
`ATCmdReadTargetChecksum` (503) / `ATCmdRspTargetChecksum` (504), with a device-side operation timeout and a
device-side Index. The checksum algorithm/source is defined by the device firmware and target chip (for example
CRC32 or a vendor-defined checksum). Firmware without the extension reports NotSupported.
See the [CLI Reference](../../../doc/CLI_REFERENCE.md) for the full contract and the
[target checksum device guide](../../../doc/TARGET_CHECKSUM_DEVICE.md) for device firmware details.

| Option | Default | Description |
| --- | --- | --- |
| `--timeout MS` | `3000` | Device-side operation timeout in ms, range `0`..`120000`; default 3000 ms, `0` selects the device default (3000 ms); max 120000 ms (2 minutes), adjustable |
| `--index N` | `0` | Device-side auxiliary/channel index, `0`..`0xFFFFFFFF`; passed to PowerWriter firmware only (for example a channel index on a multi-channel programmer), **never sent to the target chip**; other firmware may use or ignore it |

- Effective timeout = the `--timeout` value when non-zero, otherwise 3000 ms; the host waits `5000 + effective timeout` ms
  for the device response (default 8000 ms, max 125000 ms).
- Success output: `Target checksum complete: 0x%08X, timeout=%u ms, index=%u` (`timeout` is the effective value,
  `index` is the device-side index used).
- The checksum is shown as 8 uppercase hexadecimal digits (for example `0xA1B2C3D4`); it is carried as a little-endian
  uint32 on the wire; the response does not contain or echo the index.
- Out-of-range `--index` fails with `Target checksum index must be 0..0xFFFFFFFF`; out-of-range `--timeout` fails with
  `Target checksum timeout must be 0..120000 ms`; neither sends a command and both exit with code 1.
- Device failure statuses (invalid parameter, timeout, busy, not supported, failed) and host-side errors
  (old firmware without 503, malformed response, transport error, etc.) print an error and exit with code 1;
  argument parse errors exit with code 2.
- Legacy forms: top-level `target-checksum` and flat `-target-checksum [-t MS] [-index N]` remain compatible (`-t` maps to `--timeout`, default 3000, max 120000, 0 selects the device default).

Examples:

```bash
# Default timeout 3000 ms and default index 0
python powerwriter_at_cli.py --port COM23 extension target-checksum

# Device-side timeout 4500 ms and channel index 42
python powerwriter_at_cli.py --port COM23 extension target-checksum --timeout 4500 --index 0x2A

# Device default timeout (0) and maximum index
python powerwriter_at_cli.py --port COM23 extension target-checksum --timeout 0 --index 0xFFFFFFFF

# C++ flat style
python powerwriter_at_cli.py --port COM23 -target-checksum -t 5000 -index 7
```

### 4.11 Target actions (extension commands)

> [!WARNING]
> Target action commands are extension commands, available only on PowerWriter devices with specific custom firmware for specific custom chips; confirm support with technical support before use. It is not guaranteed on all devices.

Target actions provide generic board-level capabilities. Combined with `extension i2c-write` / `extension i2c-read`
and `extension target-checksum`, they support power-on reset, test mode entry, bus recovery, data access and
verification over the AT interface; they contain no chip-specific register sequences. See the
[target action device guide](../../../doc/TARGET_ACTION_DEVICE.md) for firmware details.

| Command | Action | Protocol commands |
| --- | --- | --- |
| `extension power-on-reset` | Execute a board-level PowerOnReset sequence | 505/506 |
| `extension enter-test-mode` | Enter test mode | 507/508 |
| `extension bus-recover` | Recover the bus (default I2C) | 509/510 |

| Option | Default | Description |
| --- | --- | --- |
| `--timeout MS` | `3000` | Device-side action timeout in ms, `0`..`120000`; default 3000 ms, `0` selects the device default (3000 ms) |
| `--index N` | `0` | Device-side auxiliary/channel index, `0`..`0xFFFFFFFF`; passed to PowerWriter firmware only, **never sent to the target chip**, not echoed in the response |
| `--mode N` (`enter-test-mode` only) | `0` | Device-defined test mode, `0`..`0xFFFFFFFF`; `0` selects the firmware default test mode |
| `--bus N` (`bus-recover` only) | `0` | Device-defined bus, `0`..`0xFFFFFFFF`; `0` selects the default I2C bus |
| `--scl-pulses N` (`bus-recover` only) | `9` | SCL pulse count, `0`..`255`; `0` selects the device default (9) |

- Effective timeout = the `--timeout` value when non-zero, otherwise 3000 ms; the host waits `5000 + effective timeout` ms (default 8000 ms, max 125000 ms).
- Success output (`timeout` and `scl-pulses` are effective values):
  - `PowerOnReset complete: timeout=%u ms, index=%u`
  - `Enter test mode complete: mode=%u, timeout=%u ms, index=%u`
  - `Bus recover complete: bus=%u, scl-pulses=%u, timeout=%u ms, index=%u`
- Local validation failures (no command sent, exit code 1):
  - `PowerOnReset timeout must be 0..120000 ms` / `PowerOnReset index must be 0..0xFFFFFFFF`
  - `Enter test mode timeout must be 0..120000 ms` / `Enter test mode index must be 0..0xFFFFFFFF` / `Enter test mode mode must be 0..0xFFFFFFFF`
  - `Bus recover timeout must be 0..120000 ms` / `Bus recover index must be 0..0xFFFFFFFF` / `Bus recover bus must be 0..0xFFFFFFFF` / `Bus recover SCL pulses must be 0..255`
- Device failure statuses (invalid parameter, timeout, busy, not supported, failed) and host-side errors (old firmware without the extension, malformed response, transport error, etc.) print an error and exit with code 1.

Examples:

```bash
# PowerOnReset (default timeout 3000 ms, index 0)
python powerwriter_at_cli.py --port COM23 extension power-on-reset

# Explicit timeout and index
python powerwriter_at_cli.py --port COM23 extension power-on-reset --timeout 4500 --index 0x2A

# Enter test mode (mode 0 = firmware default)
python powerwriter_at_cli.py --port COM23 extension enter-test-mode --timeout 3000 --index 0 --mode 0

# Recover I2C bus (bus 0 = I2C; scl-pulses 9)
python powerwriter_at_cli.py --port COM23 extension bus-recover --timeout 3000 --index 0 --bus 0 --scl-pulses 9

# Subcommand form (legacy scripts remain accepted)
python powerwriter_at_cli.py --port COM23 power-on-reset --timeout 3000
```

Typical online combination with I2C and target checksum:

```bash
python powerwriter_at_cli.py --port COM23 extension power-on-reset --index 0
python powerwriter_at_cli.py --port COM23 extension bus-recover --index 0 --scl-pulses 9
python powerwriter_at_cli.py --port COM23 extension i2c-write --slave 0x49 --access-address 0x31 --data 3E
python powerwriter_at_cli.py --port COM23 extension i2c-read  --slave 0x49 --access-address 0x33 --length 1
python powerwriter_at_cli.py --port COM23 extension target-checksum --timeout 3000 --index 0
python powerwriter_at_cli.py --port COM23 extension enter-test-mode --mode 0 --index 0
```

## 5. GUI

```bash
python powerwriter_at_gui.py
```

### 5.1 Language

The GUI follows the system language and can be switched in settings; missing strings
fall back to English. See [`i18n/README.md`](../i18n/README.md).

![Encryption settings](images/gui_07_encryption.png)

### 5.2 Connection bar

Select the serial port and baud rate; automatic PowerWriter detection is supported.
Encrypted sessions can be configured here.

### 5.3 Pages

| Page | Coverage |
| --- | --- |
| Device Info | device information and library details |
| Device Config | read/write configuration, set AT baud rate |
| Online Operations | connect, status, ID, read/write, erase, OptionByte, reset, factory firmware |
| Offline Programming | project info, load, disable, start, status, switch |
| Extensions | Custom/extension feature category with four sub-tabs: **I2C Pass-through** (warning banner, shared parameters, write data/file, read dump and save), **Target Checksum** (warning banner, timeout/Index parameters, 4-byte checksum result), **Extension Actions** (warning banner, timeout/Index, PowerOnReset, Enter Test Mode with Mode, Bus Recover with Bus/SCL pulses), and **Barcode Start** (barcode value/image, type, programming, address, alignment, preview, start and offline status) |
| Broadcast | send and receive broadcast data |
| Sample Workflow | full workflow matching `powerwriter_at_samples.c` |
| Log | communication frames, errors and progress; can be saved |

### 5.4 Recommended GUI flow

1. Connect and read device information.
2. Confirm configuration on Device Config.
3. Load a project and confirm it is valid on Offline Programming.
4. Connect and access the target on Online Operations.
5. Start offline programming and monitor status.

![Batch test settings](images/gui_08_batch_settings.png)

### 5.5 Extensions → I2C Pass-through page

> [!WARNING]
> Extension command for specific chips only. I2C pass-through is available only on PowerWriter devices with specific custom firmware for specific custom chips; confirm support with technical support before use. It is not guaranteed on all devices.

The **Extensions → I2C Pass-through** sub-tab combines read and write in a single unified page with the extension warning banner at the
top. Confirm first that the PowerWriter device firmware supports extension commands 501/502; otherwise
operations fail with a not-supported error.

Page layout:

- **Shared parameters**: slave address (decimal or `0x` hex), 10-bit address, access address, access
  address length (0..4), clock kHz (default 100, max 3400; 0 selects the device default), timeout ms (default 1000, max 60000; 0 selects the device default),
  device-side **Index** (0..0xFFFFFFFF, default 0, decimal or `0x` hex),
  and the Repeated START option (for reads; enabled by default, disable to use STOP + START).
- **Index (device-side index)**: passed to PowerWriter firmware only (for example a channel index on a
  one-to-many/multi-channel programmer; device-defined semantics) and never sent to the I2C slave; it does
  not change the bus transaction. Write and read share the same Index. Firmware that does not use it must
  accept and ignore it; device policy may reject a value with invalid-parameter/not-supported. Values
  outside 0..0xFFFFFFFF show a parameter error and prevent sending; logs and results display the Index.
- **Write area**: direct hex input, a read-only **Write buffer**, load binary file, optional write length, **Write** button.
  The write buffer shares the same address / hex / ASCII dump format as the online read buffer, shown as a sliding
  256-byte page window: use the `<` / `>` buttons or the slider to browse pages, and the address column shows the
  current page's offset in the full input (for example page 2 starts at `00000100`). Large files stay in memory and
  only the current page is rendered, so loading a 64 KB file does not expand the whole file in the text box.
  Direct input and file load replace each other as the active data source. Direct hex input is limited to 256 bytes
  per write. When writing a loaded file, the data is sent automatically in 256-byte pages in order, with the same I2C
  parameters (slave address, access address, access address length, clock, timeout, Index, flags) for every page; the
  last page sends only the actual remaining bytes. Leave "Write length" empty to send the whole loaded file, or enter
  0..file size to send that many leading bytes (split into pages the same way).
  With no data: access address length 1 (default) writes the access-address prefix only; access address length 0 performs
  an address probe.
- **Read area**: read length (1..256), **Read** button, hex dump buffer (address / hex / ASCII columns),
  and a button to save the read data as a binary file.
- **Gating and errors**: read/write buttons are disabled while disconnected or busy; failures such as
  invalid parameters, NACK, timeout, bus error or not supported are shown in a dialog and written to the
  Log page. Writes take effect on the I2C bus immediately with no additional confirmation.

Typical steps:

1. Connect a device that supports the I2C pass-through extension (or use a test/simulated transport for UI
   verification) from the connection bar.
2. Open **Extensions → I2C Pass-through**, read the warning banner and fill in the shared parameters (for example `0x50`,
   access address `0x10`, length 1, Index `0`).
3. Write: enter hex data (for example `A5` or `DEADBEEF`) or load a binary file, optionally set the write
   length, and click **Write**.
4. Read: enter the read length, click **Read**, inspect the hex dump, and save it as a binary file if needed.
5. On a multi-channel device enter the channel number in Index (for example `2`); keep the default `0` when
   no device-side index is needed.

Limitations and notes:

- One protocol transfer (one 501 command) carries at most 256 bytes (write may include up to 4 access-address prefix
  bytes). The Python GUI splits a loaded file into 256-byte pages automatically and sends the last page with its actual
  remaining length; each page reuses the same I2C parameters and does not auto-increment the access address. Direct hex
  input, read operations and other clients (CLI/Web) still send a single 256-byte transfer and do not split automatically.
- Index is device-side metadata for PowerWriter firmware only; it is never sent to the I2C slave and is not
  counted in write/read lengths. Valid range: 0..0xFFFFFFFF.
- Available only on specific devices/firmware; not guaranteed on all chips/devices.
- Simulated/mock UI testing only verifies the interface and protocol flow; real I2C bus behavior must be
  validated on a real device that supports the extension.

### 5.6 Extensions → Target Checksum page

> [!WARNING]
> Target checksum reading is an extension command, available only on PowerWriter devices with specific custom firmware for specific custom chips; confirm support with technical support before use. It is not guaranteed on all devices.

The **Extensions → Target Checksum** sub-tab reads the target chip's **4-byte checksum value** and shows the extension warning
banner at the top. Confirm first that the PowerWriter device firmware supports extension commands 503/504;
otherwise operations fail with a not-supported error.

Page layout:

- **Checksum Parameters**:
  - **Timeout (ms)**: device-side operation timeout, default `3000`, max `120000` (2 minutes); `0` selects the
    device default (3000 ms). This covers the time the programmer or target chip may take to compute the checksum.
  - **Device index**: device-side auxiliary/channel index, default `0`, range `0..0xFFFFFFFF` (decimal or `0x` hex);
    passed to PowerWriter firmware only (for example a channel index on a multi-channel programmer), never sent to the
    target chip and never changes the checksum algorithm.
  - **Read Target Checksum**: read button; disabled while disconnected or busy.
- **Checksum Result**:
  - **Checksum value**: 8 uppercase hexadecimal digits (for example `0xA1B2C3D4`); shows `-` before reading or on failure;
  - **4-byte value (little-endian)**: the 4 bytes in protocol little-endian order (for example `D4 C3 B2 A1`);
  - The status line shows progress/result (including effective timeout and Index) or the failure reason, and is also
    written to the Log page.

Typical steps:

1. Connect a device that supports the target checksum extension (or use a test/simulated transport for UI verification).
2. Open **Extensions → Target Checksum**, read the warning banner and fill in Timeout and Device index
   (defaults `3000` / `0`).
3. Click **Read Target Checksum** and wait for the 4-byte checksum value and little-endian byte display.
4. On failure, use the dialog and Log page to diagnose invalid parameter, timeout, busy, not supported, or target
   read/calculation failure.

Limitations and notes:

- The checksum is a 4-byte unsigned 32-bit value; its algorithm/source is defined by the device firmware and target
  chip and is not fixed by the protocol.
- Default timeout 3000 ms, max 120000 ms; host wait time is `5000 + effective timeout` ms (default 8000 ms, max 125000 ms).
- Index is device-side metadata for PowerWriter firmware only; it is never sent to the target chip and the response does
  not echo it. Valid range: 0..0xFFFFFFFF.
- Available only on specific devices/firmware; real target-chip flows must be validated on a real device that supports
  the extension.

### 5.7 Extensions → Extension Actions page

> [!WARNING]
> Target action commands are extension commands, available only on PowerWriter devices with specific custom firmware for specific custom chips; confirm support with technical support before use. It is not guaranteed on all devices.

The **Extensions → Extension Actions** sub-tab provides the board-level **PowerOnReset**, **Enter Test Mode** and
**Recover Bus** actions and shows the extension warning banner at the top. Confirm first that the PowerWriter device
firmware supports extension commands 505..510; otherwise operations fail with a not-supported error.

Page layout:

- **Action Parameters**:
  - **Timeout (ms)**: device-side action timeout, default `3000`, max `120000`; `0` selects the device default
    (3000 ms); blank uses the default.
  - **Device index**: device-side auxiliary/channel index, default `0`, range `0..0xFFFFFFFF` (decimal or `0x` hex);
    passed to PowerWriter firmware only (for example a channel index on a multi-channel programmer), never sent to the
    target chip and not echoed by the response.
- **Actions**:
  - **PowerOnReset** button: executes one board-level PowerOnReset sequence (power off → power on → reset release →
    settle) using board defaults.
  - **Enter Test Mode** button and **Mode** field: `0` selects the firmware default test mode; other values are
    device-defined.
  - **Recover Bus** button with **Bus** (`0` = I2C) and **SCL pulses** (default `9`; `0` selects the device default 9,
    explicit range `1..255`) fields.
  - The status line shows running/success (including effective timeout and Index, plus effective SCL pulses for Bus
    Recover) or the failure reason.
- All three action buttons are disabled while disconnected or busy; out-of-range parameters prevent sending and show a
  parameter error; failures are also written to the Log page.

Typical steps:

1. Connect a device that supports the target action extensions (or use a test/simulated transport for UI verification).
2. Open **Extensions → Extension Actions**, read the warning banner and fill in Timeout and Device index
   (defaults `3000` / `0`).
3. Click **PowerOnReset**, **Enter Test Mode** or **Recover Bus**, fill in Mode/Bus/SCL pulses as needed, and check the
   status line and Log page.
4. On failure, use the dialog and Log page to diagnose invalid parameter, timeout, busy, not supported or action
   failure.

Limitations and notes:

- Target actions provide generic board-level capabilities only and contain no chip-specific register sequences; combine
  them with the **I2C Pass-through** and **Target Checksum** sub-tabs for custom target flows.
- Default timeout 3000 ms, max 120000 ms; host wait time is `5000 + effective timeout` ms (default 8000 ms, max 125000 ms).
- Index is device-side metadata for PowerWriter firmware only; it is never sent to the target chip. Valid range: 0..0xFFFFFFFF.
- Available only on specific devices/firmware; real target-chip flows must be validated on a real device that supports
  the extensions.

### 5.8 Extensions → Barcode Start page

The **Extensions → Barcode Start** sub-tab was moved from the Offline Programming page and starts offline programming with a barcode, retaining all original controls:

- **Start with Barcode** area: **Barcode value**, **Browse...** (decode a QR/barcode image), **Clear**, and **Image preview**.
- **Barcode type**, **Programming** (program barcode only / write barcode during offline programming), and **Address (required)** (example `0x08001000`; never write the interrupt vector table at `0x08000000`).
- **Enable alignment**, **Align to bytes**, and **Padding byte**.
- **Start with barcode** button with offline status/progress display; disabled while disconnected or busy.
- A confirmation dialog checks the address/alignment/padding before starting; offline status is polled after start.

## 6. Walkthroughs

### 6.1 UI overview

![Figure 1 - Device Info](images/gui_01_device_info.png)

![Figure 2 - Device Config](images/gui_02_device_config.png)

![Figure 3 - Online Operations](images/gui_03_target_chip.png)

![Figure 4 - Offline Programming](images/gui_04_offline_project.png)

![Figure 5 - Broadcast](images/gui_05_broadcast.png)

![Figure 6 - Sample Workflow](images/gui_06_sample_workflow.png)

### 6.2 Read device information

1. Select the serial port and connect.
2. Open Device Info.
3. Confirm model, SN, hardware and firmware versions.

### 6.3 Load and validate an offline project

1. Open Offline Programming.
2. Select and load a `.pkg` project.
3. Query project information and confirm `valid`.

### 6.4 Connect and read target memory

1. Click Connect on Online Operations.
2. Query status and read the chip ID.
3. Enter an address and length to read.

### 6.5 Offline programming

1. Confirm the project is valid.
2. Start offline programming.
3. Poll status until complete.

### 6.6 Broadcast and sample workflow

1. Send data from the Broadcast page, optionally waiting for a response.
2. Run the safe or full workflow from Sample Workflow.

### 6.7 I2C read/write (extension command, device support required)

1. Confirm the device firmware supports the I2C pass-through extension (otherwise a not-supported error
   is shown).
2. Open **Extensions → I2C Pass-through** and set slave address `0x50`, access address `0x10`, access address length `1`.
3. Enter `DEADBEEF` in the write area and click **Write**; the CLI equivalent is
   `extension i2c-write --slave 0x50 --access-address 0x10 --data DEADBEEF`.
4. Enter read length `4` and click **Read** to inspect and save the read data.
5. For raw direct transfers set access address length to `0`; to use STOP+START disable the Repeated START option;
   on a multi-channel device enter `2` in Index (passed to the device only, never to the slave).

### 6.8 Target checksum (extension command, device support required)

1. Confirm the device firmware supports the target checksum extension (otherwise a not-supported error is shown).
2. Open **Extensions → Target Checksum** with Timeout `3000` and Device index `0` (defaults).
3. Click **Read Target Checksum** and inspect the 8-digit hex checksum and 4 little-endian bytes in the result area.
4. CLI equivalent: `extension target-checksum --timeout 3000 --index 0`.

### 6.9 Barcode start (extension scenario)

1. Load a valid project and complete any required setup on the Offline Programming page.
2. Open **Extensions → Barcode Start**, enter the barcode value (or decode an image with Browse), barcode type, programming mode, and write address (for example `0x08001000`).
3. Click **Start with barcode** and confirm; watch the offline status/progress. CLI equivalent: `extension offline-start-with-barcode --code 1234567890 --address 0x08001000 -y`.

### 6.10 Extension actions (extension commands, device support required)

1. Confirm the device firmware supports the target action extensions (otherwise a not-supported error is shown).
2. Open **Extensions → Extension Actions** with Timeout `3000` and Device index `0` (defaults).
3. Click **PowerOnReset**; the status line shows `PowerOnReset complete: timeout=3000 ms, index=0` (CLI equivalent:
   `extension power-on-reset --timeout 3000 --index 0`).
4. Set Mode (for example `0`) and click **Enter Test Mode**; the status line shows
   `Enter test mode complete: mode=0, timeout=3000 ms, index=0`.
5. Set Bus (default `0` = I2C) and SCL pulses (default `9`) and click **Recover Bus**; the status line shows
   `Bus recover complete: bus=0, scl-pulses=9, timeout=3000 ms, index=0`.
6. Combine the actions with I2C pass-through and target checksum in the order required by the chip datasheet for
   online programming, data reading and verification.

## 7. FAQ

| Symptom | Action |
| --- | --- |
| Shared library not found | Run the platform build script or set `POWERWRITER_AT_LIB` |
| Device not found | Check `list`, AT mode and the USB driver |
| `0x21` Invalid offline project OEM | Project OEM/model/firmware mismatch; export again with the official tool |
| `0x24` Offline project is disabled | Load a valid project again |
| `0x09` Target chip not connected | Check target power/wiring and run `connect` again |
| `project-switch` times out | Some firmware does not answer this command |
| No response after baud-rate switch | Reopen the port at the new baud rate |
| Encrypted session times out | Confirm encryption is enabled and key/IV match |
| `--image` fails | Install OpenCV or use `--code` |
| I2C reports NotSupported | Device/firmware does not implement extension commands 501/502, or 10-bit addressing/Repeated START/requested clock is unsupported; confirm with technical support |
| I2C reports AddressNack / AccessNack / DataNack | Check the slave address (unshifted), wiring/pull-ups, access-address prefix length and whether the slave is ready |
| I2C reports timeout | Check whether the slave holds the bus/clock-stretches too long or the bus is busy; increase `--timeout` if needed (max 60000 ms) |
| I2C write length or data-file error | At most 256 bytes per transfer; `--length` cannot exceed the input; `--data` and `-f` are mutually exclusive |
| Extension sub-tab buttons disabled | The device is not connected or is busy; connect and wait for the current operation to finish |
| Cannot find I2C pass-through, Target Checksum or Extension Actions | They are under the **Extensions** category sub-tabs (I2C Pass-through / Target Checksum / Extension Actions / Barcode Start) |
| Cannot find barcode start | Barcode start moved from Offline Programming to **Extensions → Barcode Start** |
| Target checksum reports NotSupported | The device/firmware does not implement extension commands 503/504, or the target/chip does not support that checksum method; contact technical support |
| Target checksum reports Failed / Timeout | Check target connection and power; the checksum may be computed by the programmer or target chip, so increase Timeout if needed (default 3000 ms, max 120000 ms) |
| Target checksum reports InvalidParameter | Check Timeout (0..120000) and Index (0..0xFFFFFFFF); firmware policy may also reject a specific Index with invalid-parameter/not-supported |
| Target Checksum page buttons disabled | The device is not connected or is busy; connect and wait for the current operation to finish |
| Target actions report NotSupported | The device/firmware does not implement extension commands 505..510, or the Mode/Bus requested by Enter Test Mode / Recover Bus is unsupported; contact technical support |
| Target actions report Failed / Timeout | Check target power, reset and bus wiring; increase Timeout if needed (default 3000 ms, max 120000 ms); for Recover Bus timeouts check whether SCL/SDA are held low |
| Target actions report InvalidParameter | Check Timeout 0..120000, Index 0..0xFFFFFFFF and SCL pulses 0..255; firmware policy may also reject a specific Index with invalid-parameter/not-supported |
| Extension Actions page buttons disabled | The device is not connected or is busy; connect and wait for the current operation to finish |
| I2C `index` parameter error | Index/`--index` must be in `0..0xFFFFFFFF` (CLI error `I2C index must be 0..0xFFFFFFFF`); it is passed to the device only and never sent to the I2C slave |

## 8. Safety

- Erase, write, OptionByte and offline programming modify the target; back up first.
- I2C writes take effect on the bus immediately (including one-time-programmable areas); confirm the
  device supports the extension and verify the slave address and data before writing.
- Barcode addresses must avoid the interrupt vector table and firmware region; never use
  `0x08000000`.
- Keep AES keys and IVs out of scripts and repositories.
- Do not use the test transport in production.

## 9. Version and support

- Version: 1.0.0
- Documentation: <https://docs.powerwriter.com>
- Support: <https://www.powerwriter.com>
- Author: cshsoft (csh@icworkshop.com)
- Repository: GitHub / Gitee `openpowerwriter/PowerWriter_AT_Command`
