/** CRC32 matching 3rd/crc/crc32.c (poly 0x04C11DB7, init/final XOR 0xFFFFFFFF). */

let table: Uint32Array | null = null;

function makeTable(): Uint32Array {
  const result = new Uint32Array(256);
  for (let i = 0; i < 256; i += 1) {
    let value = i;
    for (let bit = 0; bit < 8; bit += 1) {
      value = value & 1 ? (value >>> 1) ^ 0xedb88320 : value >>> 1;
    }
    result[i] = value >>> 0;
  }
  return result;
}

export function crc32(data: Uint8Array): number {
  if (!table) table = makeTable();
  let crc = 0xffffffff;
  for (const byte of data) {
    crc = (crc >>> 8) ^ table[(crc ^ byte) & 0xff];
  }
  return (crc ^ 0xffffffff) >>> 0;
}
