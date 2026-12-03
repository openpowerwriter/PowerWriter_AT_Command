import { useEffect, useRef, useState } from "react";
import type { ProjectInfo } from "../core/protocol";
import type { ProjectNameEncoding } from "../core/textEncoding";
import { BarcodeProgramTypeLabels, BarcodeValueTypeLabels } from "../core/constants";
import type { WriterState } from "../usePowerWriter";
import { useI18n } from "../i18n-react";
import { Button, Card, DataRow, Field, FilePicker, ProgressBar, parseNumber } from "./Common";
import { Select } from "./Select";

export function OfflinePanel({ writer }: { writer: WriterState }) {
  const { t } = useI18n();
  const [project, setProject] = useState<ProjectInfo | null>(null);
  const [projectFile, setProjectFile] = useState<File | null>(null);
  const [projectData, setProjectData] = useState<Uint8Array | null>(null);
  const [projectName, setProjectName] = useState("");
  const [password, setPassword] = useState("");
  const [encoding, setEncoding] = useState("auto");
  const [loadProgress, setLoadProgress] = useState(0);
  const [projectStatus, setProjectStatus] = useState("");
  const [offlineStatus, setOfflineStatus] = useState("");
  const [offlineProgress, setOfflineProgress] = useState(0);
  const [polling, setPolling] = useState(false);
  const pollingRef = useRef(false);
  const [switchName, setSwitchName] = useState("");
  const [switchPassword, setSwitchPassword] = useState("");
  const [switchReload, setSwitchReload] = useState(false);
  const [barcodeValue, setBarcodeValue] = useState("");
  const [barcodeType, setBarcodeType] = useState(0);
  const [barcodeProgram, setBarcodeProgram] = useState(1);
  const [barcodeAddress, setBarcodeAddress] = useState("0x08001000");
  const [barcodeAlign, setBarcodeAlign] = useState(false);
  const [barcodeAlignTo, setBarcodeAlignTo] = useState("4");
  const [barcodePadding, setBarcodePadding] = useState("0xFF");
  const [barcodeImageName, setBarcodeImageName] = useState("");
  const [barcodeImageUrl, setBarcodeImageUrl] = useState("");
  const [barcodeBusy, setBarcodeBusy] = useState(false);

  useEffect(() => {
    return () => {
      pollingRef.current = false;
    };
  }, []);

  useEffect(() => {
    return () => {
      if (barcodeImageUrl) URL.revokeObjectURL(barcodeImageUrl);
    };
  }, [barcodeImageUrl]);

  useEffect(() => {
    if (writer.connected) void refreshProject();
    else {
      setProject(null);
      setOfflineStatus("");
      setOfflineProgress(0);
    }
    // eslint-disable-next-line react-hooks/exhaustive-deps
  }, [writer.connected]);

  const refreshProject = async () => {
    const result = await writer.run(
      t("Reading..."),
      (client) => client.projectInfo(),
      (project) => `${t("Project status")}: ${project.active ? t("Valid") : t("Invalid")} · ${project.size} ${t("Bytes")} · CRC32 0x${(project.crc32 >>> 0).toString(16).toUpperCase().padStart(8, "0")}`,
    );
    if (result) setProject(result);
  };

  const chooseProject = async (file: File | null) => {
    setProjectFile(file);
    setProjectData(null);
    setProjectStatus("");
    if (!file) return;
    setProjectName(file.name);
    try {
      setProjectData(new Uint8Array(await file.arrayBuffer()));
    } catch (error) {
      setProjectStatus(String(error));
    }
  };

  const loadProject = async () => {
    if (!projectData?.length) {
      setProjectStatus(t("Project file is empty"));
      return;
    }
    setLoadProgress(0);
    setProjectStatus(t("Loading..."));
    const result = await writer.run(t("Loading..."), async (client) => {
      await client.projectLoad(
        projectName || projectFile?.name || "project.pkg",
        projectData,
        password,
        (processed, total) => setLoadProgress(total ? (processed / total) * 100 : 0),
        undefined,
        encoding as ProjectNameEncoding,
      );
      return true;
    }, t("Operation completed"));
    if (result !== undefined) {
      setProjectStatus(t("Operation completed"));
      await refreshProject();
    } else {
      setProjectStatus(t("Operation failed"));
    }
  };

  const disableProject = async () => {
    if (!window.confirm(t("Are you sure?") + "\n" + t("This operation may change the device or target state."))) return;
    await writer.run(t("Writing..."), (client) => client.projectDisable(), t("Operation completed"));
    await refreshProject();
  };

  const pollOfflineStatus = async () => {
    if (!writer.client) return;
    let result;
    try {
      result = await writer.client.offlineStatus();
    } catch (error) {
      setOfflineStatus(error instanceof Error ? error.message : String(error));
      pollingRef.current = false;
      setPolling(false);
      return;
    }
    if (!result) return;
    if (result.state === 0) {
      setOfflineStatus(t("Completed"));
      setOfflineProgress(100);
      pollingRef.current = false;
      setPolling(false);
      return;
    }
    if (result.state === 2) {
      setOfflineStatus(`${t("Failed")} (0x${result.errorCode.toString(16).toUpperCase().padStart(8, "0")})`);
      pollingRef.current = false;
      setPolling(false);
      return;
    }
    if (result.progress && result.progress.total) {
      const percent = Math.min(100, (result.progress.processed / result.progress.total) * 100);
      setOfflineProgress(percent);
      setOfflineStatus(`${result.progress.processed}/${result.progress.total}`);
    } else {
      setOfflineStatus(t("Programming..."));
    }
  };

  const startPolling = () => {
    if (pollingRef.current) return;
    pollingRef.current = true;
    setPolling(true);
    const tick = async () => {
      if (!pollingRef.current) return;
      await pollOfflineStatus();
      if (pollingRef.current) window.setTimeout(() => void tick(), 350);
    };
    void tick();
  };

  const startOffline = async () => {
    const result = await writer.run(t("Programming..."), async (client) => {
      await client.offlineStart();
      return true;
    }, t("Offline programming started"));
    if (result) {
      setOfflineStatus(t("Programming..."));
      setOfflineProgress(0);
      startPolling();
    }
  };

  const stopPolling = () => {
    pollingRef.current = false;
    setPolling(false);
  };

  const switchProject = async () => {
    if (!switchName.trim()) return;
    await writer.run(t("Writing..."), async (client) => {
      await client.projectSwitch(
        switchName,
        switchPassword,
        switchReload,
        undefined,
        encoding as ProjectNameEncoding,
      );
      return true;
    }, t("Operation completed"));
    await refreshProject();
  };

  const decodeBarcodeImage = async (file: File | null) => {
    if (!file) return;
    setBarcodeImageName(file.name);
    setBarcodeImageUrl((current) => {
      if (current) URL.revokeObjectURL(current);
      return URL.createObjectURL(file);
    });
    setBarcodeBusy(true);
    let lastError = "";
    const Detector = (window as unknown as {
      BarcodeDetector?: new (options?: { formats?: string[] }) => {
        detect(source: ImageBitmap): Promise<Array<{ rawValue: string }>>;
      };
    }).BarcodeDetector;
    if (Detector) {
      try {
        const detector = new Detector({
          formats: ["qr_code", "code_128", "code_39", "ean_13", "ean_8", "upc_a", "upc_e", "itf"],
        });
        const bitmap = await createImageBitmap(file);
        try {
          const results = await detector.detect(bitmap);
          if (results.length) {
            setBarcodeValue(results[0].rawValue);
            setBarcodeBusy(false);
            return;
          }
          lastError = t("No barcode found in image");
        } finally {
          bitmap.close();
        }
      } catch (error) {
        lastError = error instanceof Error ? error.message : String(error);
      }
    }
    try {
      const { BrowserMultiFormatReader } = await import("@zxing/browser");
      const reader = new BrowserMultiFormatReader();
      const url = URL.createObjectURL(file);
      try {
        const result = await reader.decodeFromImageUrl(url);
        setBarcodeValue(result.getText());
      } finally {
        URL.revokeObjectURL(url);
      }
    } catch (error) {
      lastError = error instanceof Error ? error.message : String(error);
      window.alert(lastError || t("No barcode found in image"));
    }
    setBarcodeBusy(false);
  };

  const clearBarcode = () => {
    setBarcodeValue("");
    setBarcodeImageName("");
    setBarcodeImageUrl((current) => {
      if (current) URL.revokeObjectURL(current);
      return "";
    });
  };

  const startBarcode = async () => {
    const address = parseNumber(barcodeAddress);
    if (!Number.isFinite(address) || address < 0) {
      window.alert(t("Invalid value"));
      return;
    }
    if (!barcodeValue.trim()) {
      window.alert(t("Barcode value is empty"));
      return;
    }
    if (!barcodeAddress.trim()) {
      window.alert(t("Barcode address is required"));
      return;
    }
    if (!window.confirm(t("Are you sure?") + "\n" + t("This operation may change the device or target state."))) return;
    const result = await writer.run(t("Programming..."), async (client) => {
      await client.offlineStartWithBarcode({
        value: barcodeValue,
        valueType: barcodeType,
        programType: barcodeProgram,
        address,
        align: barcodeAlign,
        alignToBytes: parseNumber(barcodeAlignTo, 4),
        padding: parseNumber(barcodePadding, 0xff),
      });
      return true;
    }, t("Barcode programming started"));
    if (result) {
      setOfflineStatus(t("Programming..."));
      startPolling();
    }
  };

  const encodingOptions = ["auto", "utf-8", "gbk"];

  return (
    <div className="content-stack">
      <Card
        title={t("Project Info")}
        actions={<Button onClick={() => void refreshProject()} disabled={!writer.connected || writer.busy}>{t("Refresh")}</Button>}
      >
        <div className="data-list">
          <DataRow label={t("Project status")} value={project ? (project.active ? t("Valid") : t("Invalid")) : "-"} />
          <DataRow label={t("Size")} value={project ? `${project.size} ${t("Bytes")}` : "-"} />
          <DataRow label={t("CRC32")} value={project ? `0x${project.crc32.toString(16).toUpperCase().padStart(8, "0")}` : "-"} />
        </div>
      </Card>

      <div className="grid-2">
        <Card title={t("Load project")}>
          <div className="grid-2">
            <Field label={t("File")}>
              <FilePicker
                fileName={projectFile?.name}
                placeholder={t("No file selected")}
                buttonLabel={t("Browse")}
                accept=".pkg,application/octet-stream"
                onSelect={(file) => void chooseProject(file)}
              />
            </Field>
            <Field label={t("Project name")}>
              <input className="input" value={projectName} onChange={(event) => setProjectName(event.target.value)} />
            </Field>
            <Field label={t("Password")}>
              <input className="input" type="password" value={password} onChange={(event) => setPassword(event.target.value)} />
            </Field>
            <Field label={t("File name encoding")}>
              <Select
                ariaLabel={t("File name encoding")}
                value={encoding}
                options={encodingOptions.map((option) => ({ value: option, label: option }))}
                onChange={setEncoding}
              />
            </Field>
          </div>
          <ProgressBar value={loadProgress} label={t("Progress")} />
          <div className="button-row" style={{ marginTop: 10 }}>
            <Button variant="primary" onClick={() => void loadProject()} disabled={!writer.connected || writer.busy || !projectData}>{t("Load to writer")}</Button>
            <Button variant="danger" onClick={() => void disableProject()} disabled={!writer.connected || writer.busy}>{t("Disable Project")}</Button>
          </div>
          <div className="field-hint">{projectStatus}</div>
        </Card>

        <Card title={t("Offline Write")}>
          <div className="button-row">
            <Button variant="primary" onClick={() => void startOffline()} disabled={!writer.connected || writer.busy}>{t("Start offline write")}</Button>
            <Button onClick={() => void pollOfflineStatus()} disabled={!writer.connected || writer.busy}>{t("Query status")}</Button>
            <Button onClick={stopPolling} disabled={!polling}>{t("Stop polling")}</Button>
          </div>
          <ProgressBar value={offlineProgress} label={t("Progress")} />
          <div className="field-hint">{offlineStatus || t("Not started")}</div>
        </Card>
      </div>

      <div className="grid-2">
        <Card title={t("Switch Project (PWX1)")}>
          <div className="grid-2">
            <Field label={t("Project name")}><input className="input" value={switchName} onChange={(event) => setSwitchName(event.target.value)} /></Field>
            <Field label={t("Password")}><input className="input" type="password" value={switchPassword} onChange={(event) => setSwitchPassword(event.target.value)} /></Field>
          </div>
          <div className="button-row" style={{ marginTop: 10 }}>
            <label className="checkbox"><input type="checkbox" checked={switchReload} onChange={(event) => setSwitchReload(event.target.checked)} />{t("Reload")}</label>
            <Button onClick={() => void switchProject()} disabled={!writer.connected || writer.busy || !switchName.trim()}>{t("Switch")}</Button>
          </div>
        </Card>

        <Card title={t("Start with Barcode")}>
          <div className="grid-2">
            <Field label={t("Barcode value")}>
              <div className="button-row">
                <input className="input" value={barcodeValue} onChange={(event) => setBarcodeValue(event.target.value)} />
                <label className="button small">
                  {barcodeBusy ? t("Decoding...") : t("Browse")}
                  <input
                    type="file"
                    accept="image/*"
                    hidden
                    onChange={(event) => void decodeBarcodeImage(event.target.files?.[0] ?? null)}
                  />
                </label>
                <Button className="small" onClick={clearBarcode} disabled={!barcodeValue && !barcodeImageUrl}>{t("Clear")}</Button>
              </div>
            </Field>
            <Field label={t("Image preview")}>
              {barcodeImageUrl
                ? <img src={barcodeImageUrl} alt={barcodeImageName} style={{ maxWidth: 180, maxHeight: 100, borderRadius: 8, border: "1px solid var(--line)" }} />
                : <span className="field-hint">{barcodeImageName || t("No image selected")}</span>}
            </Field>
            <Field label={t("Barcode type")}>
              <Select
                ariaLabel={t("Barcode type")}
                value={String(barcodeType)}
                options={Object.entries(BarcodeValueTypeLabels).map(([value, label]) => ({ value, label: t(label) }))}
                onChange={(value) => setBarcodeType(Number(value))}
              />
            </Field>
            <Field label={t("Programming")}>
              <Select
                ariaLabel={t("Programming")}
                value={String(barcodeProgram)}
                options={Object.entries(BarcodeProgramTypeLabels).map(([value, label]) => ({ value, label: t(label) }))}
                onChange={(value) => setBarcodeProgram(Number(value))}
              />
            </Field>
            <Field label={t("Address (required)")}><input className="input" value={barcodeAddress} onChange={(event) => setBarcodeAddress(event.target.value)} /></Field>
          </div>
          <div className={`barcode-align-group ${barcodeAlign ? "is-enabled" : ""}`} role="group" aria-label={t("Enable alignment")}>
            <label className="checkbox barcode-align-toggle">
              <input type="checkbox" checked={barcodeAlign} onChange={(event) => setBarcodeAlign(event.target.checked)} />
              {t("Enable alignment")}
            </label>
            <Field label={t("Align to bytes")} className="barcode-align-field">
              <input className="input" value={barcodeAlignTo} onChange={(event) => setBarcodeAlignTo(event.target.value)} disabled={!barcodeAlign} inputMode="numeric" />
            </Field>
            <Field label={t("Padding byte")} className="barcode-align-field">
              <input className="input" value={barcodePadding} onChange={(event) => setBarcodePadding(event.target.value)} disabled={!barcodeAlign} />
            </Field>
          </div>
          <Button variant="primary" onClick={() => void startBarcode()} disabled={!writer.connected || writer.busy || !barcodeValue.trim()}>{t("Start with barcode")}</Button>
        </Card>
      </div>
    </div>
  );
}
