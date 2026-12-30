# TypeScript AT Protocol Port

The web client implements the PowerWriter AT wire protocol in TypeScript instead of calling the C bridge. The C core remains the reference implementation.

> [!WARNING]
> Extension command for specific chips only. I2C pass-through is available only on PowerWriter devices with specific custom firmware for specific custom chips; confirm support with technical support before use. It is not guaranteed on all devices.
>
> Target checksum reading is available only on PowerWriter devices with specific custom firmware for specific custom chips; confirm support with technical support before use. It is not guaranteed on all devices.
>
> Target action commands (PowerOnReset / EnterTestMode / BusRecover) are available only on PowerWriter devices with specific custom firmware for specific custom chips; confirm support with technical support before use. It is not guaranteed on all devices.

## Wire format

```text
"PWAT" | uint32 frameLength | int32 command | uint32 cmdSize | property | [padding] | uint32 CRC32
```

- Multi-byte fields are little-endian.
- `frameLength` includes header, length, payload, and CRC32.
- `cmdSize` is the property length, excluding command type and command size.
- Without encryption, payload size is `8 + cmdSize`.
- With AES128-CBC, the payload is zero-padded to 16 bytes and then encrypted.
- CRC32 is calculated over the plaintext header, length, and padded payload before encryption. The receiver decrypts, then verifies CRC32.
- CRC parameters: polynomial `0x04C11DB7`, initial `0xFFFFFFFF`, final XOR `0xFFFFFFFF`, input/output reflected.

## Implemented structures

| Structure | Size | Notes |
| --- | --- | --- |
| Writer info | 64 | OEM 8, SN 32, three version fields of 8 |
| Writer config | 70 | Target names + base + offline + output control, packed |
| Target chip ID | 17 | Length byte + 16 bytes |
| Target memory | 264 | Address + size + 256-byte buffer |
| OptionByte | 1028 | Size + 1024-byte buffer |
| Project info (legacy 201) | 9 | Active + size + CRC32 |
| Blob object chunk (207) | 12 + packSize (max 268) | totalSize + sendedSize + packSize + dynamic chunk data |
| Load project | 279 | Password + size + CRC32 + 255-byte name |
| Load project send | 264 | Offset + size + 256-byte data |
| Switch project | 275 | Reload + password + 255-byte name |
| Barcode | 16 + NUL-terminated string | Type, alignment, program type, address, string |
| Broadcast | 9 + data | Keep-frame + direction + size + data |
| I2C request (501) | 36 + `m_writeLength` (max 292) | Variable payload: 9 little-endian uint32 fields (including device-side `m_index`) + `m_writeData` |
| I2C response (502) | 268 | `m_status` + `m_writeLength` + `m_readLength` + 256-byte `m_readData` |
| Target checksum request (503) | 8 | `m_timeoutMs` (0 = 3000 ms default, max 120000) + device-side `m_index` |
| Target checksum response (504) | 8 | `m_status` (`E_ATTargetChecksumStatus`) + `m_checksum` (0 on failure) |
| PowerOnReset request (505) | 8 | `m_timeoutMs` (0 = 3000 ms default, max 120000) + device-side `m_index` |
| EnterTestMode request (507) | 12 | `m_timeoutMs` + device-side `m_index` + `m_mode` (0 = firmware default test mode) |
| BusRecover request (509) | 16 | `m_timeoutMs` + device-side `m_index` + `m_bus` (0 = I2C) + `m_sclPulses` (0 = default 9, explicit 1..255) |
| Target action response (506/508/510) | 8 | `m_status` (`E_ATTargetActionStatus`) + `m_reserved` (0) |

## I2C pass-through extension commands

`ATCmdI2cTransfer = 501` (request, extension) and `ATCmdRspI2cTransfer = 502` (response, extension) forward
one standard I2C transaction. `ATCmdSleep = 500` is unchanged.

- Request property (`S_ATCmdI2cTransfer`, packed little-endian, 9 uint32 header = 36 bytes,
  `cmdSize = 36 + m_writeLength`, fixed struct size 292): `m_flags` (offset 0), `m_slaveAddress` (4,
  unshifted 7-bit 0x00..0x7F or 10-bit 0x000..0x3FF), `m_accessAddressLength` (8, 0..4),
  `m_accessAddress` (12, low `accessAddressLength` bytes sent MSB first), `m_writeLength` (16, 0..256),
  `m_readLength` (20, 0..256), `m_clockKhz` (24, 0 = 100 kHz default, max 3400), `m_timeoutMs`
  (28, 0 = 1000 ms default, max 60000), `m_index` (32, device-side auxiliary index 0..0xFFFFFFFF,
  default 0), `m_writeData[256]` (36).
