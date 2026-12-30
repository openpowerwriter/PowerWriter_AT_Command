# PowerWriter AT Web User Manual

> [!IMPORTANT]
> PowerWriter AT is disabled by default. Before using this tool, open the PowerWriter client software and enable AT under **Settings → Device Preferences**. Otherwise, the device may not be discovered or the AT serial connection cannot be established.

> [!WARNING]
> Extension command for specific chips only. I2C pass-through is available only on PowerWriter devices with specific custom firmware for specific custom chips; confirm support with technical support before use. It is not guaranteed on all devices.
>
> Target checksum reading is available only on PowerWriter devices with specific custom firmware for specific custom chips; confirm support with technical support before use. It is not guaranteed on all devices.
>
> Target action commands (PowerOnReset / EnterTestMode / BusRecover) are available only on PowerWriter devices with specific custom firmware for specific custom chips; confirm support with technical support before use. It is not guaranteed on all devices.

PowerWriter AT Web is a browser client for the PowerWriter® AT interface. It uses the Web Serial API and does not require Python, .NET, or a local service.

## Browser support

| Browser | Minimum version |
| --- | --- |
| Google Chrome | 89 |
| Microsoft Edge | 89 |
| Opera | 75 |

Firefox, Safari, iOS, and iPadOS do not support Web Serial. The page must be served over HTTPS or localhost. Opening a local `.html` file directly is not supported.

When the environment is unsupported, the page shows the detected browser, the specific reason, and download links for Chrome and Edge:

![Unsupported browser guidance](images/unsupported-browser.png)

## Language and theme

The bottom of the left sidebar provides a 48-language selector matching the Python GUI. Translations reuse the Python GUI `i18n/*.json` files, and web-only strings are supplied by language overlays under `public/i18n/web/`. Switching a language refreshes the interface automatically; any key still without a translation falls back to English.

The theme button next to the language selector switches between dark and light themes. The first visit follows the operating system preference; the choice is stored in the browser and reused on later visits. Add `?theme=light` or `?theme=dark` to the URL to override the theme temporarily.

![Dark theme](images/web-ui-dark.png)

## Encryption

Enable **AES128-CBC encryption** before connecting and enter the device Key/IV (32 hex digits each). The inputs accept exactly 32 hexadecimal characters; invalid characters or incomplete values are highlighted live and disable **OK**. Closing the dialog without a valid pair automatically turns off encrypted communication and restores the connection buttons. The key and IV are kept in memory only. After a page reload the encryption mode stays selected and the page prompts for the Key/IV again; the plaintext auto-reconnect attempt is skipped.

## First connection

1. Enable AT mode in the PowerWriter device preferences.2. Connect the device over USB.
3. Open the page and click **Scan and authorize device**.
4. Select the PowerWriter port in the browser chooser.
5. The connection bar shows **Connected**.

The first permission requires a user gesture. The browser remembers authorized ports per origin and browser profile. Later visits can auto-connect when exactly one authorized PowerWriter device is present. Each new device must be authorized once through **Scan and authorize device**; the browser never enumerates unauthorized serial ports. After both devices with the same VID/PID are authorized, both appear in the port list.

Auto reconnect also retries after a physical replug. With multiple authorized devices it prefers the last used port and falls back to the other authorized ports if that one is unavailable. For an encrypted device, the Key/IV must still be present in the page; re-enter them after a reload.

**PowerWriter only** prefers the supported PowerWriter USB IDs: `0D28:0204` (PW200/PW300/PWX1/PWLINK2) and `0483:574E` (dual-serial PowerWriter models). If no known ID is detected, it falls back to all authorized serial ports. The browser chooser is not filtered, so new or unknown models can still be authorized.

## Main pages

