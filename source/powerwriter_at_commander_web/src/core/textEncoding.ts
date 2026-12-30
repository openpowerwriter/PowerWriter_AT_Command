import { Buffer } from "buffer";
import iconv from "iconv-lite";

export type ProjectNameEncoding = "auto" | "utf-8" | "gbk";

/** Encode a project name the same way as the Python client. */
export function encodeProjectName(
  name: string,
  encoding: ProjectNameEncoding = "auto",
  oem = "",
): Uint8Array {
  const normalized = encoding.toLowerCase();
  if (normalized === "gbk" || normalized === "gb2312" || normalized === "gb18030") {
    return new Uint8Array(iconv.encode(name, "gbk"));
  }
  if (normalized === "utf-8") return new TextEncoder().encode(name);
  // PWX1 uses UTF-8; PW200/PW300 use GB2312/GBK.
  if (oem.toUpperCase().startsWith("PWX1")) return new TextEncoder().encode(name);
  return new Uint8Array(iconv.encode(name, "gbk"));
}

/** Strip at the first NUL byte, matching the device-side NUL-terminated names. */
export function stripCString(raw: Uint8Array): Uint8Array {
  const nul = raw.indexOf(0);
  return nul >= 0 ? raw.slice(0, nul) : raw.slice();
}

/**
 * Decode a project/firmware name returned by the device.
 *
 * PWX1 uses UTF-8 while older devices use GB2312/GBK. Auto-detection tries
 * strict UTF-8 first and falls back to GB18030 when the bytes are not valid
 * UTF-8. The raw device bytes are available separately on the model.
 */
export function decodeProjectName(raw: Uint8Array, oem = ""): string {
  const bytes = stripCString(raw);
  if (!bytes.length) return "";
  try {
    return new TextDecoder("utf-8", { fatal: true }).decode(bytes);
  } catch {
    return iconv.decode(Buffer.from(bytes), "gb18030");
  }
}
