# TypeScript AT Protocol Port

The web client implements the PowerWriter AT wire protocol in TypeScript instead of calling the C bridge. The C core remains the reference implementation.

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
| Project info | 9 | Active + size + CRC32 |
| Load project | 279 | Password + size + CRC32 + 255-byte name |
| Load project send | 264 | Offset + size + 256-byte data |
| Switch project | 275 | Reload + password + 255-byte name |
| Barcode | 16 + NUL-terminated string | Type, alignment, program type, address, string |
| Broadcast | 9 + data | Keep-frame + direction + size + data |

## Verification

`tests/protocol.test.ts` validates:

- CRC32 check value `0xCBF43926` for `123456789`;
- FIPS-197 AES-128 block vector;
- fragment parsing and CRC rejection;
- encrypted round-trip;
- golden frames captured from a real device for write-prepare, erase-sector, OptionByte write, reset, and broadcast.

`tests/client.test.ts` runs the high-level client against an in-memory device for information, online operations, project loading, broadcast, and encrypted sessions.

The remaining hardware-dependent operations still require validation on each supported PowerWriter model and firmware version.