- **Device Info**: model, SN, hardware, bootloader, interface firmware.
- **Device Config**: erase mode, VEXT, clock, buzzer, OptionByte update, debounce, output control, reset pin, AT baud rate.
- **Online Operations**: target connect/status/ID, reset, erase, read/write memory, OptionByte, factory firmware. Memory reads use an address / 16-byte-per-line / ASCII dump, display the first 64 KiB, and can be saved as `.bin` for the full content.
- **Offline Programming**: project information/load/disable, offline start/status, project switch (barcode start moved to Extensions). Project info shows active/size/CRC32 on legacy firmware and also project name, readback state, option-byte checksum, firmware count, total checksum and a firmware table (index, name, address, size, CRC32, checksum) on new firmware. The table has a fixed maximum height with vertical and horizontal scrolling; long names wrap inside the name column instead of stretching the page.
- **Broadcast**: text or hex data, direction, full-frame option, wait for response.
- **Extensions**: custom/extension category with four sub-tabs: **I2C Pass-through** (warning banner, shared
  parameters including device-side Index, hex input, binary file loading, hex dump buffer and binary save),
  **Target Checksum** (warning banner, Timeout default 3000 ms / max 120000 ms and device-side Index,
  4-byte result), **Extension Actions** (warning banner, Timeout/Index, PowerOnReset, Enter Test Mode with
  Mode, Bus Recover with Bus/SCL pulses), and **Barcode Start** (barcode value/image decode, type, programming,
  address, alignment, preview, start and offline status).
- **Sample Workflow**: safe and destructive full workflows with batch settings.

## I2C pass-through (extension command)

> [!WARNING]
> Extension command for specific chips only. I2C pass-through is available only on PowerWriter devices with specific custom firmware for specific custom chips; confirm support with technical support before use. It is not guaranteed on all devices.

The left sidebar includes an **Extensions** category with four sub-tabs: **I2C Pass-through**, **Target Checksum**, **Extension Actions**, and **Barcode Start**. This is the **Extensions → I2C Pass-through** sub-tab. Deep links are supported: `?tab=extensions&ext=i2c` opens it directly; the legacy `?tab=i2c` link remains an alias (for example `https://<site>/?tab=extensions&ext=i2c`; it can be combined with `?demo=1`, `?theme=dark`, etc.).

A fixed warning banner at the top of the page states the extension restriction. Confirm that the PowerWriter
device firmware supports extension commands 501/502 before use; unsupported devices report NotSupported.

Page layout (one unified read/write page):

- **Shared parameters**: slave address (unshifted, decimal or `0x` hex), 10-bit address, access address,
  access address length (0..4), clock kHz (default 100, max 3400; 0 selects the device default), timeout ms (default 1000, max
  60000), Index (0..0xFFFFFFFF, default 0, decimal or `0x` hex), and the Repeated START option for reads
  (enabled by default; disable for STOP + START).
- **Index**: a device-side auxiliary value passed to PowerWriter firmware only (for example a channel
  index on a one-to-many / multi-channel programmer; device-defined semantics; default 0). It is not
  sent to the I2C slave and does not change the I2C transaction. Firmware that does not use it ignores
  it. The same value is used for Write and Read; out-of-range values are rejected with a parameter error.
- **Write area**: hex data input, read-only **Write buffer**, load binary file, optional write length, **Write** button.
  The write buffer uses the same address / hex / ASCII dump format as the read output and shows a sliding 256-byte
  page window (browse with the `<` / `>` buttons or the slider; the address column shows the current page offset in
  the full input). Large files stay in memory and only the current page is rendered.
  Direct hex input is limited to 256 bytes per write. When writing a loaded file, data is sent in 256-byte pages in
  order with the same I2C parameters for every page; the last page sends only the actual remaining bytes. Leave the
  write length empty to send the whole loaded file, or enter 0..file size to send that many leading bytes.
  Direct input and file load replace each other as the active data source. With no write data: access address length
  1 (default) writes the access-address prefix only; access address length 0 performs an address probe.
- **Read area**: read length (1..256), **Read** button, hex dump buffer (address / hex / ASCII columns),
  and a button to save the read data as a binary file.
- **File load/save**: binary files are loaded through the browser file picker (the page has no arbitrary
  filesystem access); saving read data downloads a binary file.
- **Gating and errors**: read/write controls are disabled while disconnected or busy; invalid parameters,
  NACK, timeout, bus error and not-supported failures are reported in the UI and logged; enable
  communication-frame logging to see raw TX/RX frame bytes.

Typical steps:

1. Connect a device whose firmware supports the I2C pass-through extension (or open `?demo=1` to exercise
   the UI and protocol flow with the built-in simulated device).
