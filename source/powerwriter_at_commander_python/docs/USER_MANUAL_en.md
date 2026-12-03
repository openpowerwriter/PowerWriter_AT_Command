# PowerWriter AT Commander (Python) User Manual

> [!IMPORTANT]
> PowerWriter AT is disabled by default. Before using this tool, open the PowerWriter client software and enable AT under **Settings → Device Preferences**. Otherwise, the device may not be discovered or the AT serial connection cannot be established.

> Version 1.0.0. The Windows / Linux / macOS native C++ CLIs and the C# CLI follow the
> same command behavior. Platform-specific notes are in each directory's README and in
> [CLI Reference](../../../doc/CLI_REFERENCE.md).

## 1. Overview

- **CLI**: subcommand style and C++-style flat flags covering information, configuration,
  online read/write/erase, OptionByte, reset, offline projects, barcode start, broadcast,
  factory tests and the sample workflow.
- **GUI**: device information, configuration, online operations, offline programming,
  broadcast, sample workflow and logs.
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
| Offline | `project-info`, `project-load`, `project-disable`, `offline-start`, `offline-start-with-barcode` (alias `barcode-start`), `offline-status`, `project-switch` |
| Other | `broadcast`, `factory-sram`, `factory-flash`, `benchmark` |

See [CLI Reference](../../../doc/CLI_REFERENCE.md) for the complete parameter contract.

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
python powerwriter_at_cli.py --port COM23 barcode-start \
  --code 1234567890 --address 0x08001000 -y
```

### 4.5 C++-style flat flags

```bash
python powerwriter_at_cli.py --port COM23 -info
python powerwriter_at_cli.py --port COM23 -read -addr 0x08000000 -s 16
python powerwriter_at_cli.py --port COM23 -write -addr 0x08001000 -f app.bin
python powerwriter_at_cli.py --port COM23 -prj-ld -f project.pkg
python powerwriter_at_cli.py --port COM23 -start
python powerwriter_at_cli.py --port COM23 -bcst -data hello -dir usbtouart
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
| Offline Programming | project info, load, disable, start, status, switch, barcode start |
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

## 8. Safety

- Erase, write, OptionByte and offline programming modify the target; back up first.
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
