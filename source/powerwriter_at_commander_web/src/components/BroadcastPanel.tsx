import { useState } from "react";
import { BroadcastDir, BroadcastDirLabels } from "../core/constants";
import type { WriterState } from "../usePowerWriter";
import { useI18n } from "../i18n-react";
import { Button, Card, Field } from "./Common";
import { Select } from "./Select";

function parseBroadcast(text: string, hex: boolean): Uint8Array {
  if (hex) {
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
  return new TextEncoder().encode(text);
}

export function BroadcastPanel({ writer }: { writer: WriterState }) {
  const { t } = useI18n();
  const [text, setText] = useState("");
  const [hex, setHex] = useState(false);
  const [direction, setDirection] = useState<number>(BroadcastDir.Cdc2Uart);
  const [keepFrame, setKeepFrame] = useState(false);
  const [waitResponse, setWaitResponse] = useState(false);
  const [response, setResponse] = useState("");

  const send = async () => {
    let data: Uint8Array;
    try {
      data = parseBroadcast(text, hex);
    } catch (error) {
      setResponse(t(error instanceof Error ? error.message : String(error)));
      return;
    }
    if (!data.length) {
      setResponse(t("Broadcast data is empty"));
      return;
    }
    const result = await writer.run(t("Working..."), async (client) => {
      const broadcast = await client.broadcast(data, direction, keepFrame, waitResponse, 5000);
      return broadcast ?? { sent: true };
    }, (broadcast) => {
      if ("data" in broadcast) {
        return `${t("Response")}: ${Array.from(broadcast.data, (value) => value.toString(16).toUpperCase().padStart(2, "0")).join(" ")}`;
      }
      return t("Broadcast sent");
    });
    if (result && "data" in result) {
      setResponse(Array.from(result.data, (value) => value.toString(16).toUpperCase().padStart(2, "0")).join(" "));
    } else if (result) {
      setResponse(t("Operation completed"));
    }
  };

  return (
    <div className="content-stack">
      <Card title={t("Broadcast")}>
        <div className="broadcast-options">
          <Field label={t("Direction")} className="broadcast-direction">
            <Select
              ariaLabel={t("Direction")}
              value={String(direction)}
              options={Object.entries(BroadcastDirLabels).map(([value, label]) => ({ value, label: t(label) }))}
              onChange={(value) => setDirection(Number(value))}
            />
          </Field>
          <div className="broadcast-flags">
            <label className="checkbox"><input type="checkbox" checked={hex} onChange={(event) => setHex(event.target.checked)} />{t("Hex input")}</label>
            <label className="checkbox"><input type="checkbox" checked={keepFrame} onChange={(event) => setKeepFrame(event.target.checked)} />{t("Keep full AT frame")}</label>
            <label className="checkbox"><input type="checkbox" checked={waitResponse} onChange={(event) => setWaitResponse(event.target.checked)} />{t("Wait for response")}</label>
          </div>
          <Button variant="primary" onClick={() => void send()} disabled={!writer.connected || writer.busy}>{t("Send")}</Button>
        </div>
        <Field label={t("Send data")}>
          <textarea className="textarea" value={text} onChange={(event) => setText(event.target.value)} placeholder={hex ? "01 02 03 04" : "Hello powerwriter AT\\r\\n"} />
        </Field>
        <Field label={t("Response")}>
          <div className="code-box mono">{response || "-"}</div>
        </Field>
      </Card>
    </div>
  );
}
