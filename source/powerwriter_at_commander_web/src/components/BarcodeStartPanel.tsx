import { useEffect, useRef, useState } from "react";
import { BarcodeProgramTypeLabels, BarcodeValueTypeLabels } from "../core/constants";
import { describeError, formatError } from "../core/errors";
import type { WriterState } from "../usePowerWriter";
import { useI18n } from "../i18n-react";
import { Button, Card, Field, ProgressBar, parseNumber } from "./Common";
import { Select } from "./Select";

export function BarcodeStartPanel({ writer }: { writer: WriterState }) {
  const { t } = useI18n();
  const [offlineStatus, setOfflineStatus] = useState("");
  const [offlineProgress, setOfflineProgress] = useState(0);
  const pollingRef = useRef(false);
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

  const pollOfflineStatus = async () => {
    if (!writer.client) return;
    let result;
    try {
      result = await writer.client.offlineStatus();
    } catch (error) {
      setOfflineStatus(error instanceof Error ? error.message : String(error));
      pollingRef.current = false;
      return;
    }
    if (!result) return;
    if (result.state === 0) {
      setOfflineStatus(t("Completed"));
      setOfflineProgress(100);
      pollingRef.current = false;
      return;
    }
    if (result.state === 2) {
      setOfflineStatus(`${t("Failed")}: ${formatError(result.errorCode, t(describeError(result.errorCode)))}`);
      pollingRef.current = false;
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
    const tick = async () => {
      if (!pollingRef.current) return;
      await pollOfflineStatus();
      if (pollingRef.current) window.setTimeout(() => void tick(), 350);
    };
    void tick();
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
      setOfflineProgress(0);
      startPolling();
    }
  };

  return (
    <div className="content-stack">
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
        <ProgressBar value={offlineProgress} label={t("Progress")} />
        <div className="field-hint">{offlineStatus || t("Not started")}</div>
      </Card>
    </div>
  );
}
