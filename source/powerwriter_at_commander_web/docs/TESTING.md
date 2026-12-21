# Test and Release Checklist

## Automated checks

```bash
cd source/powerwriter_at_commander_web
npm ci
npm run typecheck
npm test
npm run build
```

Current automated coverage (117 tests):

- CRC32 standard check value.
- AES-128 FIPS-197 block vector and CBC round-trip.
- Frame encode/decode with and without AES.
- Frame fragmentation and bad CRC rejection.
- Golden frames captured from a real device.
- Raw TX/RX frame bytes included in the communication-frame debug log.
- Memory dump formatting with a 32-bit address column, 16 bytes per line, and an ASCII column.
- I2C extension command 501/502 codec (36-byte request header with device-side `m_index` at offset 32),
  `index` range validation/defaulting and non-forwarding to simulated slaves, status/error mapping and
  mock-device transfers (plaintext and encrypted), plus I2C page render smoke test.
- Target checksum extension command 503/504 codec (fixed 8-byte request/response), default timeout 3000 ms
  and max 120000 ms / index 0..0xFFFFFFFF validation, status/error mapping (including old firmware
  `ATErrorCmd` and malformed responses), mock-device transfers (plaintext and encrypted), and Target
  Checksum panel render, defaults, gating and translation.
- Target action extension commands 505/507/509 codec (fixed 8/12/16-byte requests and fixed 8-byte
  response), default timeout 3000 ms and max 120000 ms / index 0..0xFFFFFFFF / mode / bus / SCL-pulse
  validation, status/error mapping (including old firmware `ATErrorCmd` and malformed responses),
  mock-device transfers for PowerOnReset, EnterTestMode and BusRecover (plaintext and encrypted), and
  Extension Actions panel render, defaults, gating and zh-CN translations.
- Extensions category navigation and deep links (`?tab=extensions&ext=i2c|checksum|actions|barcode`,
  legacy `?tab=i2c` / `?tab=checksum` aliases), ExtensionsPanel sub-tab rendering, barcode start moved
  from OfflinePanel to the Extensions category, and zh-CN extension/barcode/action labels.
- High-level client against the mock device: information, configuration, online operations, project loading, encrypted session, broadcast.
- Project-name UTF-8/GBK selection.
- Browser support detection for Chromium, Firefox, missing Web Serial, and old Chromium versions.
- Theme selection: URL override, saved preference precedence, toggle persistence, and listener notification.
- PowerWriter USB VID/PID filtering for authorized ports (`0D28:0204`, `0483:574E`) with an all-ports fallback for unknown models.
- Web-only translation overlay loading, including precedence for shared Python GUI strings.

## UI smoke test

1. Start `npm run dev` or `npm run preview`.
2. Open `http://localhost:<port>/`.
3. Verify the browser support page behavior in Firefox/Safari.
4. In Chrome/Edge, open `?demo=1`.
5. Check Device Info, configuration, read ID, online operations, offline project panel (no barcode
   start card), **Extensions** category (sub-tabs I2C Pass-through, Target Checksum, Extension Actions, Barcode Start),
   broadcast, sample workflow, language switch, theme switch, custom dropdown keyboard/click behavior,
   custom scrollbars in both themes, log dock visibility, log auto-scroll, log coloring, and log save.
   - I2C Pass-through sub-tab: warning banner, shared parameters including device-side Index
     0..0xFFFFFFFF, hex/file write, read dump and save, disabled state when disconnected; Index is sent to
     the device only and shown in logs/status without being written to the I2C slave.
   - Target Checksum sub-tab: warning banner, default Timeout 3000 ms and Index 0, validation errors, read
     result shown as `0xXXXXXXXX` and little-endian 4-byte value, disabled state when disconnected/busy.
   - Extension Actions sub-tab: warning banner, default Timeout 3000 ms / Index 0, PowerOnReset, Enter Test
     Mode (Mode default 0), Bus Recover (Bus default 0 = I2C, SCL pulses default 9), validation errors,
     result/failure status, disabled state when disconnected/busy.
   - Barcode Start sub-tab: barcode value/image decode, type/programming/address controls, alignment fields,
     preview, start button gating, and offline status/progress after start.
   - Deep links: `?tab=extensions&ext=i2c|checksum|actions|barcode`, plus legacy `?tab=i2c` and `?tab=checksum`.
6. Verify unsafe browser contexts (for example `file://`) are rejected with guidance.

The demo transport only validates UI/protocol behavior; it is not hardware validation. Real I2C
pass-through behavior (extension commands 501/502), target checksum reading (extension commands
503/504) and target actions (extension commands 505..510) must be validated on a real device
supporting the extensions; not all PowerWriter devices/firmware support them.

## Hardware regression matrix

Run on every release with at least:

| Device | USB-CDC | UART | Encryption | Offline project |
| --- | --- | --- | --- | --- |
| PW200 | Required | Required | Required | Required |
| PW300 | Required | Required | Required | Required |
| PWX1 | Required | Firmware-dependent | Required | Required |
| PWLINK2 / Lite | Verify unsupported | Verify unsupported | — | — |
| PW400 | Verify unsupported | Verify unsupported | — | — |

For each connection test:

1. First authorization and chooser.
2. Page reload auto-reconnect for one authorized plaintext device.
3. Device unplug/replug handling.
4. Info/config read.
5. Target connect/status/ID.
6. Read/write/verify on a safe test address.
7. Full erase and sector erase on a disposable target.
8. OptionByte read/write.
9. Project load, project info, offline start, status polling.
10. Barcode start with manual value and image decode.
11. Broadcast with/without response.
12. Encrypted session, wrong key rejection, and reload behavior.
13. Serial port occupied by the native GUI/CLI (expected failure).

## Before publishing

- Confirm the static site is served over HTTPS or localhost.
- Check the target browser minimum versions.
- Verify no debug logs or test data contain customer secrets.
- Verify no `.pkg` or firmware test files are committed accidentally.
- Keep the C core golden-frame tests in sync when the protocol changes.