2. Open **Extensions → I2C Pass-through** (or open the page with `?tab=extensions&ext=i2c`; legacy `?tab=i2c` is also accepted) and read the warning banner.
3. Fill in the shared parameters (for example slave `0x50`, access address `0x10`, access address length `1`, index `0`).
4. Write: enter hex data (for example `DEADBEEF`) or load a binary file, optionally set the write length,
   and click **Write**.
5. Read: enter a read length and click **Read**, inspect the dump buffer, and save it as a `.bin` file if
   needed.

Example: write 4 bytes and read them back

1. On the **Extensions → I2C Pass-through** sub-tab set slave `0x50`, access address `0x10`, access address length `1`.
2. Enter `DEADBEEF` and click **Write**; the log shows write completion.
3. Set read length `4` and click **Read**; the dump shows `DE AA BE EF` and the ASCII column.
4. Click save to download the read data as a binary file; for raw direct transfers set access address length to `0`.

Limitations and notes:

- One protocol transfer (one 501 command) carries at most 256 bytes (up to 4 access-address prefix bytes plus 256
  data bytes). The page splits a loaded file into 256-byte pages automatically and sends the last page with its actual
  remaining length; each page reuses the same I2C parameters and does not auto-increment the access address. Direct
  hex input and read operations still send a single 256-byte transfer and do not split automatically.
- Writes take effect on the I2C bus immediately with no confirmation.
- `Index` is device-side metadata for the PowerWriter firmware; it is never transmitted to the I2C slave.
- Only specific devices/firmware support the extension; not guaranteed on all devices.
- Demo/mock mode (`?demo=1`) and automated tests only verify the UI and protocol flow and are not hardware
  validation; real I2C bus behavior must be validated on a real device that supports the extension.

## Extension actions (extension commands)

> [!WARNING]
> Target action commands (PowerOnReset / EnterTestMode / BusRecover) are available only on PowerWriter devices with specific custom firmware for specific custom chips; confirm support with technical support before use. It is not guaranteed on all devices.

This is the **Extensions → Extension Actions** sub-tab. Deep link: `?tab=extensions&ext=actions`
(can be combined with `?demo=1`, `?theme=dark`, etc.).

A fixed warning banner at the top of the page states the extension restriction. Confirm that the
PowerWriter device firmware supports extension commands 505..510 before use; unsupported devices report
NotSupported. Target actions provide generic board-level capabilities only and contain no chip-specific
register sequences; combined with **I2C Pass-through** and **Target Checksum** they support online
programming, data reading and verification flows for custom target chips.

Page layout:

- **Action parameters**:
  - **Timeout (ms)**: device-side action timeout, default `3000`, range `0..120000` (2 minutes); `0` selects
    the device default (3000 ms).
  - **Index**: device-side auxiliary/channel index, default `0`, range `0..0xFFFFFFFF` (decimal or `0x` hex).
    Passed to PowerWriter firmware only, never sent to the target chip and not echoed in the response.
- **PowerOnReset** card: executes one board-level PowerOnReset sequence (power off → power on → reset release
  → settle) using board defaults.
- **Enter Test Mode** card: **Mode** field (default `0`, range `0..0xFFFFFFFF`; `0` = firmware default test
  mode, other values are device-defined; invalid values show `Mode must be 0..0xFFFFFFFF`) and button.
- **Bus Recover** card: **Bus** field (default `0`, range `0..0xFFFFFFFF`; `0` = default I2C bus) and
  **SCL pulses** field (default `9`, range `0..255`; `0` selects the device default 9, explicit range
  1..255), plus button.
- **Action result**: shows running/completion information (including effective timeout and Index, plus
  effective SCL pulses for Bus Recover) or the failure reason.
- **Gating and errors**: all three action buttons are disabled while disconnected or busy; invalid parameters
  show inline errors and disable the affected button; invalid parameter, timeout, busy, not supported and
  action failure errors appear in the UI and are logged.

Typical steps:

1. Connect a device whose firmware supports the target action extensions (or open `?demo=1` to exercise the
   UI and protocol flow with the built-in simulated device).