- `m_index` is passed to PowerWriter firmware only and is never transmitted to the I2C slave. It is a
  device-side auxiliary parameter (for example a channel index on a multi-channel / one-to-many
  programmer; other devices may define their own semantics). Firmware that does not use the index must
  accept and ignore it. The web client validates the full unsigned 32-bit range locally and rejects
  out-of-range values with `ATErrorI2cInvalidParameter` (3004) before sending; the mock bus records it as
  device-side trace config and never forwards it to a simulated slave.
- Flags: bit0 `ATI2cFlagTenBitAddress` (0x01), bit1 `ATI2cFlagRepeatedStart` (0x02). Repeated START applies
  only when both a write phase and a read phase exist; it is ignored for direct reads with no write phase and
  for write-only transfers.
- Transaction: START + address(W) + [access-address prefix] + [write data]; if `m_readLength > 0`, either
  Repeated START or STOP + START, then address(R) + read `m_readLength` bytes + STOP; else STOP.
  No prefix and no data with `m_readLength == 0` is an address-only probe. One call transfers at most
  256 data bytes (write phase up to 4 + 256 = 260 bytes on the bus); there is no auto-chunking.
- Response property (`S_ATCmdRspI2cTransfer`, fixed 268 bytes): `m_status` (`E_ATI2cStatus` wire value),
  `m_writeLength` (ACKed request `m_writeData` bytes, access-address prefix excluded; OK = requested writeLength;
  failure = data bytes ACKed before the error), `m_readLength` (valid bytes in `m_readData`; OK = requested
  readLength; failure = partial count 0..request), `m_readData[256]` (trailing bytes zero).
  For write requests `m_readLength` is always 0.
- With AES128-CBC the request payload is rounded up to 16 bytes; parse according to `cmdSize` and ignore the
  padding (never include it in `m_writeData`). Response `cmdSize` must be exactly 268.

`E_ATI2cStatus` wire values:

| Value | Name | Meaning |
| --- | --- | --- |
| 0 | `ATI2cStatusOk` | Transfer completed successfully |
| 1 | `ATI2cStatusInvalidParameter` | Request fields out of range/inconsistent (no bus activity) |
| 2 | `ATI2cStatusAddressNack` | Slave did not ACK its address (write or read address) |
| 3 | `ATI2cStatusAccessNack` | Slave did not ACK a access-address prefix byte |
| 4 | `ATI2cStatusDataNack` | Slave did not ACK a write-data byte |
| 5 | `ATI2cStatusTimeout` | Bus/clock-stretch/wait timeout |
| 6 | `ATI2cStatusBusError` | Bus error (e.g. misplaced START/STOP) |
| 7 | `ATI2cStatusArbitrationLost` | Multi-master arbitration lost |
| 8 | `ATI2cStatusNotSupported` | Pass-through or requested mode/clock unsupported |
| 9 | `ATI2cStatusBusy` | I2C peripheral/device busy |
| 10 | `ATI2cStatusTransportError` | Host only: no/malformed response (device must not send) |
| 2147483647 | `ATI2cStatusUnknown` | Host only: unrecognized status (device must not send) |

Host `E_ATCmdError` extension codes use a dedicated range (`3000` base, unused segment of the 16-bit error code space):

| Value | Name | Host trigger |
| --- | --- | --- |
| 3004 | `ATErrorI2cInvalidParameter` | Local validation failure or device `m_status=1` |
| 3005 | `ATErrorI2cAddressNack` | Device `m_status=2` |
| 3006 | `ATErrorI2cAccessNack` | Device `m_status=3` |
| 3007 | `ATErrorI2cDataNack` | Device `m_status=4` |
| 3008 | `ATErrorI2cBusError` | Device `m_status=6` |
| 3009 | `ATErrorI2cArbitrationLost` | Device `m_status=7` |
| 3010 | `ATErrorI2cNotSupported` | Device `m_status=8` |

Device status mapping in the host: 0→`ATErrorNone`(0), 1→3004, 2→3005, 3→3006, 4→3007, 5→`ATErrorTimeout`(13),
6→3008, 7→3009, 8→3010, 9→`ATErrorBusy`(3), 10 or malformed/unknown response→`ATErrorPacket`(39);
host wait timeout is 5000 ms + effective bus timeout. A device that does not implement 501 replies
`ATCmdStatusError(ATErrorCmd=43)`, which maps to NotSupported with `ATErrorCmd`(43).

