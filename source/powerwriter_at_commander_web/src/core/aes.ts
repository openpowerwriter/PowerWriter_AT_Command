/**
 * Minimal AES-128-CBC implementation.
 *
 * The C core encrypts complete 16-byte aligned payloads without PKCS#7.
 * WebCrypto's AES-CBC always applies PKCS#7, so this module implements raw
 * CBC blocks to keep the wire format byte-for-byte compatible.
 */

const SBOX = new Uint8Array([
  0x63, 0x7c, 0x77, 0x7b, 0xf2, 0x6b, 0x6f, 0xc5, 0x30, 0x01, 0x67, 0x2b, 0xfe, 0xd7, 0xab, 0x76,
  0xca, 0x82, 0xc9, 0x7d, 0xfa, 0x59, 0x47, 0xf0, 0xad, 0xd4, 0xa2, 0xaf, 0x9c, 0xa4, 0x72, 0xc0,
  0xb7, 0xfd, 0x93, 0x26, 0x36, 0x3f, 0xf7, 0xcc, 0x34, 0xa5, 0xe5, 0xf1, 0x71, 0xd8, 0x31, 0x15,
  0x04, 0xc7, 0x23, 0xc3, 0x18, 0x96, 0x05, 0x9a, 0x07, 0x12, 0x80, 0xe2, 0xeb, 0x27, 0xb2, 0x75,
  0x09, 0x83, 0x2c, 0x1a, 0x1b, 0x6e, 0x5a, 0xa0, 0x52, 0x3b, 0xd6, 0xb3, 0x29, 0xe3, 0x2f, 0x84,
  0x53, 0xd1, 0x00, 0xed, 0x20, 0xfc, 0xb1, 0x5b, 0x6a, 0xcb, 0xbe, 0x39, 0x4a, 0x4c, 0x58, 0xcf,
  0xd0, 0xef, 0xaa, 0xfb, 0x43, 0x4d, 0x33, 0x85, 0x45, 0xf9, 0x02, 0x7f, 0x50, 0x3c, 0x9f, 0xa8,
  0x51, 0xa3, 0x40, 0x8f, 0x92, 0x9d, 0x38, 0xf5, 0xbc, 0xb6, 0xda, 0x21, 0x10, 0xff, 0xf3, 0xd2,
  0xcd, 0x0c, 0x13, 0xec, 0x5f, 0x97, 0x44, 0x17, 0xc4, 0xa7, 0x7e, 0x3d, 0x64, 0x5d, 0x19, 0x73,
  0x60, 0x81, 0x4f, 0xdc, 0x22, 0x2a, 0x90, 0x88, 0x46, 0xee, 0xb8, 0x14, 0xde, 0x5e, 0x0b, 0xdb,
  0xe0, 0x32, 0x3a, 0x0a, 0x49, 0x06, 0x24, 0x5c, 0xc2, 0xd3, 0xac, 0x62, 0x91, 0x95, 0xe4, 0x79,
  0xe7, 0xc8, 0x37, 0x6d, 0x8d, 0xd5, 0x4e, 0xa9, 0x6c, 0x56, 0xf4, 0xea, 0x65, 0x7a, 0xae, 0x08,
  0xba, 0x78, 0x25, 0x2e, 0x1c, 0xa6, 0xb4, 0xc6, 0xe8, 0xdd, 0x74, 0x1f, 0x4b, 0xbd, 0x8b, 0x8a,
  0x70, 0x3e, 0xb5, 0x66, 0x48, 0x03, 0xf6, 0x0e, 0x61, 0x35, 0x57, 0xb9, 0x86, 0xc1, 0x1d, 0x9e,
  0xe1, 0xf8, 0x98, 0x11, 0x69, 0xd9, 0x8e, 0x94, 0x9b, 0x1e, 0x87, 0xe9, 0xce, 0x55, 0x28, 0xdf,
  0x8c, 0xa1, 0x89, 0x0d, 0xbf, 0xe6, 0x42, 0x68, 0x41, 0x99, 0x2d, 0x0f, 0xb0, 0x54, 0xbb, 0x16,
]);

const INV_SBOX = new Uint8Array(256);
for (let i = 0; i < 256; i += 1) INV_SBOX[SBOX[i]] = i;

const RCON = new Uint8Array([
  0x00, 0x01, 0x02, 0x04, 0x08, 0x10, 0x20, 0x40, 0x80, 0x1b, 0x36,
]);

function xtime(value: number): number {
  return ((value << 1) ^ (value & 0x80 ? 0x1b : 0)) & 0xff;
}

function mul(value: number, factor: number): number {
  let result = 0;
  let a = value;
  let b = factor;
  while (b) {
    if (b & 1) result ^= a;
    a = xtime(a);
    b >>>= 1;
  }
  return result & 0xff;
}

export interface AesContext {
  roundKeys: Uint8Array;
}

export function aes128Init(key: Uint8Array): AesContext {
  if (key.length !== 16) throw new Error("AES-128 key must be 16 bytes");
  const roundKeys = new Uint8Array(176);
  roundKeys.set(key);
  let offset = 16;
  let rconIndex = 1;
  const temp = new Uint8Array(4);
  while (offset < 176) {
    temp.set(roundKeys.subarray(offset - 4, offset));
    if (offset % 16 === 0) {
      const first = temp[0];
      temp[0] = SBOX[temp[1]] ^ RCON[rconIndex++];
      temp[1] = SBOX[temp[2]];
      temp[2] = SBOX[temp[3]];
      temp[3] = SBOX[first];
    }
    for (let i = 0; i < 4; i += 1) {
      roundKeys[offset] = roundKeys[offset - 16] ^ temp[i];
      offset += 1;
    }
  }
  return { roundKeys };
}

