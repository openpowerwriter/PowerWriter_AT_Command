# Browser Support and Permission Guide

> [!IMPORTANT]
> PowerWriter AT is disabled by default. Before using this tool, open the PowerWriter client software and enable AT under **Settings → Device Preferences**. Otherwise, the device may not be discovered or the AT serial connection cannot be established.

## Supported desktop browsers

| Browser | Minimum version | Web Serial |
| --- | --- | --- |
| Google Chrome | 89 | Yes |
| Microsoft Edge | 89 | Yes |
| Opera | 75 | Yes |
| Firefox | — | No |
| Safari | — | No |

PowerWriter AT Web uses `navigator.serial`, which is currently implemented by Chromium-based desktop browsers. Firefox and Safari do not expose Web Serial to ordinary web pages.

## Required page context

Web Serial is only available in a secure context:

- `https://` origin, or
- `http://localhost`, `http://127.0.0.1`, `http://[::1]`.

A page opened via `file://` is not a supported deployment. Use a small static server locally, or host the built `dist/` on an HTTPS site.

## Permission model

1. The first connection must call `navigator.serial.requestPort()` from a user gesture.
2. The browser shows a device chooser; the user selects the PowerWriter port.
3. The origin receives permission for that port. `navigator.serial.getPorts()` can then list it on later visits.
4. If the user revokes the permission or clears site data, the chooser must be used again.
5. Auto-connect is attempted only when exactly one previously authorized port is available and the session is not encrypted. Encrypted sessions require the key and IV to be entered again after a page reload.

## One port, one application

A serial port can only be open in one place at a time. Close the native PowerWriter GUI/CLI, terminal programs, and other browser tabs before connecting the web client.

## Why a WebUSB implementation is not used

The current PowerWriter AT USB endpoint is USB-CDC. Desktop operating systems normally bind the CDC-ACM driver to that interface, which makes direct WebUSB `claimInterface()` unreliable across Windows, Linux, and macOS. Web Serial is designed for this CDC use case and works with the existing firmware.

## Unsupported browser page

The app checks:

- `navigator.serial` availability;
- Chromium browser family and version;
- secure context;
- Web Serial presence.

When unsupported, it shows the detected browser, the reason, links to Chrome and Edge, and a copy-URL action so the user can reopen the page in a supported browser.