The web UI exposes this as the **Extensions → I2C Pass-through** sub-tab (`?tab=extensions&ext=i2c`; the legacy `?tab=i2c` deep link remains an alias): a warning banner, shared
parameters (slave address, 10-bit, access address, access address length, clock kHz, timeout ms, device-side
index, Repeated START), hex write-data input / sliding read-only write buffer (256-byte pages with address/hex/ASCII) /
binary file load / optional write length / Write, read length / Read, hex dump buffer (address/hex/ASCII), and save
read data binary. Loaded files are sent as sequential 256-byte write transactions with the same I2C parameters; the
last page uses the actual remaining length. Index accepts the full unsigned
32-bit range 0..0xFFFFFFFF (decimal or `0x` hex) and is passed to both write and read requests; it is
shown in logs/status without affecting the I2C transaction. Operations are disabled while disconnected or busy; errors appear in the UI
and log. Demo mode (`?demo=1`) only verifies UI/protocol flow, not real hardware behavior.
The device-side firmware contract, complete status/error tables, response examples and test guidance are in
[doc/I2C_PASSTHROUGH_DEVICE.md](../../../doc/I2C_PASSTHROUGH_DEVICE.md).

## Target checksum extension commands

`ATCmdReadTargetChecksum = 503` (host → device request) and `ATCmdRspTargetChecksum = 504`
(device → host response) read a 4-byte checksum value from the target chip.

- Request property (`S_ATCmdReadTargetChecksum`, packed little-endian, fixed 8 bytes): `m_timeoutMs`
  (offset 0, uint32, device-side operation timeout; 0 selects the device default 3000 ms; valid
  0..120000 ms), `m_index` (offset 4, uint32, device-side auxiliary/channel index, 0..0xFFFFFFFF,
  default 0).
- `m_index` is passed to PowerWriter firmware only (for example a channel index on a multi-channel
  programmer; other devices may define their own semantics). It is never sent to the target chip and
  is not echoed in the response. The checksum algorithm/source is defined by the device firmware and
  target chip and is not fixed by the protocol.
- Response property (`S_ATCmdRspTargetChecksum`, fixed 8 bytes): `m_status` (offset 0, uint32,
  `E_ATTargetChecksumStatus` wire value), `m_checksum` (offset 4, uint32, little-endian 4-byte
  checksum; valid only when `m_status == 0`; the device must write 0 on failure).
- Host wait timeout is 5000 ms + effective timeout (effective timeout = `m_timeoutMs` when non-zero,
  otherwise 3000 ms), i.e. 8000 ms by default and 125000 ms at the maximum. Both request and response
  are 8 bytes, so plaintext and AES128-CBC payloads are 16 bytes (frame length 28) with no padding
  edge cases.

`E_ATTargetChecksumStatus` wire values:

| Value | Name | Meaning |
| --- | --- | --- |
| 0 | `ATTargetChecksumStatusOk` | Checksum read successfully; `m_checksum` is valid |
| 1 | `ATTargetChecksumStatusInvalidParameter` | Request fields out of range/inconsistent |
| 2 | `ATTargetChecksumStatusTimeout` | Device/target checksum operation timed out |
| 3 | `ATTargetChecksumStatusBusy` | Device/target busy |
| 4 | `ATTargetChecksumStatusNotSupported` | Extension or requested checksum mode unsupported |
| 5 | `ATTargetChecksumStatusFailed` | Target read/computation failed |
| 6 | `ATTargetChecksumStatusTransportError` | Host only: no/malformed response (device must not send) |
| 2147483647 | `ATTargetChecksumStatusUnknown` | Host only: unrecognized status (device must not send) |

Host `E_ATCmdError` extension codes use a dedicated range (`3000` base, unused segment of the 16-bit error code space):

| Value | Name | Host trigger |
| --- | --- | --- |
| 3011 | `ATErrorTargetChecksumInvalidParameter` | Local validation failure or device `m_status=1` |
| 3012 | `ATErrorTargetChecksumNotSupported` | Device `m_status=4` |
| 3013 | `ATErrorTargetChecksumFailed` | Device `m_status=5` |

