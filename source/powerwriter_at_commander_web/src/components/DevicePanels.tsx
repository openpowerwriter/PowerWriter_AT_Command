import { useEffect, useState } from "react";
import type { WriterConfig, WriterInfo } from "../core/protocol";
import {
  ClockTypeLabels,
  EraseTypeLabels,
  OBUpdateTypeLabels,
  OutputVextLabels,
  ResetTypeLabels,
} from "../core/constants";
import type { WriterState } from "../usePowerWriter";
import { useI18n } from "../i18n-react";
import { Button, Card, DataRow, Field, Modal, parseNumber } from "./Common";
import { Select } from "./Select";

const emptyConfig: WriterConfig = {
  targetVendor: "",
  targetSeries: "",
  targetModel: "",
  eraseType: 0,
  outputVextType: 1,
  clockType: 1,
  buzzerEnable: 0,
  obUpdateType: 0,
  limitNumberEnable: 0,
  limitNumber: 0,
  targetAutoEnable: 0,
  targetAutoInDebounce: 0,
  targetAutoOutDebounce: 0,
  disablePowerAp: 0,
  runAp: 0,
  powerOnDebounce: 0,
  powerOffDebounce: 0,
  resetType: 3,
};

export function DeviceInfoPanel({ writer }: { writer: WriterState }) {
  const { t } = useI18n();
  const [info, setInfo] = useState<WriterInfo | null>(null);
  const [showAbout, setShowAbout] = useState(false);

  const refresh = async () => {
    const result = await writer.run(t("Reading..."), (client) => client.getWriterInfo(), t("Operation completed"));
    if (result) setInfo(result);
  };

  useEffect(() => {
    if (writer.connected) void refresh();
    // eslint-disable-next-line react-hooks/exhaustive-deps
  }, [writer.connected]);

  return (
    <>
      <div className="content-stack">
        <Card
          title={t("Device Info")}
          subtitle={t("PowerWriter")}
          actions={<Button variant="primary" onClick={() => void refresh()} disabled={!writer.connected || writer.busy}>{t("Refresh info")}</Button>}
        >
          {!info ? (
            <div className="empty">{writer.connected ? t("Not read yet") : t("Connect to a device first")}</div>
          ) : (
            <div className="data-list">
              <DataRow label={t("Model")} value={info.oem || "-"} />
              <DataRow label={t("Serial number SN")} value={info.sn || "-"} />
              <DataRow label={t("Hardware version")} value={info.hardwareVersion || "-"} />
              <DataRow label={t("Bootloader")} value={info.bootloaderVersion || "-"} />
              <DataRow label={t("Interface firmware")} value={info.interfaceVersion || "-"} />
              <DataRow label={t("AT encryption")} value={writer.client?.encrypt ? t("Enabled") : t("Disabled")} />
              <DataRow label={t("Bound library")} value="TypeScript / Web Serial" />
            </div>
          )}
        </Card>
        <Card>
          <div className="button-row">
            <Button onClick={() => setShowAbout(true)}>{t("About")}</Button>
            <Button onClick={() => void refresh()} disabled={!writer.connected || writer.busy}>{t("Refresh info")}</Button>
          </div>
        </Card>
      </div>
      {showAbout && (
        <Modal title={t("About")} onClose={() => setShowAbout(false)}>
          <p className="muted" style={{ lineHeight: 1.7 }}>
            {t("About text")}
          </p>
          <p className="muted">
            {t("Protocol reference")}:{" "}
            <a href="https://docs.powerwriter.com" target="_blank" rel="noreferrer">docs.powerwriter.com</a>
          </p>
        </Modal>
      )}
    </>
  );
}

