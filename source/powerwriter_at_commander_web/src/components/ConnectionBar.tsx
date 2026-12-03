import { useEffect, useMemo, useRef, useState } from "react";
import { randomHex } from "../core/aes";
import type { WriterState } from "../usePowerWriter";
import { useI18n } from "../i18n-react";
import { isPowerWriterPort } from "../transport/webSerial";
import { Button, Field, Modal, StatusPill } from "./Common";
import { Select } from "./Select";

export function ConnectionBar({ writer }: { writer: WriterState }) {
  const { t } = useI18n();
  const [baudRate, setBaudRate] = useState("9600");
  const [encrypt, setEncrypt] = useState(() => {
    try {
      return localStorage.getItem("powerwriter-at-web-last-encrypted") === "true";
    } catch {
      return false;
    }
  });
  const [keyHex, setKeyHex] = useState("");
  const [ivHex, setIvHex] = useState("");
  const [showEncryption, setShowEncryption] = useState(false);
  const [showKey, setShowKey] = useState(false);
  const [powerWriterOnly, setPowerWriterOnly] = useState(() => {
    try {
      return localStorage.getItem("powerwriter-at-web-powerwriter-only") !== "false";
    } catch {
      return true;
    }
  });
  const visiblePorts = useMemo(() => {
    const entries = writer.ports.map((port, index) => ({ port, index }));
    if (!powerWriterOnly) return entries;
    const powerWriterEntries = entries.filter((entry) => isPowerWriterPort(entry.port));
    // Match the Python GUI: when "PowerWriter only" finds no known ID, fall
    // back to all authorized ports so unknown/new models can still be used.
    return powerWriterEntries.length ? powerWriterEntries : entries;
  }, [writer.ports, powerWriterOnly]);
  const noPowerWriterDetected = powerWriterOnly
    && writer.ports.length > 0
    && !writer.ports.some((port) => isPowerWriterPort(port));
  const savedPortIndex = (() => {
    try {
      const saved = Number(localStorage.getItem("powerwriter-at-web-port-index"));
      return Number.isInteger(saved) && saved >= 0 ? saved : null;
    } catch {
      return null;
    }
  })();
  const selectedVisiblePort = visiblePorts.find((entry) => entry.index === savedPortIndex)
    ?? visiblePorts.find((entry) => entry.index === writer.selectedPort)
    ?? visiblePorts[0];
  const [autoReconnect, setAutoReconnect] = useState(() => {
    try {
      return localStorage.getItem("powerwriter-at-web-auto-connect") !== "false";
    } catch {
      return true;
    }
  });
  const attemptedAuto = useRef(false);
  const autoRunId = useRef(0);
  const encryptionValid = !encrypt || (keyHex.trim().length === 32 && ivHex.trim().length === 32);
  const encryptedSessionNeedsKey = encrypt && !encryptionValid;

  useEffect(() => {
    try {
      localStorage.setItem("powerwriter-at-web-auto-connect", String(autoReconnect));
    } catch {
      /* ignore */
    }
  }, [autoReconnect]);

  useEffect(() => {
    try {
      localStorage.setItem("powerwriter-at-web-powerwriter-only", String(powerWriterOnly));
    } catch {
      /* ignore */
    }
  }, [powerWriterOnly]);

  useEffect(() => {
    if (visiblePorts.length && !visiblePorts.some((entry) => entry.index === writer.selectedPort)) {
      writer.setSelectedPort(visiblePorts[0].index);
    }
  }, [visiblePorts, writer.selectedPort, writer.setSelectedPort]);

  useEffect(() => {
    if (writer.connected) {
      try {
        localStorage.setItem("powerwriter-at-web-port-index", String(writer.selectedPort));
        localStorage.setItem("powerwriter-at-web-last-encrypted", String(encrypt));
      } catch {
        /* ignore */
      }
    }
  }, [encrypt, writer.connected, writer.selectedPort]);

  useEffect(() => {
    // A physical replug produces a new serial "connect" event. Allow one
    // automatic connection attempt for the newly enumerated device.
    attemptedAuto.current = false;
  }, [writer.portConnectRevision]);

  useEffect(() => {
    const hasSavedPort = savedPortIndex !== null
      && visiblePorts.some((entry) => entry.index === savedPortIndex);
    const canAutoConnect = visiblePorts.length === 1 || writer.portConnectRevision > 0 || hasSavedPort;
    if (
      autoReconnect &&
      !writer.connected &&
      !writer.connecting &&
      canAutoConnect &&
      encryptionValid &&
      selectedVisiblePort &&
      !attemptedAuto.current
    ) {
      attemptedAuto.current = true;
      const runId = ++autoRunId.current;
      const candidates = [
        selectedVisiblePort,
        ...visiblePorts.filter((entry) => entry.index !== selectedVisiblePort.index),
      ];
      void (async () => {
        for (const candidate of candidates) {
          if (runId !== autoRunId.current) return;
          try {
            await writer.connectPort(candidate.port, {
              baudRate: Number(baudRate) || 9600,
              encrypt,
              keyHex,
              ivHex,
              powerWriterOnly,
            });
            return;
          } catch {
            /* try the next authorized port */
          }
        }
      })();
    }
  }, [autoReconnect, baudRate, encrypt, encryptionValid, ivHex, keyHex, powerWriterOnly, selectedVisiblePort, visiblePorts.length, writer]);

  const connect = async () => {
    attemptedAuto.current = true;
    autoRunId.current += 1;
    const candidates = selectedVisiblePort
      ? [selectedVisiblePort, ...visiblePorts.filter((entry) => entry.index !== selectedVisiblePort.index)]
      : visiblePorts;
    try {
      if (candidates.length) {
        for (const candidate of candidates) {
          try {
            await writer.connectPort(candidate.port, {
              baudRate: Number(baudRate) || 9600,
              encrypt,
              keyHex,
              ivHex,
              powerWriterOnly,
            });
            return;
          } catch {
            /* try the next authorized port */
          }
        }
        return;
      }
      await writer.scanAndConnect({
        baudRate: Number(baudRate) || 9600,
        encrypt,
        keyHex,
        ivHex,
        powerWriterOnly,
      });
    } catch {
      /* reported by the hook */
    }
  };

  return (
    <>
      <div className="connection-bar">
        <Field label={t("Authorized ports")}>
          <Select
            ariaLabel={t("Authorized ports")}
            value={String(selectedVisiblePort?.index ?? 0)}
            options={visiblePorts.length
              ? visiblePorts.map(({ port, index }) => {
                const info = port.getInfo();
                const label = info.usbVendorId
                  ? `${t("Device")} ${index + 1} · USB ${info.usbVendorId.toString(16).toUpperCase()}:${(info.usbProductId ?? 0).toString(16).toUpperCase()}`
                  : `${t("Device")} ${index + 1} · ${t("Serial")}`;
                return { value: String(index), label };
              })
              : [{
                value: "0",
                label: powerWriterOnly && writer.ports.length ? t("No PowerWriter ports.") : t("No authorized ports found."),
                disabled: true,
              }]}
            onChange={(value) => {
              autoRunId.current += 1;
              const index = Number(value);
              writer.setSelectedPort(index);
              try {
                localStorage.setItem("powerwriter-at-web-port-index", String(index));
              } catch {
                /* ignore */
              }
            }}
            disabled={!visiblePorts.length}
          />
        </Field>

        <Field label={t("Baud rate")}>
          <input
            className="input"
            value={baudRate}
            onChange={(event) => setBaudRate(event.target.value)}
            inputMode="numeric"
            disabled={writer.connected}
          />
        </Field>

        <Field label={t("Actions")}>
          <div className="button-row">
            <Button
              variant={writer.connected ? "danger" : "primary"}
              onClick={() => {
                if (writer.connected) {
                  void writer.disconnect();
                  return;
                }
                void connect();
              }}
              disabled={writer.connected ? writer.busy : writer.connecting || !encryptionValid}
            >
              {writer.connected ? t("Disconnect") : writer.connecting ? t("Connecting...") : t("Connect")}
            </Button>
            <Button variant="ghost" onClick={() => void writer.refreshPorts()} disabled={writer.connecting}>
              {t("Refresh")}
            </Button>
            <Button onClick={() => void writer.scanAndConnect({
              baudRate: Number(baudRate) || 9600,
              encrypt,
              keyHex,
              ivHex,
              powerWriterOnly,
            })} disabled={writer.connecting || !encryptionValid}>
              {t("Scan and authorize device")}
            </Button>
            <Button variant="ghost" onClick={() => void writer.connectDemo({
              baudRate: Number(baudRate) || 9600,
              encrypt,
              keyHex,
              ivHex,
              powerWriterOnly,
            }).catch(() => undefined)} disabled={writer.connecting || !encryptionValid}>
              {t("Demo mode")}
            </Button>
          </div>
        </Field>

        <div className="connection-actions">
          <label className="checkbox">
            <input
              type="checkbox"
              checked={powerWriterOnly}
              onChange={(event) => setPowerWriterOnly(event.target.checked)}
            />
            {t("PowerWriter only")}
          </label>
          <label className="checkbox">
            <input
              type="checkbox"
              checked={encrypt}
              onChange={(event) => {
                setEncrypt(event.target.checked);
                if (event.target.checked) setShowEncryption(true);
              }}
              disabled={writer.connected}
            />
            {t("AES128-CBC encryption")}
          </label>
          <Button className="small" onClick={() => setShowEncryption(true)} disabled={writer.connected}>
            {t("Encryption settings")}
          </Button>
          <label className="checkbox">
            <input
              type="checkbox"
              checked={autoReconnect}
              onChange={(event) => setAutoReconnect(event.target.checked)}
            />
            {t("Auto reconnect")}
          </label>
        </div>

        <div className="status-line">
          <span className={`dot ${writer.connected ? "ok" : writer.connecting ? "" : "error"}`} />
          {writer.connected
            ? t(encrypt ? "Connected (encrypted)" : "Connected (plaintext)")
            : writer.connecting
              ? t("Connecting...")
              : t("Not connected")}
          {writer.connected && <StatusPill tone="ok">{t("Connected")}</StatusPill>}
          {encryptedSessionNeedsKey && (
            <span className="warning-text">
              {t("Previous connection was encrypted. Re-enter the Key/IV before connecting.")}
            </span>
          )}
          {!writer.connected && writer.ports.length > 0 && (
            <span className="muted">
              {t("Only authorized ports are listed. Authorize each new device once with Scan and authorize device.")}
            </span>
          )}
          {noPowerWriterDetected && (
            <span className="warning-text">{t("No PowerWriter port detected; showing all authorized serial ports.")}</span>
          )}
        </div>
      </div>

      {showEncryption && (
        <Modal
          title={t("Encryption settings")}
          onClose={() => setShowEncryption(false)}
          footer={
            <>
              <Button onClick={() => setShowEncryption(false)}>{t("Cancel")}</Button>
              <Button
                variant="primary"
                onClick={() => {
                  if (keyHex.trim().length !== 32 || ivHex.trim().length !== 32) return;
                  setShowEncryption(false);
                }}
                disabled={keyHex.trim().length !== 32 || ivHex.trim().length !== 32}
              >
                {t("OK")}
              </Button>
            </>
          }
        >
          <Field label={t("AES128-CBC key (32 hex digits)")}>
            <div className="button-row">
              <input
                className="input mono"
                type={showKey ? "text" : "password"}
                value={keyHex}
                onChange={(event) => setKeyHex(event.target.value)}
                placeholder="00112233445566778899AABBCCDDEEFF"
              />
              <Button className="small" onClick={() => setShowKey((value) => !value)}>{t("Show")}</Button>
              <Button className="small" onClick={() => {
                setKeyHex(randomHex());
                setIvHex(randomHex());
              }}>{t("Generate")}</Button>
            </div>
          </Field>
          <Field label={t("AES128-CBC IV (32 hex digits)")}>
            <input
              className="input mono"
              type={showKey ? "text" : "password"}
              value={ivHex}
              onChange={(event) => setIvHex(event.target.value)}
              placeholder="0102030405060708090A0B0C0D0E0F10"
            />
          </Field>
          <div className="field-hint">{t("The key and IV must match the PowerWriter device settings.")}</div>
        </Modal>
      )}
    </>
  );
}