Device status mapping in the host: 0→`ATErrorNone`(0), 1→3011, 2→`ATErrorTimeout`(13),
3→`ATErrorBusy`(3), 4→3012, 5→3013, 6 or malformed/unknown response→`ATErrorPacket`(39).
A device that does not implement 503 replies `ATCmdStatusError(ATErrorCmd=43)`, which maps to
NotSupported with `ATErrorCmd`(43). Host-side local validation rejects timeout > 120000 ms or
index > 0xFFFFFFFF with `PowerWriterTargetChecksumError` (`ATErrorTargetChecksumInvalidParameter`)
before sending. Out-of-range request fields and truncated/oversized responses are rejected as
`ATErrorPacket` (or the target checksum error for local validation).

The web UI exposes this as the **Extensions → Target Checksum** sub-tab (`?tab=extensions&ext=checksum`; the legacy `?tab=checksum` deep link remains an alias): a warning
banner, Timeout (ms) default 3000 (0..120000, 0 selects the device default), Index default 0
(0..0xFFFFFFFF, decimal or `0x` hex, passed to PowerWriter firmware only), a **Read Target Checksum**
button, and a result card showing the checksum as 8 uppercase hex digits (`0xXXXXXXXX`) and its
4 little-endian bytes. Operations are disabled while disconnected or busy; invalid parameters show
inline field errors; device failures and status details appear in the UI and log. Demo mode
(`?demo=1`) only verifies UI/protocol flow; the mock device's `checksum` option configures
`value`, `status`, and `supported`. The device-side firmware contract, complete status/error tables,
frame examples and test guidance are in
[doc/TARGET_CHECKSUM_DEVICE.md](../../../doc/TARGET_CHECKSUM_DEVICE.md).

## Target action extension commands

`ATCmdTargetPowerOnReset = 505` / `ATCmdRspTargetPowerOnReset = 506`,
`ATCmdTargetEnterTestMode = 507` / `ATCmdRspTargetEnterTestMode = 508` and
`ATCmdBusRecover = 509` / `ATCmdRspBusRecover = 510` provide generic board-level target actions
(PowerOnReset, enter test mode, bus recovery). They contain no chip-specific register sequences and are
combined with I2C pass-through (501/502) and target checksum (503/504) for custom target flows.

- All request properties start with `m_timeoutMs` (offset 0, uint32, 0 selects the device default
  3000 ms, valid 0..120000 ms) and `m_index` (offset 4, uint32, device-side auxiliary/channel index
  0..0xFFFFFFFF, default 0, never sent to the target chip and not echoed).
- `S_ATCmdTargetPowerOnReset` (505, fixed 8 bytes): `m_timeoutMs`, `m_index`.
- `S_ATCmdTargetEnterTestMode` (507, fixed 12 bytes): `m_timeoutMs`, `m_index`, `m_mode` (offset 8,
  device-defined test mode; 0 = firmware default test mode).
- `S_ATCmdBusRecover` (509, fixed 16 bytes): `m_timeoutMs`, `m_index`, `m_bus` (offset 8, device-defined
  bus; 0 = default I2C), `m_sclPulses` (offset 12, 0 = default 9, explicit 1..255; larger values are
  rejected locally with InvalidParameter before sending).
- Responses (506/508/510, fixed 8 bytes): `m_status` (offset 0, `E_ATTargetActionStatus` wire value)
  and `m_reserved` (offset 4, firmware writes 0; host ignores).
- Host wait timeout is 5000 ms + effective timeout (effective timeout = `m_timeoutMs` when non-zero,
  otherwise 3000 ms), i.e. 8000 ms by default and 125000 ms at the maximum. PowerOnReset requests and
  all responses are 16-byte payloads (frame length 28 in plaintext and AES); EnterTestMode and
  BusRecover requests are 20/24-byte payloads padded to 32 bytes under AES (frame length 44), and
  32/36 bytes in plaintext.

`E_ATTargetActionStatus` wire values:

| Value | Name | Meaning |
| --- | --- | --- |
| 0 | `ATTargetActionStatusOk` | Action completed |
| 1 | `ATTargetActionStatusInvalidParameter` | Request fields out of range/inconsistent or index rejected by firmware policy |
| 2 | `ATTargetActionStatusTimeout` | Action timed out |
| 3 | `ATTargetActionStatusBusy` | Device/target busy |
| 4 | `ATTargetActionStatusNotSupported` | Command, mode or bus unsupported |
| 5 | `ATTargetActionStatusFailed` | Action execution failed |
| 6 | `ATTargetActionStatusTransportError` | Host only: no/malformed response (device must not send) |
| 2147483647 | `ATTargetActionStatusUnknown` | Host only: unrecognized status (device must not send) |

