import { useCallback, useEffect, useMemo, useRef, useState } from "react";
import { PowerWriterClient } from "./core/client";
import { PW_AT_DEFAULT_BAUDRATE } from "./core/constants";
import { PowerWriterError, describeError, formatError } from "./core/errors";
import { t } from "./i18n";
import {
  WebSerialPort,
  WebSerialTransport,
  addSerialConnectionListener,
  getAuthorizedSerialPorts,
  removeSerialConnectionListener,
  requestSerialPort,
} from "./transport/webSerial";
import { MockDeviceTransport } from "./transport/mock";

export interface ConnectionOptions {
  baudRate: number;
  encrypt: boolean;
  keyHex: string;
  ivHex: string;
  powerWriterOnly?: boolean;
}

export interface LogEntry {
  id: number;
  time: string;
  level: "debug" | "info" | "warn" | "error";
  message: string;
}

export interface WriterState {
  client: PowerWriterClient | null;
  connected: boolean;
  connecting: boolean;
  busy: boolean;
  busyLabel: string;
  error: string;
  notice: string;
  ports: WebSerialPort[];
  selectedPort: number;
  log: LogEntry[];
  portConnectRevision: number;
  setSelectedPort: (index: number) => void;
  refreshPorts: () => Promise<void>;
  scanAndConnect: (options: ConnectionOptions) => Promise<void>;
  connectPort: (port: WebSerialPort, options: ConnectionOptions) => Promise<void>;
  connectDemo: (options: ConnectionOptions) => Promise<void>;
  disconnect: () => Promise<void>;
  run: <T>(label: string, action: (client: PowerWriterClient) => Promise<T>, success?: string | ((result: T) => string)) => Promise<T | undefined>;
  appendLog: (level: LogEntry["level"], message: string) => void;
  clearLog: () => void;
  dismissError: () => void;
  dismissNotice: () => void;
}

function errorText(error: unknown): string {
  if (error instanceof PowerWriterError) {
    const base = formatError(error.code, t(describeError(error.code)));
    return error.detail ? `${base} (${error.detail})` : base;
  }
  if (error instanceof Error) return error.message;
  return String(error);
}

