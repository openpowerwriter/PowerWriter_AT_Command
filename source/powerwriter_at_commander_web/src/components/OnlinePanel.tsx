import { useEffect, useMemo, useRef, useState } from "react";
import type { MemoryBlock, OptionByte, TargetChipId } from "../core/protocol";
import { ResetTypeLabels } from "../core/constants";
import type { WriterState } from "../usePowerWriter";
import { useI18n } from "../i18n-react";
import {
  Button,
  Card,
  Field,
  MEMORY_DUMP_LIMIT,
  ProgressBar,
  downloadBytes,
  formatBytes,
  formatMemoryDump,
  parseNumber,
} from "./Common";
import { Select } from "./Select";

function hexBytes(data: Uint8Array): string {
  return Array.from(data, (value) => value.toString(16).toUpperCase().padStart(2, "0")).join(" ");
}

export function OnlinePanel({ writer }: { writer: WriterState }) {
  const { t } = useI18n();
  const [targetConnected, setTargetConnected] = useState<boolean | null>(null);
  const [chipId, setChipId] = useState<TargetChipId | null>(null);
  const [resetType, setResetType] = useState(3);
  const [eraseAddress, setEraseAddress] = useState("0x08001000");
  const [eraseSize, setEraseSize] = useState("0x1000");
  const [readAddress, setReadAddress] = useState("0x08000000");
  const [readSize, setReadSize] = useState("256");
  const [readData, setReadData] = useState<Uint8Array | null>(null);
  const [readBaseAddress, setReadBaseAddress] = useState(0);
  const [readProgress, setReadProgress] = useState(0);
  const [writeAddress, setWriteAddress] = useState("0x08000000");
  const [writeFile, setWriteFile] = useState<File | null>(null);
  const writeFileInputRef = useRef<HTMLInputElement | null>(null);
  const [writeData, setWriteData] = useState<Uint8Array | null>(null);
  const [writeVerify, setWriteVerify] = useState(true);
  const [writePrepare, setWritePrepare] = useState(true);
  const [writeProgress, setWriteProgress] = useState(0);
  const [writeStatus, setWriteStatus] = useState("");
  const [optionByte, setOptionByte] = useState<OptionByte | null>(null);

  const readDumpChunks = useMemo(() => {
    if (!readData) return [];
    const lines = formatMemoryDump(readData, readBaseAddress).split("\n");
    const chunks: string[] = [];
    for (let index = 0; index < lines.length; index += 128) {
      const isLastChunk = index + 128 >= lines.length;
      chunks.push(lines.slice(index, index + 128).join("\n") + (isLastChunk ? "" : "\n"));
    }
    return chunks;
  }, [readData, readBaseAddress]);

  useEffect(() => {
    setTargetConnected(null);
    setChipId(null);
    setReadData(null);
    setOptionByte(null);
  }, [writer.connected]);

  const connectTarget = async () => {
    const ok = await writer.run(t("Connecting..."), async (client) => {
      await client.targetConnect();
      return true;
    }, t("Connect command sent"));
    if (ok) setTargetConnected(null);
  };

  const queryStatus = async () => {
    const result = await writer.run(
      t("Working..."),
      (client) => client.targetStatus(),
      (connected) => connected ? t("Target connected") : t("Target not connected"),
    );
    if (result !== undefined) setTargetConnected(result);
  };

  const readId = async () => {
    const result = await writer.run(
      t("Reading..."),
      (client) => client.targetGetId(),
      (chip) => `${t("Chip ID")}: ${hexBytes(chip.data)}`,
    );
    if (result) setChipId(result);
  };

  const readMemory = async () => {
    const address = parseNumber(readAddress);
    const size = parseNumber(readSize);
    if (!Number.isFinite(address) || address < 0 || !Number.isFinite(size) || size <= 0) {
      writer.appendLog("warn", t("Invalid value"));
      return;
    }
    setReadProgress(0);
    let lastProgress = -1;
    const result = await writer.run(t("Reading..."), (client) => client.targetRead(address, size, (processed, total) => {
      const percent = total ? Math.min(100, Math.floor((processed / total) * 100)) : 0;
      if (percent !== lastProgress) {
        lastProgress = percent;
        setReadProgress(percent);
      }
    }), (data) => `${t("Read")} 0x${address.toString(16).toUpperCase()} · ${data.length} ${t("Bytes")}`);
    if (result) {
      setReadData(result);
      setReadBaseAddress(address);
      setReadProgress(100);
    }
  };

  const saveMemory = () => {
    if (!readData) return;
    downloadBytes(`readback_${readAddress}.bin`, readData);
  };

  const chooseWriteFile = async (file: File | null) => {
    setWriteFile(file);
    setWriteData(null);
    setWriteStatus("");
    if (!file) return;
    try {
      setWriteData(new Uint8Array(await file.arrayBuffer()));
    } catch (error) {
      setWriteStatus(String(error));
    }
  };

  const writeMemory = async () => {
    if (!writeData?.length) return;
    if (!window.confirm(t("This operation may change the device or target state.") + "\n" + t("Continue"))) return;
    const address = parseNumber(writeAddress);
    if (!Number.isFinite(address) || address < 0) {
      setWriteStatus(t("Invalid value"));
      return;
    }
    setWriteProgress(0);
    setWriteStatus(t("Writing..."));
    let lastProgress = -1;
    const result = await writer.run(t("Writing..."), async (client) => {
      await client.targetWrite(address, writeData, writePrepare, (processed, total) => {
        const percent = total ? Math.min(100, Math.floor((processed / total) * 100)) : 0;
        if (percent !== lastProgress) {
          lastProgress = percent;
          setWriteProgress(percent);
        }
      });
      if (writeVerify) {
        const verify = await client.targetRead(address, writeData.length);
        if (verify.length !== writeData.length || verify.some((value, index) => value !== writeData[index])) {
          throw new Error(t("Verify failed: readback does not match"));
        }
      }
      return true;
    }, t("Operation completed"));
    if (result) {
      setWriteProgress(100);
      setWriteStatus(t("Operation completed"));
    } else {
      setWriteStatus(t("Operation failed"));
    }
  };

  const prepareOnly = async () => {
    if (!writeData?.length) return;
    await writer.run(t("Writing..."), (client) => client.targetWritePrepare(writeData.length), t("Operation completed"));
  };

  const eraseChip = async () => {
    if (!window.confirm(t("Are you sure?") + "\n" + t("This operation may change the device or target state."))) return;
    await writer.run(t("Erasing..."), (client) => client.targetErase(10000), t("Operation completed"));
  };

  const eraseSector = async () => {
    const address = parseNumber(eraseAddress);
    const size = parseNumber(eraseSize);
    if (!Number.isFinite(address) || address < 0 || !Number.isFinite(size) || size <= 0) return;
    if (!window.confirm(t("Are you sure?") + "\n" + t("This operation may change the device or target state."))) return;
    await writer.run(t("Erasing..."), (client) => client.targetEraseSector(address, size, 10000), t("Operation completed"));
  };

  const reset = async () => {
    await writer.run(t("Working..."), (client) => client.targetReset(resetType), t("Operation completed"));
  };

  const readOb = async () => {
    const result = await writer.run(
      t("Reading..."),
      (client) => client.targetReadOptionByte(),
      (optionByteResult) => `${t("OptionByte")} · ${optionByteResult.data.length} ${t("Bytes")}: ${hexBytes(optionByteResult.data)}`,
    );
    if (result) setOptionByte(result);
  };

  const writeVendorOb = async () => {
    if (!window.confirm(t("Are you sure?") + "\n" + t("This operation may change the device or target state."))) return;
    await writer.run(t("Writing..."), (client) => client.targetWriteVendorOptionByte(5000), t("Operation completed"));
  };

  const writeUserOb = async () => {
    if (!window.confirm(t("Are you sure?") + "\n" + t("This operation may change the device or target state."))) return;
    await writer.run(t("Writing..."), (client) => client.targetWriteUserOptionByte(5000), t("Operation completed"));
  };

  const factory = async (kind: "sram" | "flash") => {
    await writer.run(t("Working..."), (client) => kind === "sram" ? client.factoryRunSram(5000) : client.factoryRunFlash(5000), t("Operation completed"));
  };

  return (
    <div className="content-stack">
      <Card
        title={t("Connect and ID")}
        actions={
          <div className="button-row">
            <Button onClick={() => void connectTarget()} disabled={!writer.connected || writer.busy}>{t("Connect target")}</Button>
            <Button onClick={() => void queryStatus()} disabled={!writer.connected || writer.busy}>{t("Query status")}</Button>
            <Button onClick={() => void readId()} disabled={!writer.connected || writer.busy}>{t("Read ID")}</Button>
          </div>
        }
      >
        <div className="grid-2">
          <div className="data-row">
            <span className="data-label">{t("Status")}</span>
            <span className={`data-value ${targetConnected === true ? "notice" : targetConnected === false ? "danger-text" : ""}`}>
              {targetConnected === null ? t("Unknown") : targetConnected ? t("Target connected") : t("Target not connected")}
            </span>
          </div>
          <div className="data-row">
            <span className="data-label">{t("Chip ID")}</span>
            <span className="data-value">{chipId ? formatBytes(chipId.data, 32) : "-"}</span>
          </div>
        </div>
      </Card>

      <div className="grid-2">
        <Card title={t("Reset")}>
          <div className="button-row">
            <Select
              ariaLabel={t("Reset")}
              value={String(resetType)}
              options={Object.entries(ResetTypeLabels).map(([value, label]) => ({ value, label: t(label) }))}
              onChange={(value) => setResetType(Number(value))}
            />
            <Button onClick={() => void reset()} disabled={!writer.connected || writer.busy}>{t("Reset")}</Button>
          </div>
        </Card>
        <Card title={t("Erase")}>
          <div className="button-row">
            <Button variant="danger" onClick={() => void eraseChip()} disabled={!writer.connected || writer.busy}>{t("Chip erase")}</Button>
            <input className="input" value={eraseAddress} onChange={(event) => setEraseAddress(event.target.value)} style={{ maxWidth: 130 }} />
            <input className="input" value={eraseSize} onChange={(event) => setEraseSize(event.target.value)} style={{ maxWidth: 100 }} />
            <Button onClick={() => void eraseSector()} disabled={!writer.connected || writer.busy}>{t("Erase sector")}</Button>
          </div>
        </Card>
      </div>

      <div className="grid-2">
        <Card title={t("Read Target Memory")}>
          <div className="button-row align-buttons-with-inputs">
            <Field label={t("Address")}><input className="input" value={readAddress} onChange={(event) => setReadAddress(event.target.value)} /></Field>
            <Field label={t("Length")}><input className="input" value={readSize} onChange={(event) => setReadSize(event.target.value)} /></Field>
            <Button onClick={() => void readMemory()} disabled={!writer.connected || writer.busy}>{t("Read")}</Button>
            <Button onClick={saveMemory} disabled={!readData}>{t("Save")}</Button>
          </div>
          <ProgressBar value={readProgress} label={t("Progress")} />
          <div className="code-box mono memory-dump">
            {readData ? (
              <>
                {readDumpChunks.map((chunk, index) => (
                  <pre key={index} className="memory-dump-chunk">{chunk}</pre>
                ))}
                {readData.length > MEMORY_DUMP_LIMIT && (
                  <div className="memory-dump-notice">
                    {t("... showing first %d bytes only (of %d bytes); save to a file for the full content")
                      .replace("%d", String(MEMORY_DUMP_LIMIT))
                      .replace("%d", String(readData.length))}
                  </div>
                )}
              </>
            ) : (
              t("Not read yet")
            )}
          </div>
        </Card>

        <Card title={t("Write Target Memory")}>
          <div className="write-source-row">
            <Field label={t("Address")}>
              <input className="input" value={writeAddress} onChange={(event) => setWriteAddress(event.target.value)} />
            </Field>
            <Field label={t("File")}>
              <div className="file-control">
                <Button variant="small" onClick={() => writeFileInputRef.current?.click()}>{t("Browse")}</Button>
                <span className={`file-name ${writeFile ? "" : "muted"}`} title={writeFile?.name}>
                  {writeFile?.name ?? t("No file selected")}
                </span>
                <input
                  ref={writeFileInputRef}
                  className="file-input"
                  type="file"
                  tabIndex={-1}
                  aria-hidden="true"
                  onChange={(event) => void chooseWriteFile(event.target.files?.[0] ?? null)}
                />
              </div>
            </Field>
          </div>
          <div className="button-row" style={{ marginTop: 8 }}>
            <label className="checkbox"><input type="checkbox" checked={writeVerify} onChange={(event) => setWriteVerify(event.target.checked)} />{t("Verify after write")}</label>
            <label className="checkbox"><input type="checkbox" checked={writePrepare} onChange={(event) => setWritePrepare(event.target.checked)} />{t("Send write prepare command")}</label>
          </div>
          <div className="button-row" style={{ marginTop: 8 }}>
            <Button variant="primary" onClick={() => void writeMemory()} disabled={!writer.connected || writer.busy || !writeData}>{t("Write")}</Button>
            <Button onClick={() => void prepareOnly()} disabled={!writer.connected || writer.busy || !writeData}>{t("Send prepare only")}</Button>
          </div>
          <ProgressBar value={writeProgress} label={t("Progress")} />
          <div className="field-hint">{writeStatus || (writeFile ? `${writeFile.name} · ${writeData?.length ?? 0} ${t("Bytes")}` : t("No file selected"))}</div>
        </Card>
      </div>

      <Card title={t("OptionByte")}>
        <div className="button-row">
          <Button onClick={() => void readOb()} disabled={!writer.connected || writer.busy}>{t("Read OB")}</Button>
          <Button onClick={() => void writeVendorOb()} disabled={!writer.connected || writer.busy}>{t("Write vendor default OB")}</Button>
          <Button onClick={() => void writeUserOb()} disabled={!writer.connected || writer.busy}>{t("Write user OB")}</Button>
          <span className="mono muted">{optionByte ? formatBytes(optionByte.data, 256) : "-"}</span>
        </div>
      </Card>

      <Card title={t("Factory Test")}>
        <div className="button-row">
          <Button onClick={() => void factory("sram")} disabled={!writer.connected || writer.busy}>{t("Run factory SRAM firmware")}</Button>
          <Button onClick={() => void factory("flash")} disabled={!writer.connected || writer.busy}>{t("Run factory Flash firmware")}</Button>
        </div>
      </Card>
    </div>
  );
}
