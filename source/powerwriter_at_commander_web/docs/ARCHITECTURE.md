# Architecture

```text
React GUI / Web UI
        │
PowerWriterClient (command queue, timeout, chunking)
        │
Frame codec / CRC32 / AES-128-CBC / streaming parser
        │
AtTransport
  ├── WebSerialTransport → USB-CDC / UART
  └── MockDeviceTransport → tests and ?demo=1
```

## Layers

- `src/core/constants.ts`: command IDs (including the I2C pass-through extension 501/502 and its
  flags/status/error codes, the target checksum extension 503/504 with its status/error codes and
  timeout/index limits, and the target action extensions 505..510 with `E_ATTargetActionStatus` and
  timeout/index/mode/bus/SCL-pulse limits), limits, reset/config/broadcast enums.
- `src/core/protocol.ts`: frame encode/decode, command property codecs (including the variable-size
  I2C request — 36-byte header with device-side `m_index` plus write data — and fixed 268-byte I2C
  response, fixed 8-byte target checksum request/response, and fixed 8/12/16-byte target action
  requests with the fixed 8-byte action response), parser.
- `src/core/client.ts`: high-level API and serialized command queue, including I2C write/read options
  with the device-side `index` (0..0xFFFFFFFF, default 0, passed to PowerWriter firmware only),
  `targetReadChecksum()` with timeout (0..120000 ms, 0 = device default 3000 ms) and device-side `index`,
  and `targetPowerOnReset()`, `targetEnterTestMode()`, `busRecover()` with the same timeout/index rules
  plus mode/bus/SCL-pulse options.
- `src/tabs.ts`: main workspace tabs, the **Extensions** category sub-tabs (I2C Pass-through,
  Target Checksum, Extension Actions, Barcode Start), and deep-link resolution including legacy
  `?tab=i2c` / `?tab=checksum` aliases and `?tab=extensions&ext=actions`.
- `src/transport/webSerial.ts`: Web Serial wrapper, permission list, reconnect events.
- `src/transport/mock.ts`: in-memory device for regression tests and demo mode, including configurable
  target checksum value/status (`checksum` option), target action status/support (`actions` option),
  and an unsupported mode that replies `ATErrorCmd`.
- `src/transport/mockI2c.ts`: simulated I2C bus and slaves (Renesas RRW30100 at 0x49 and a generic
  256-byte register slave at 0x50). The bus validates requests, records `index` in its device-side
  trace, and never forwards it to the I2C slave byte stream.
- `src/components/`: GUI pages matching the Python GUI feature groups, including
  `ExtensionsPanel.tsx` (extension category sub-tab switcher), `I2CPanel.tsx`,
  `TargetChecksumPanel.tsx`, `ExtensionActionsPanel.tsx`, and `BarcodeStartPanel.tsx`
  (moved from `OfflinePanel.tsx`).
- `src/theme.ts`: dark/light theme state, `data-theme` application, storage, and URL override.
- `src/i18n.ts`: English source keys, curated Simplified Chinese, runtime loading of the Python GUI language JSON files (48 locales), and web-only overlays from `public/i18n/web/`. Any string without a translation falls back to English.

## Appearance

`src/theme.ts` applies `data-theme` to the root element. Theme selection uses the saved value first, then `prefers-color-scheme`; `?theme=light` or `?theme=dark` overrides both for demos and screenshots. `src/styles.css` defines the dark palette as the base custom properties and remaps them under `:root[data-theme='light']`.

## Command serialization

The C core blocks while waiting for one response. The browser client uses a promise queue so only one command is in flight. Each command has a timeout and exactly one pending response. Long operations such as project loading and memory writes send multiple commands, each of which completes before the next starts.

## Lifecycle

1. User clicks **Scan and authorize device**.
2. `navigator.serial.requestPort()` opens the browser chooser.
3. `WebSerialTransport` opens the port and starts a read loop.
4. `FrameParser` reassembles `PWAT` frames and resolves the pending command.
5. On disconnect, the UI closes the client and marks the connection as lost.
6. On a later page load, `getPorts()` returns previously authorized ports; one authorized port can be auto-connected.

## Security boundaries

- The browser is the only trust boundary for serial permission.
- No backend receives device data.
- Destructive UI operations require confirmation.
- Project files and firmware files are read through the browser file picker; the page has no arbitrary filesystem access.
- AES key/IV are held in memory only and are not persisted by the app.