export function usePowerWriter(): WriterState {
  const [client, setClient] = useState<PowerWriterClient | null>(null);
  const [connected, setConnected] = useState(false);
  const [connecting, setConnecting] = useState(false);
  const [busy, setBusy] = useState(false);
  const [busyLabel, setBusyLabel] = useState("");
  const [error, setError] = useState("");
  const [notice, setNotice] = useState("");
  const [ports, setPorts] = useState<WebSerialPort[]>([]);
  const [selectedPort, setSelectedPort] = useState(0);
  const [portConnectRevision, setPortConnectRevision] = useState(0);
  const [log, setLog] = useState<LogEntry[]>([]);
  const clientRef = useRef<PowerWriterClient | null>(null);
  const logId = useRef(0);

  const appendLog = useCallback((level: LogEntry["level"], message: string) => {
    setLog((current) => {
      const now = new Date();
      const time = [now.getHours(), now.getMinutes(), now.getSeconds()]
        .map((value) => String(value).padStart(2, "0"))
        .join(":");
      const next = [...current, {
        id: logId.current++,
        time,
        level,
        message,
      }];
      return next.length > 800 ? next.slice(next.length - 800) : next;
    });
  }, []);

  const refreshPorts = useCallback(async () => {
    try {
      const next = await getAuthorizedSerialPorts();
      setPorts(next);
      setSelectedPort((current) => Math.min(current, Math.max(0, next.length - 1)));
    } catch (reason) {
      appendLog("warn", `Port refresh failed: ${errorText(reason)}`);
    }
  }, [appendLog]);

  useEffect(() => {
    void refreshPorts();
    const reconnected = () => {
      void refreshPorts().finally(() => {
        // Give the OS/USB stack a moment to finish enumerating before the
        // UI tries to reopen the serial port.
        window.setTimeout(() => setPortConnectRevision((value) => value + 1), 1200);
      });
    };
    const disconnected = () => {
      void refreshPorts();
      if (clientRef.current) {
        void clientRef.current.close();
        clientRef.current = null;
        setClient(null);
        setConnected(false);
        appendLog("warn", t("Device disconnected"));
      }
    };
    addSerialConnectionListener("connect", reconnected);
    addSerialConnectionListener("disconnect", disconnected);
    return () => {
      removeSerialConnectionListener("connect", reconnected);
      removeSerialConnectionListener("disconnect", disconnected);
    };
  }, [appendLog, refreshPorts]);

  useEffect(() => {
    return () => {
      void clientRef.current?.close();
    };
  }, []);

  const connectPort = useCallback(async (port: WebSerialPort, options: ConnectionOptions) => {
    if (clientRef.current) await clientRef.current.close();
    const requestedBaudRate = options.baudRate || PW_AT_DEFAULT_BAUDRATE;
    const key = options.encrypt ? keyToBytes(options.keyHex) : undefined;
    const iv = options.encrypt ? keyToBytes(options.ivHex) : undefined;
    if (options.encrypt && (!key || !iv)) {
      throw new Error(t("Invalid AES key or IV"));
    }

    const openAndActivate = async (openBaudRate: number, switchBaudRate?: number) => {
      const next = new PowerWriterClient({
        encrypt: options.encrypt,
        encryptKey: key,
        encryptIv: iv,
        log: appendLog,
      });
      try {
        await next.open(new WebSerialTransport(port, openBaudRate));
        const info = await next.getWriterInfo();
        if (switchBaudRate && switchBaudRate !== openBaudRate) {
          appendLog(
            "warn",
            t("The device replies at the old baud rate first; the host serial port then switches automatically."),
          );
          await next.setBaudRate(switchBaudRate);
          appendLog(
            "info",
            t("AT baud rate switched to %d; host serial port synchronized")
              .replace("%d", String(switchBaudRate)),
          );
        }
        clientRef.current = next;
        setClient(next);
        setConnected(true);
        appendLog("info", t("Connected to device"));
        appendLog("info", `${info.oem} · SN ${info.sn}`);
        await refreshPorts();
        setSelectedPort(Math.max(0, ports.findIndex((item) => item === port)));
        try {
          await next.getWriterConfig();
        } catch {
          /* a configuration read is informative only */
        }
        setNotice(t("Connected to device"));
      } catch (reason) {
        await next.close();
        throw reason;
      }
    };

    setConnecting(true);
    setError("");
    try {
      try {
        await openAndActivate(requestedBaudRate);
      } catch (firstError) {
        if (requestedBaudRate === PW_AT_DEFAULT_BAUDRATE) throw firstError;
        // The device may still be on its power-on/default baud rate. Connect
        // there, then move both sides to the selected rate.
        await openAndActivate(PW_AT_DEFAULT_BAUDRATE, requestedBaudRate);
      }
    } catch (reason) {
      clientRef.current = null;
      setClient(null);
      setConnected(false);
      const message = errorText(reason);
      setError(message);
      appendLog("error", message);
      throw reason;
    } finally {
      setConnecting(false);
    }
  }, [appendLog, ports, refreshPorts]);

  const scanAndConnect = useCallback(async (options: ConnectionOptions) => {
    setError("");
    setConnecting(true);
    try {
      const port = await requestSerialPort();
      await refreshPorts();
      await connectPort(port, options);
    } catch (reason) {
      if (reason instanceof DOMException && reason.name === "NotFoundError") {
        appendLog("info", "Device selection canceled.");
      } else {
        const message = errorText(reason);
        setError(message);
        appendLog("error", message);
      }
      throw reason;
    } finally {
      setConnecting(false);
    }
  }, [appendLog, connectPort, refreshPorts]);

  const connectDemo = useCallback(async (options: ConnectionOptions) => {
    if (clientRef.current) await clientRef.current.close();
    const key = options.encrypt ? keyToBytes(options.keyHex) : undefined;
    const iv = options.encrypt ? keyToBytes(options.ivHex) : undefined;
    if (options.encrypt && (!key || !iv)) throw new Error(t("Invalid AES key or IV"));
    const next = new PowerWriterClient({
      encrypt: options.encrypt,
      encryptKey: key,
      encryptIv: iv,
      log: appendLog,
    });
    setConnecting(true);
    setError("");
    try {
      await next.open(new MockDeviceTransport({
        ...(key && iv ? { encryptKey: key, encryptIv: iv } : {}),
        projectInfo: {
          protocol: "blob",
          active: true,
          size: 23602,
          crc32: 0xFAFEF9BE,
          disableReadable: 1,
          optionByteChecksum: 0x11223344,
          totalChecksum: 0x1122334455667788n,
          firmwares: [
            {
              firmwareName: "demo_app.bin",
              flashAddr: 0x08000000,
              flashSize: 0x4000,
              originDataCrc32: 0x12345678,
              originDataChecksum: 0x0102030405060708n,
            },
            {
              firmwareName: "demo_boot.bin",
              flashAddr: 0x08000000,
              flashSize: 0x1000,
              originDataCrc32: 0x9abcdef0,
              originDataChecksum: 0x1111222233334444n,
            },
          ],
        },
      }));
      clientRef.current = next;
      setClient(next);
      setConnected(true);
      const info = await next.getWriterInfo();
      appendLog("info", `${info.oem} · SN ${info.sn} (demo)`);
      setNotice(t("Connected to device"));
    } catch (reason) {
      await next.close();
      const message = errorText(reason);
      setError(message);
      appendLog("error", message);
      throw reason;
    } finally {
      setConnecting(false);
    }
  }, [appendLog]);

  const disconnect = useCallback(async () => {
    if (clientRef.current) {
      await clientRef.current.close();
      clientRef.current = null;
    }
    setClient(null);
    setConnected(false);
    appendLog("info", t("Disconnected"));
  }, [appendLog]);

  const run = useCallback(async <T,>(
    label: string,
    action: (active: PowerWriterClient) => Promise<T>,
    success?: string | ((result: T) => string),
  ): Promise<T | undefined> => {
    const active = clientRef.current;
    if (!active) {
      const message = t("Connect to a device first");
      setError(message);
      appendLog("error", message);
      return undefined;
    }
    setBusy(true);
    setBusyLabel(label);
    setError("");
    try {
      const result = await action(active);
      const message = typeof success === "function" ? success(result) : success;
      if (message) {
        setNotice(message);
        appendLog("info", message);
      } else {
        appendLog("info", `${label.replace(/(\.\.\.|…)\s*$/, "")} · ${t("Completed")}`);
      }
      return result;
    } catch (reason) {
      const message = errorText(reason);
      setError(message);
      appendLog("error", message);
      return undefined;
    } finally {
      setBusy(false);
      setBusyLabel("");
    }
  }, [appendLog]);

  const clearLog = useCallback(() => setLog([]), []);
  const dismissError = useCallback(() => setError(""), []);
  const dismissNotice = useCallback(() => setNotice(""), []);

  return useMemo(() => ({
    client,
    connected,
    connecting,
    busy,
    busyLabel,
    error,
    notice,
    ports,
    selectedPort,
    log,
    portConnectRevision,
    setSelectedPort,
    refreshPorts,
    scanAndConnect,
    connectPort,
    connectDemo,
    disconnect,
    run,
    appendLog,
    clearLog,
    dismissError,
    dismissNotice,
  }), [
    client, connected, connecting, busy, busyLabel, error, notice, ports,
    selectedPort, log, portConnectRevision, refreshPorts, scanAndConnect, connectPort, connectDemo, disconnect,
    run, appendLog, clearLog, dismissError, dismissNotice,
  ]);
}

function keyToBytes(text: string): Uint8Array | undefined {
  const normalized = text.trim().replace(/^0x/i, "").replace(/[\s:_-]/g, "");
  if (!/^[0-9a-fA-F]{32}$/.test(normalized)) return undefined;
  const bytes = new Uint8Array(16);
  for (let i = 0; i < 16; i += 1) bytes[i] = Number.parseInt(normalized.slice(i * 2, i * 2 + 2), 16);
  return bytes;
}