2. Open **Extensions → Extension Actions** (or `?tab=extensions&ext=actions`) and read the warning banner.
3. Confirm or edit Timeout (default `3000` ms, max `120000` ms; `0` selects the device default) and Index
   (default `0`).
4. Click **PowerOnReset**, **Enter Test Mode** (fill Mode) or **Recover Bus** (fill Bus and SCL pulses) as
   needed and check **Action result** and the log entries.
5. On failure, use the page error and log entries to diagnose invalid parameter, timeout, busy, not
   supported or action failure.

Limitations and notes:

- Default timeout 3000 ms, max 120000 ms; host wait time is `5000 + effective timeout` ms (default 8000 ms,
  max 125000 ms).
- Index is device-side metadata for PowerWriter firmware only; it is never sent to the target chip. Valid
  range: 0..0xFFFFFFFF.
- Actions change target power, reset, test-mode or bus state; confirm board-level safety conditions before
  running them.
- Only specific devices/firmware support the extensions; not guaranteed on all devices.
- Demo/mock mode (`?demo=1`) and automated tests only verify the UI and protocol flow and are not hardware
  validation; real target flows must be validated on a real device that supports the extensions.

## Target checksum (extension command)

> [!WARNING]
> Target checksum reading is available only on PowerWriter devices with specific custom firmware for specific custom chips; confirm support with technical support before use. It is not guaranteed on all devices.

This is the **Extensions → Target Checksum** sub-tab. Deep links are supported: `?tab=extensions&ext=checksum` opens it directly; the legacy `?tab=checksum` link remains an alias (for example `https://<site>/?tab=extensions&ext=checksum`; it can be combined with `?demo=1`, `?theme=dark`, etc.).

A fixed warning banner at the top of the page states the extension restriction. Confirm that the PowerWriter
device firmware supports extension commands 503/504 before use; unsupported devices report NotSupported.
The page reads the target chip's **4-byte checksum value**. The checksum algorithm/source is defined by the
device firmware and target chip (for example CRC32 or a vendor-defined checksum); the protocol does not fix it.

Page layout:

- **Timeout (ms)**: device-side operation timeout, default `3000`, range `0..120000` (2 minutes); `0` selects
  the device default (3000 ms). The programmer or target chip may compute the checksum, so a longer timeout
  can be selected when needed.
- **Index**: device-side auxiliary/channel index, default `0`, range `0..0xFFFFFFFF` (decimal or `0x` hex).
  Passed to PowerWriter firmware only (for example a channel index on a multi-channel programmer;
  device-defined semantics), never sent to the target chip, and does not change the checksum algorithm.
  Out-of-range values show `Index must be 0..0xFFFFFFFF`.
- **Read Target Checksum**: read button; disabled while disconnected, busy, or while parameters are invalid.
- **Checksum result**: **Checksum value** shows 8 uppercase hexadecimal digits (for example `0xA1B2C3D4`);
  shows `-` before reading or on failure. **4-byte value (little-endian)** shows the 4 bytes in protocol
  little-endian order (for example `D4 C3 B2 A1`).
- **Status and errors**: invalid parameters, timeout, busy, not supported, target read/computation failure
  or malformed responses appear in the UI and are logged (including the error code and target checksum
  status); enable communication-frame logging to see raw TX/RX frame bytes.

Typical steps:

1. Connect a device whose firmware supports the target checksum extension (or open `?demo=1` to exercise
   the UI and protocol flow with the built-in simulated device).
2. Open **Extensions → Target Checksum** (or open the page with `?tab=extensions&ext=checksum`; legacy `?tab=checksum` is also accepted) and read the warning banner.
3. Confirm or edit Timeout (default `3000` ms, max `120000` ms; `0` selects the device default) and Index
   (default `0`).
4. Click **Read Target Checksum** and wait for the 4-byte checksum value and little-endian byte display.
5. On failure, use the page error and log entries to diagnose invalid parameter, timeout, busy, not
   supported, or target read/computation failure.

Limitations and notes:

- The checksum is a 4-byte unsigned 32-bit value (0..0xFFFFFFFF), shown as 8 uppercase hexadecimal digits;
  it is carried as a little-endian uint32 on the wire.
