# PowerWriter AT Web User Manual

> [!IMPORTANT]
> PowerWriter AT is disabled by default. Before using this tool, open the PowerWriter client software and enable AT under **Settings → Device Preferences**. Otherwise, the device may not be discovered or the AT serial connection cannot be established.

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
- **Offline Programming**: project information/load/disable, offline start/status, project switch, barcode start.
- **Broadcast**: text or hex data, direction, full-frame option, wait for response.
- **Sample Workflow**: safe and destructive full workflows with batch settings.

## Log
The log dock is fixed at the bottom of the right content area and stays visible while switching pages. It follows the Python GUI format `[time] [level] message` and colors each line by level: debug gray, info text color, warning orange, and error red. New entries scroll into view automatically. The toolbar can show communication frames, save the visible log, or clear it. When communication frames are shown, TX/RX entries include the complete raw frame bytes in hexadecimal for PLC or other binary-sequence integrations.

## Important limitations

- Chromium desktop only.
- The first connection requires explicit user authorization.
- Closing or reloading the page stops the current operation.
- The browser and a native GUI/CLI cannot use the same serial port simultaneously.
- Multiple devices with the same VID/PID require user selection.
- Destructive operations must be confirmed.

## Demo mode

Open `?demo=1` to connect a built-in simulated device. Demo mode verifies the UI and protocol flow but is not a hardware test.

## Build and test

```bash
npm install
npm run dev
npm test
npm run build
```

See `docs/BROWSER_SUPPORT.md` and `docs/PROTOCOL_PORT.md` for details.