function addRoundKey(state: Uint8Array, keys: Uint8Array, round: number): void {
  const base = round * 16;
  for (let i = 0; i < 16; i += 1) state[i] ^= keys[base + i];
}

function subBytes(state: Uint8Array): void {
  for (let i = 0; i < 16; i += 1) state[i] = SBOX[state[i]];
}

function invSubBytes(state: Uint8Array): void {
  for (let i = 0; i < 16; i += 1) state[i] = INV_SBOX[state[i]];
}

function shiftRows(state: Uint8Array): void {
  const copy = state.slice();
  for (let row = 1; row < 4; row += 1) {
    for (let col = 0; col < 4; col += 1) {
      state[row + 4 * col] = copy[row + 4 * ((col + row) % 4)];
    }
  }
}

function invShiftRows(state: Uint8Array): void {
  const copy = state.slice();
  for (let row = 1; row < 4; row += 1) {
    for (let col = 0; col < 4; col += 1) {
      state[row + 4 * ((col + row) % 4)] = copy[row + 4 * col];
    }
  }
}

function mixColumns(state: Uint8Array): void {
  for (let col = 0; col < 4; col += 1) {
    const i = col * 4;
    const a = state[i];
    const b = state[i + 1];
    const c = state[i + 2];
    const d = state[i + 3];
    state[i] = mul(a, 2) ^ mul(b, 3) ^ c ^ d;
    state[i + 1] = a ^ mul(b, 2) ^ mul(c, 3) ^ d;
    state[i + 2] = a ^ b ^ mul(c, 2) ^ mul(d, 3);
    state[i + 3] = mul(a, 3) ^ b ^ c ^ mul(d, 2);
  }
}

function invMixColumns(state: Uint8Array): void {
  for (let col = 0; col < 4; col += 1) {
    const i = col * 4;
    const a = state[i];
    const b = state[i + 1];
    const c = state[i + 2];
    const d = state[i + 3];
    state[i] = mul(a, 14) ^ mul(b, 11) ^ mul(c, 13) ^ mul(d, 9);
    state[i + 1] = mul(a, 9) ^ mul(b, 14) ^ mul(c, 11) ^ mul(d, 13);
    state[i + 2] = mul(a, 13) ^ mul(b, 9) ^ mul(c, 14) ^ mul(d, 11);
    state[i + 3] = mul(a, 11) ^ mul(b, 13) ^ mul(c, 9) ^ mul(d, 14);
  }
}

export function aesEncryptBlock(context: AesContext, block: Uint8Array): Uint8Array {
  if (block.length !== 16) throw new Error("AES block must be 16 bytes");
  const state = block.slice();
  addRoundKey(state, context.roundKeys, 0);
  for (let round = 1; round <= 10; round += 1) {
    subBytes(state);
    shiftRows(state);
    if (round !== 10) mixColumns(state);
    addRoundKey(state, context.roundKeys, round);
  }
  return state;
}

export function aesDecryptBlock(context: AesContext, block: Uint8Array): Uint8Array {
  if (block.length !== 16) throw new Error("AES block must be 16 bytes");
  const state = block.slice();
  addRoundKey(state, context.roundKeys, 10);
  for (let round = 9; round >= 0; round -= 1) {
    invShiftRows(state);
    invSubBytes(state);
    addRoundKey(state, context.roundKeys, round);
    if (round !== 0) invMixColumns(state);
  }
  return state;
}

export function aesCbcEncrypt(data: Uint8Array, key: Uint8Array, iv: Uint8Array): Uint8Array {
  if (iv.length !== 16) throw new Error("AES IV must be 16 bytes");
  if (data.length % 16 !== 0) throw new Error("AES-CBC data must be block aligned");
  const context = aes128Init(key);
  const output = new Uint8Array(data.length);
  let previous: Uint8Array<ArrayBufferLike> = iv.slice();
  for (let offset = 0; offset < data.length; offset += 16) {
    const block = data.slice(offset, offset + 16);
    for (let i = 0; i < 16; i += 1) block[i] ^= previous[i];
    previous = aesEncryptBlock(context, block) as Uint8Array<ArrayBufferLike>;
    output.set(previous, offset);
  }
  return output;
}

export function aesCbcDecrypt(data: Uint8Array, key: Uint8Array, iv: Uint8Array): Uint8Array {
  if (iv.length !== 16) throw new Error("AES IV must be 16 bytes");
  if (data.length % 16 !== 0) throw new Error("AES-CBC data must be block aligned");
  const context = aes128Init(key);
  const output = new Uint8Array(data.length);
  let previous: Uint8Array<ArrayBufferLike> = iv.slice();
  for (let offset = 0; offset < data.length; offset += 16) {
    const cipher = data.slice(offset, offset + 16);
    const plain = aesDecryptBlock(context, cipher);
    for (let i = 0; i < 16; i += 1) plain[i] ^= previous[i];
    output.set(plain, offset);
    previous = cipher as Uint8Array<ArrayBufferLike>;
  }
  return output;
}

export function parseHexBytes(text: string, label = "value"): Uint8Array {
  const normalized = text.trim().replace(/^0x/i, "").replace(/[\s:_-]/g, "");
  if (normalized.length !== 32 || !/^[0-9a-fA-F]+$/.test(normalized)) {
    throw new Error(`${label} must contain exactly 32 hexadecimal digits`);
  }
  const bytes = new Uint8Array(16);
  for (let i = 0; i < 16; i += 1) {
    bytes[i] = Number.parseInt(normalized.slice(i * 2, i * 2 + 2), 16);
  }
  return bytes;
}

export function randomHex(bytes = 16): string {
  const data = new Uint8Array(bytes);
  crypto.getRandomValues(data);
  return Array.from(data, (value) => value.toString(16).padStart(2, "0").toUpperCase()).join("");
}
