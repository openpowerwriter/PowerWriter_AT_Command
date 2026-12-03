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