export function DeviceConfigPanel({ writer }: { writer: WriterState }) {
  const { t } = useI18n();
  const [config, setConfig] = useState<WriterConfig>(emptyConfig);
  const [baudRate, setBaudRate] = useState("115200");

  const read = async () => {
    const result = await writer.run(t("Reading..."), (client) => client.getWriterConfig(), t("Operation completed"));
    if (result) setConfig(result);
  };

  useEffect(() => {
    if (writer.connected) void read();
    // eslint-disable-next-line react-hooks/exhaustive-deps
  }, [writer.connected]);

  const apply = async () => {
    await writer.run(t("Writing..."), (client) => client.setWriterConfig(config), t("Operation completed"));
  };

  const setBaud = async () => {
    const value = parseNumber(baudRate);
    if (!value || value < 1200) return;
    await writer.run(t("Writing..."), (client) => client.setBaudRate(value), t("Operation completed"));
  };

  const update = <K extends keyof WriterConfig>(key: K, value: WriterConfig[K]) => {
    setConfig((current) => ({ ...current, [key]: value }));
  };

  const resetOptions = Object.entries(ResetTypeLabels)
    .filter(([value]) => Number(value) <= 7)
    .map(([value, label]) => ({ value: Number(value), label: t(label) }));

  return (
    <div className="content-stack">
      <div className="grid-2">
        <Card title={t("Device Config")} subtitle={t("Basic Settings")}>
          <div className="data-list">
            <Field label={t("Vendor")}><input className="input" value={config.targetVendor} disabled /></Field>
            <Field label={t("Series")}><input className="input" value={config.targetSeries} disabled /></Field>
            <Field label={t("Model name")}><input className="input" value={config.targetModel} disabled /></Field>
          </div>
          <div className="separator" />
          <div className="grid-2">
            <Field label={t("Erase mode")}>
              <Select
                ariaLabel={t("Erase mode")}
                value={String(config.eraseType)}
                options={Object.entries(EraseTypeLabels).map(([value, label]) => ({ value, label: t(label) }))}
                onChange={(value) => update("eraseType", Number(value))}
              />
            </Field>
            <Field label={t("Output VEXT")}>
              <Select
                ariaLabel={t("Output VEXT")}
                value={String(config.outputVextType)}
                options={Object.entries(OutputVextLabels).map(([value, label]) => ({ value, label: t(label) }))}
                onChange={(value) => update("outputVextType", Number(value))}
              />
            </Field>
            <Field label={t("Target clock")}>
              <Select
                ariaLabel={t("Target clock")}
                value={String(config.clockType)}
                options={Object.entries(ClockTypeLabels).map(([value, label]) => ({ value, label: t(label) }))}
                onChange={(value) => update("clockType", Number(value))}
              />
            </Field>
            <Field label={t("OptionByte update")}>
              <Select
                ariaLabel={t("OptionByte update")}
                value={String(config.obUpdateType)}
                options={Object.entries(OBUpdateTypeLabels).map(([value, label]) => ({ value, label: t(label) }))}
                onChange={(value) => update("obUpdateType", Number(value))}
              />
            </Field>
          </div>
          <label className="checkbox" style={{ marginTop: 12 }}>
            <input type="checkbox" checked={Boolean(config.buzzerEnable)} onChange={(event) => update("buzzerEnable", event.target.checked ? 1 : 0)} />
            {t("Buzzer")}
          </label>
        </Card>

        <Card title={t("Offline Settings")} subtitle={t("Output Control")}>
          <div className="data-list">
            <DataRow label={t("Count limit")} value={config.limitNumberEnable ? t("On") : t("Off")} />
            <DataRow label={t("Remaining count")} value={config.limitNumber} />
          </div>
          <div className="separator" />
          <label className="checkbox">
            <input type="checkbox" checked={Boolean(config.targetAutoEnable)} onChange={(event) => update("targetAutoEnable", event.target.checked ? 1 : 0)} />
            {t("Auto target detect")}
          </label>
          <div className="grid-2" style={{ marginTop: 12 }}>
            <Field label={t("Insertion debounce (ms)")}>
              <input className="input" type="number" value={config.targetAutoInDebounce} onChange={(event) => update("targetAutoInDebounce", Number(event.target.value))} />
            </Field>
            <Field label={t("Removal debounce (ms)")}>
              <input className="input" type="number" value={config.targetAutoOutDebounce} onChange={(event) => update("targetAutoOutDebounce", Number(event.target.value))} />
            </Field>
          </div>
          <div className="separator" />
          <label className="checkbox"><input type="checkbox" checked={Boolean(config.disablePowerAp)} onChange={(event) => update("disablePowerAp", event.target.checked ? 1 : 0)} />{t("Power off after write")}</label>
          <label className="checkbox" style={{ marginTop: 8 }}><input type="checkbox" checked={Boolean(config.runAp)} onChange={(event) => update("runAp", event.target.checked ? 1 : 0)} />{t("Run after write")}</label>
          <div className="grid-2" style={{ marginTop: 12 }}>
            <Field label={t("Power-on debounce (ms)")}>
              <input className="input" type="number" value={config.powerOnDebounce} onChange={(event) => update("powerOnDebounce", Number(event.target.value))} />
            </Field>
            <Field label={t("Power-off debounce (ms)")}>
              <input className="input" type="number" value={config.powerOffDebounce} onChange={(event) => update("powerOffDebounce", Number(event.target.value))} />
            </Field>
          </div>
          <Field label={t("Reset pin control")} hint={t("Same 0-7 reset modes as Online Operations.")} className="field">
            <Select
              ariaLabel={t("Reset pin control")}
              value={String(config.resetType)}
              options={resetOptions.map((item) => ({ value: String(item.value), label: item.label }))}
              onChange={(value) => update("resetType", Number(value))}
            />
          </Field>
        </Card>
      </div>

      <Card title={t("AT Interface")}>
        <div className="button-row">
          <Field label={t("AT baud rate")}>
            <input className="input" value={baudRate} onChange={(event) => setBaudRate(event.target.value)} inputMode="numeric" />
          </Field>
          <Button onClick={() => void setBaud()} disabled={!writer.connected || writer.busy}>{t("Set baud rate")}</Button>
          <span className="field-hint">{t("The device replies at the old baud rate first; the host serial port then switches automatically.")}</span>
        </div>
        <div className="separator" />
        <div className="button-row">
          <Button onClick={() => void read()} disabled={!writer.connected || writer.busy}>{t("Read config")}</Button>
          <Button variant="primary" onClick={() => void apply()} disabled={!writer.connected || writer.busy}>{t("Apply config")}</Button>
          <span className="field-hint">{t("Reset pin control")}: {t(ResetTypeLabels[config.resetType] ?? String(config.resetType))}</span>
        </div>
      </Card>
    </div>
  );
}