- Default timeout 3000 ms, max 120000 ms; host wait time is `5000 + effective timeout` ms (default 8000 ms,
  max 125000 ms).
- Index is device-side metadata for PowerWriter firmware only; it is never sent to the target chip and the
  response does not echo it.
- Only specific devices/firmware support the extension; not guaranteed on all devices.
- Demo/mock mode (`?demo=1`) and automated tests only verify the UI and protocol flow and are not hardware
  validation; real target-chip checksum reading must be validated on a real device that supports the
  extension.

## Barcode start (extension scenario)

Barcode start was moved from the **Offline Programming** page to the **Extensions → Barcode Start** sub-tab.
Deep link: `?tab=extensions&ext=barcode` (can be combined with `?demo=1`, `?theme=dark`, etc.).

Page layout:

- **Barcode value**: enter the barcode text; **Browse** selects an image and decodes a QR/barcode (uses BarcodeDetector when available, otherwise falls back to ZXing); **Clear** resets the value and preview.
- **Image preview**: shows the selected image or "No image selected".
- **Barcode type**: barcode value type (string/decimal/hexadecimal/BCD, etc.).
- **Programming**: program barcode only, or write the barcode during offline programming (default).
- **Address (required)**: barcode write address; example `0x08001000`. Verify the target memory map first and never write the interrupt vector table at `0x08000000`.
- **Enable alignment** / **Align to bytes** / **Padding byte**: optional alignment and padding settings.
- **Start with barcode**: start button; disabled while disconnected, busy, or when the barcode value is empty; a confirmation dialog is shown before starting.
- After starting, the page polls the offline status and shows progress/status text below the button.

Typical steps:

1. Confirm a valid project and required settings on the **Offline Programming** page first.
2. Open **Extensions → Barcode Start** (or `?tab=extensions&ext=barcode`).
3. Enter the barcode value or decode an image, then set the barcode type, programming mode, address, and alignment options.
4. Click **Start with barcode**, confirm, and check offline status/progress.

Limitations and notes:

- The barcode address must be confirmed by the user; never write the interrupt vector table or firmware regions.
- If image decoding fails, enter the barcode value manually.
- Demo/mock mode only verifies the UI and protocol flow; real barcode programming must be validated on real hardware.

## Log
The log dock is fixed at the bottom of the right content area and stays visible while switching pages. It follows the Python GUI format `[time] [level] message` and colors each line by level: debug gray, info text color, warning orange, and error red. New entries scroll into view automatically. The toolbar can show communication frames, save the visible log, or clear it. When communication frames are shown, TX/RX entries include the complete raw frame bytes in hexadecimal for PLC or other binary-sequence integrations.

## Important limitations

- Chromium desktop only.
- The first connection requires explicit user authorization.
- Closing or reloading the page stops the current operation.
- The browser and a native GUI/CLI cannot use the same serial port simultaneously.
- Multiple devices with the same VID/PID require user selection.
- Destructive operations must be confirmed.
- The I2C pass-through extension is available only on specific device firmware; one protocol transfer is limited to
  256 bytes, loaded files are sent automatically in 256-byte pages, direct input and reads are not split, and writes
  take effect immediately.
- Target checksum reading is an extension available only on specific device firmware; default timeout 3000 ms,
  max 120000 ms, and Index is passed to PowerWriter firmware only (never to the target chip).
- Target actions (PowerOnReset, Enter Test Mode, Bus Recover) are extensions available only on specific
  device firmware (505..510); default timeout 3000 ms, max 120000 ms, and Index is passed to PowerWriter
  firmware only (never to the target chip). Actions change target power/reset/bus state.
- The **Extensions** category contains four sub-tabs (I2C Pass-through, Target Checksum, Extension Actions,
  Barcode Start); barcode start was moved from Offline Programming, which no longer contains the barcode
  start card.

## Demo mode

Open `?demo=1` to connect a built-in simulated device. Demo mode verifies the UI and protocol flow but is not a hardware test; this also applies to the I2C Pass-through, Target Checksum, Extension Actions, and Barcode Start sub-tabs.

## Build and test

```bash
npm install
npm run dev
npm test
npm run build
```

See `docs/BROWSER_SUPPORT.md` and `docs/PROTOCOL_PORT.md` for details.
