/** Minimal Web Serial types and transport wrapper. */

export interface SerialPortInfo {
  usbVendorId?: number;
  usbProductId?: number;
}

export interface WebSerialPort {
  readonly readable: ReadableStream<Uint8Array> | null;
  readonly writable: WritableStream<Uint8Array> | null;
  open(options: {
    baudRate: number;
    dataBits?: number;
    stopBits?: number;
    parity?: "none" | "even" | "odd";
    flowControl?: "none" | "hardware";
    bufferSize?: number;
  }): Promise<void>;
  close(): Promise<void>;
  forget?(): Promise<void>;
  getInfo(): SerialPortInfo;
}

interface SerialPortFilter {
  usbVendorId?: number;
  usbProductId?: number;
}

export interface PowerWriterUsbId {
  vendorId: number;
  productId: number;
}

// PowerWriter serial IDs supported by the installed PowerWriter driver:
// - 0D28:0204: PW200 / PW300 / PWX1 / PWLINK2 (CMSIS-DAP + CDC composite)
// - 0483:574E: dual-serial PowerWriter models (PW400 family)
export const POWERWRITER_USB_IDS: readonly PowerWriterUsbId[] = [
  { vendorId: 0x0d28, productId: 0x0204 },
  { vendorId: 0x0483, productId: 0x574e },
];

export const POWERWRITER_USB_VENDOR_ID = POWERWRITER_USB_IDS[0].vendorId;
export const POWERWRITER_USB_PRODUCT_ID = POWERWRITER_USB_IDS[0].productId;

export function isPowerWriterPort(port: WebSerialPort): boolean {
  const info = port.getInfo();
  return POWERWRITER_USB_IDS.some(
    (id) => info.usbVendorId === id.vendorId && info.usbProductId === id.productId,
  );
}

interface SerialPortRequestOptions {
  filters?: SerialPortFilter[];
}

interface Serial {
  requestPort(options?: SerialPortRequestOptions): Promise<WebSerialPort>;
  getPorts(): Promise<WebSerialPort[]>;
  addEventListener(type: "connect" | "disconnect", listener: (event: Event) => void): void;
  removeEventListener(type: "connect" | "disconnect", listener: (event: Event) => void): void;
}

declare global {
  interface Navigator {
    serial?: Serial;
  }
}

import type { AtTransport } from "../core/client";
import { t } from "../i18n";

export class WebSerialTransport implements AtTransport {
  onData?: (chunk: Uint8Array) => void;
  private reader: ReadableStreamDefaultReader<Uint8Array> | null = null;
  private writer: WritableStreamDefaultWriter<Uint8Array> | null = null;
  private reading = false;
  private closing = false;
  private opened = false;

  constructor(
    readonly port: WebSerialPort,
    private baudRate = 9600,
  ) {}

  async open(): Promise<void> {
    if (!this.port.readable || !this.port.writable) {
      await this.port.open({
        baudRate: this.baudRate,
        dataBits: 8,
        stopBits: 1,
        parity: "none",
        flowControl: "none",
        bufferSize: 4096,
      });
    }
    this.opened = true;
    this.closing = false;
    this.reading = true;
    void this.readLoop();
  }

  private async readLoop(): Promise<void> {
    const readable = this.port.readable;
    if (!readable) return;
    this.reader = readable.getReader();
    try {
      while (this.reading) {
        const { value, done } = await this.reader.read();
        if (done) break;
        if (value?.length) this.onData?.(value);
      }
    } catch (error) {
      if (!this.closing) {
        // The UI receives connection errors through the device hook; avoid
        // throwing from a detached async loop.
        console.warn("Web Serial read loop stopped", error);
      }
    } finally {
      try {
        this.reader?.releaseLock();
      } catch {
        /* ignore */
      }
      this.reader = null;
    }
  }

  async write(data: Uint8Array): Promise<void> {
    if (!this.port.writable) throw new Error("Serial port is not open");
    if (!this.writer) this.writer = this.port.writable.getWriter();
    await this.writer.write(data);
  }

  async close(): Promise<void> {
    this.closing = true;
    this.reading = false;
    try {
      await this.reader?.cancel();
    } catch {
      /* ignore */
    }
    try {
      this.reader?.releaseLock();
    } catch {
      /* ignore */
    }
    this.reader = null;
    try {
      await this.writer?.close();
    } catch {
      /* ignore */
    }
    try {
      this.writer?.releaseLock();
    } catch {
      /* ignore */
    }
    this.writer = null;
    if (this.opened) {
      try {
        await this.port.close();
      } catch {
        /* ignore */
      }
    }
    this.opened = false;
  }

  async setBaudRate(baudRate: number): Promise<void> {
    const wasOpen = this.opened;
    if (wasOpen) await this.close();
    this.baudRate = baudRate;
    if (wasOpen) await this.open();
  }

  getInfo(): SerialPortInfo {
    return this.port.getInfo();
  }
}

export function getSerial(): Serial | undefined {
  return typeof navigator !== "undefined" ? navigator.serial : undefined;
}

export async function requestSerialPort(filters?: SerialPortFilter[]): Promise<WebSerialPort> {
  const serial = getSerial();
  if (!serial) throw new Error(t("This browser does not support Web Serial."));
  return serial.requestPort(filters?.length ? { filters } : undefined);
}

export async function getAuthorizedSerialPorts(): Promise<WebSerialPort[]> {
  const serial = getSerial();
  if (!serial) return [];
  return serial.getPorts();
}

export function addSerialConnectionListener(
  type: "connect" | "disconnect",
  listener: (event: Event) => void,
): void {
  getSerial()?.addEventListener(type, listener);
}

export function removeSerialConnectionListener(
  type: "connect" | "disconnect",
  listener: (event: Event) => void,
): void {
  getSerial()?.removeEventListener(type, listener);
}

