/**
 * Shared hexadecimal byte-sequence parsing utilities.
 *
 * Accepts bytes written with optional `0x` prefixes and separated by
 * whitespace, commas, colons or dashes, for example "01 02 03", "0x01,0x02"
 * or "01:02-03". An empty input yields an empty byte array.
 */

/**
 * Parse a hexadecimal byte sequence.
 * @param text Hexadecimal bytes separated by whitespace, commas, colons or dashes.
 * @returns The parsed bytes, empty when `text` is empty.
 * @throws Error with message "Invalid hexadecimal data" when the input is not
 * a complete even-length hexadecimal byte sequence.
 */
export function parseHexSequence(text: string): Uint8Array {
  const normalized = text.replace(/0x/gi, "").replace(/[\s,:-]/g, "");
  if (!/^[0-9a-fA-F]*$/.test(normalized) || normalized.length % 2 !== 0) {
    throw new Error("Invalid hexadecimal data");
  }
  const result = new Uint8Array(normalized.length / 2);
  for (let i = 0; i < result.length; i += 1) {
    result[i] = Number.parseInt(normalized.slice(i * 2, i * 2 + 2), 16);
  }
  return result;
}
