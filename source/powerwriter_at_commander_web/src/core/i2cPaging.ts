/**
 * I2C write paging helpers for the Web GUI.
 *
 * The protocol transfers at most 256 bytes per 501 command. The GUI keeps
 * direct hex input as a single transfer and splits loaded files into
 * sequential 256-byte pages, sending the last page with its actual length.
 */

import { I2C_PAGE_SIZE } from "./constants";
import type { I2cWriteOptions } from "./client";

/** Split I2C write data into 256-byte pages; an empty payload sends one empty page. */
export function splitI2cWritePages(payload: Uint8Array): Uint8Array[] {
  const pages: Uint8Array[] = [];
  for (let offset = 0; offset < payload.length; offset += I2C_PAGE_SIZE) {
    pages.push(payload.slice(offset, offset + I2C_PAGE_SIZE));
  }
  return pages.length > 0 ? pages : [new Uint8Array(0)];
}

/** Send payload as sequential 256-byte I2C write transactions with shared parameters. */
export async function writeI2cInPages(
  client: { i2cWrite: (options: I2cWriteOptions) => Promise<number> },
  options: Omit<I2cWriteOptions, "data">,
  payload: Uint8Array,
): Promise<number> {
  let total = 0;
  for (const page of splitI2cWritePages(payload)) {
    total += await client.i2cWrite({ ...options, data: page });
  }
  return total;
}