Host `E_ATCmdError` extension codes use a dedicated range (`3000` base, unused segment of the 16-bit error code space):

| Value | Name | Host trigger |
| --- | --- | --- |
| 3014 | `ATErrorTargetActionInvalidParameter` | Local validation failure or device `m_status=1` |
| 3015 | `ATErrorTargetActionNotSupported` | Device `m_status=4` |
| 3016 | `ATErrorTargetActionFailed` | Device `m_status=5` |

Device status mapping in the host: 0→`ATErrorNone`(0), 1→3014, 2→`ATErrorTimeout`(13),
3→`ATErrorBusy`(3), 4→3015, 5→3016, 6 or malformed/unknown response→`ATErrorPacket`(39).
A device that does not implement 505/507/509 replies `ATCmdStatusError(ATErrorCmd=43)`, which maps to
NotSupported with `ATErrorCmd`(43). Host-side local validation rejects timeout > 120000 ms, index >
0xFFFFFFFF, mode/bus > 0xFFFFFFFF or `sclPulses` > 255 with `PowerWriterTargetActionError`
(`ATErrorTargetActionInvalidParameter`) before sending.

The web UI exposes this as the **Extensions → Extension Actions** sub-tab
(`?tab=extensions&ext=actions`): a warning banner, shared Timeout (ms) default 3000 (0..120000, 0 selects
the device default) and Index default 0 (0..0xFFFFFFFF, decimal or `0x` hex, passed to PowerWriter
firmware only), three action cards:
- **PowerOnReset**: button only; executes one board-level PowerOnReset sequence.
- **Enter Test Mode**: Mode field default 0 (0 = firmware default test mode) and button.
- **Bus Recover**: Bus field default 0 (0 = I2C), SCL pulses field default 9 (0 = device default 9;
  explicit 1..255) and button.
A result card shows the completion message (effective timeout/index, plus effective SCL pulses for Bus
Recover) or failure details. Operations are disabled while disconnected or busy; invalid parameters show
inline field errors. Demo mode (`?demo=1`) only verifies UI/protocol flow; the mock device's `actions`
option configures per-action `status` and `supported` flags (plus a global `supported` flag). The
device-side firmware contract, complete status/error tables, frame examples and test guidance are in
[doc/TARGET_ACTION_DEVICE.md](../../../doc/TARGET_ACTION_DEVICE.md).

## Verification

`tests/protocol.test.ts` validates:

- CRC32 check value `0xCBF43926` for `123456789`;
- FIPS-197 AES-128 block vector;
- fragment parsing and CRC rejection;
- encrypted round-trip;
- golden frames captured from a real device for write-prepare, erase-sector, OptionByte write, reset, and broadcast.

`tests/client.test.ts` runs the high-level client against an in-memory device for information, online operations, project loading, broadcast, and encrypted sessions.
`tests/i2c.test.ts` covers the 501/502 request/response codecs (including the 36-byte header and
`m_index` at offset 32), `index` range validation and defaulting, status/error mapping, mock-device I2C
transfers (plaintext and encrypted), Renesas OTP flows, and checks that the device-side index is traced
but never forwarded to simulated slaves. `tests/i2cPanel.test.ts` smoke-tests the I2C page rendering and verifies
256-byte page splitting and sequential paged writes with shared I2C parameters.
`tests/extensions.test.ts` covers the Extensions category sub-tabs (I2C Pass-through, Target Checksum, Extension Actions, Barcode Start), deep-link aliases (`?tab=i2c`, `?tab=checksum`, `?tab=extensions&ext=...` including `ext=actions`), the removal of barcode start from the Offline Programming panel, and zh-CN localization.
`tests/checksum.test.ts` covers the 503/504 fixed 8-byte request/response codecs, default/max
timeout and index validation, status/error mapping (including old firmware `ATErrorCmd` and malformed
responses), mock-device transfers (plaintext and encrypted), and the Target Checksum panel render,
defaults, gating and translations.
`tests/actions.test.ts` covers the 505/507/509 fixed request codecs and fixed 8-byte response codec,
default/max timeout and index validation, mode/bus/SCL-pulse validation, status/error mapping (including
old firmware `ATErrorCmd` and malformed responses), mock-device transfers for all three actions
(plaintext and encrypted), and the Extension Actions panel render, defaults, gating and zh-CN
translations.

The remaining hardware-dependent operations still require validation on each supported PowerWriter model and firmware version.
