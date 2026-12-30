import { useEffect, useRef, useState } from "react";
import type { PowerWriterClient } from "../core/client";
import { ResetType, ResetTypeLabels, Status } from "../core/constants";
import { describeError, formatError } from "../core/errors";
import type { WriterState } from "../usePowerWriter";
import { useI18n } from "../i18n-react";
import { Button, Card, Field, FilePicker, Modal, ProgressBar, parseNumber } from "./Common";
import { Select } from "./Select";

interface WorkflowSettings {
  readRanges: Array<{ enabled: boolean; address: number; size: number }>;
  reset: boolean;
  resetType: number;
  resetDelay: number;
  vendorOb: boolean;
  erase: boolean;
  sectorErase: boolean;
  sectorAddress: number;
  sectorSize: number;
  write: boolean;
  writeAddress: number;
  writeSize: number;
  readOb: boolean;
  userOb: boolean;
  broadcast: boolean;
  broadcastData: string;
  factorySram: boolean;
  factoryFlash: boolean;
  offlineStart: boolean;
  switchProject: boolean;
  switchReload: boolean;
}

const defaults: WorkflowSettings = {
  readRanges: [
    { enabled: true, address: 0x20001000, size: 2 },
    { enabled: true, address: 0x08001000, size: 32 },
    { enabled: true, address: 0x20001020, size: 32 },
  ],
  reset: true,
  resetType: ResetType.HwCoreReset,
  resetDelay: 200,
  vendorOb: true,
  erase: true,
  sectorErase: true,
  sectorAddress: 0x080015FF,
  sectorSize: 0x1002,
  write: true,
  writeAddress: 0x08000000,
  writeSize: 0x20000,
  readOb: true,
  userOb: true,
  broadcast: true,
  broadcastData: "Hello powerwriter AT\\r\\n",
  factorySram: true,
  factoryFlash: true,
  offlineStart: true,
  switchProject: true,
  switchReload: true,
};

export function WorkflowPanel({ writer }: { writer: WriterState }) {
  const { t } = useI18n();
  const [settings, setSettings] = useState<WorkflowSettings>(() => {
    try {
      const saved = localStorage.getItem("powerwriter-at-web-workflow");
      if (saved) {
        const parsed = JSON.parse(saved) as Partial<WorkflowSettings>;
        if (Array.isArray(parsed.readRanges)) {
          return { ...defaults, ...parsed } as WorkflowSettings;
        }
      }
    } catch {
      /* ignore invalid/stale settings */
    }
    return defaults;
  });
  const [showSettings, setShowSettings] = useState(false);
  const [status, setStatus] = useState("");
  const [progress, setProgress] = useState(0);
  const [running, setRunning] = useState(false);
  const [projectFile, setProjectFile] = useState<File | null>(null);
  const stopRef = useRef(false);

  useEffect(() => {
    try {
      localStorage.setItem("powerwriter-at-web-workflow", JSON.stringify(settings));
    } catch {
      /* storage may be unavailable */
    }
  }, [settings]);

  const checkStop = () => {
    if (stopRef.current) throw new Error(t("Stopped by user"));
  };

  const runSafe = async () => {
    stopRef.current = false;
    setRunning(true);
    setStatus(t("Safe workflow"));
    setProgress(0);
    const result = await writer.run(t("Safe workflow"), async (client) => {
      await client.getWriterInfo();
      await client.targetConnect();
      for (let i = 0; i < 40; i += 1) {
        checkStop();
        if (await client.targetStatus()) break;
        await new Promise((resolve) => setTimeout(resolve, 200));
      }
      await client.targetGetId();
      for (const range of settings.readRanges) {
        if (!range.enabled || range.size <= 0) continue;
        checkStop();
        await client.targetRead(range.address, range.size);
      }
      return true;
    }, t("Safe workflow completed."));
    setRunning(false);
    setStatus(result ? t("Safe workflow completed.") : t("Failed"));
    if (result) setProgress(100);
  };

  const runFull = async () => {
    if (!window.confirm(t("This operation may change the device or target state.") + "\n" + t("Continue"))) return;
    stopRef.current = false;
    setRunning(true);
    setStatus(t("Full workflow"));
    setProgress(0);
    let projectData: Uint8Array | undefined;
    if (projectFile) {
      projectData = new Uint8Array(await projectFile.arrayBuffer());
    }
    const result = await writer.run(t("Full workflow"), async (client) => {
      await client.getWriterInfo();
      try {
        await client.getWriterConfig();
      } catch {
        /* optional */
      }
      await client.targetConnect();
      if (!(await waitTarget(client, stopRef))) throw new Error(t("Target not connected"));
      await client.targetGetId();
      for (const range of settings.readRanges) {
        if (range.enabled && range.size > 0) await client.targetRead(range.address, range.size);
      }
      if (settings.reset) {
        await client.targetReset(settings.resetType);
        await sleep(settings.resetDelay);
        await client.targetConnect();
        if (!(await waitTarget(client, stopRef))) throw new Error(t("Target not connected"));
      }
      if (settings.vendorOb) await client.targetWriteVendorOptionByte();
      if (settings.erase) await client.targetErase(10000);
      if (settings.sectorErase) await client.targetEraseSector(settings.sectorAddress, settings.sectorSize, 10000);
      if (settings.write && settings.writeSize > 0) {
        const data = new Uint8Array(settings.writeSize);
        crypto.getRandomValues(data.subarray(0, Math.min(data.length, 65536)));
        await client.targetWrite(settings.writeAddress, data, true, (processed, total) => {
          setProgress(total ? (processed / total) * 90 : 0);
        });
      }
      if (settings.readOb) await client.targetReadOptionByte();
      if (settings.userOb) await client.targetWriteUserOptionByte();
      if (settings.broadcast) {
        await client.broadcast(new TextEncoder().encode(settings.broadcastData.replaceAll("\\r", "\r").replaceAll("\\n", "\n")), 0, false, false);
      }
      if (settings.factorySram) await client.factoryRunSram();
      if (settings.factoryFlash) await client.factoryRunFlash();
      if (projectData && projectData.length) {
        await client.projectLoad(projectFile!.name, projectData, "", (processed, total) => {
          setProgress(total ? (processed / total) * 95 : 0);
        });
      }
      if (settings.offlineStart) {
        await client.offlineStart();
        const deadline = Date.now() + 120000;
        while (Date.now() < deadline) {
          checkStop();
          const offline = await client.offlineStatus();
          if (offline.state === Status.Ok) break;
          if (offline.state === Status.Error) throw new Error(`${t("Offline programming failed")}: ${formatError(offline.errorCode, t(describeError(offline.errorCode)))}`);
          if (offline.progress?.total) setProgress((offline.progress.processed / offline.progress.total) * 100);
          await sleep(300);
        }
      }
      if (settings.switchProject && projectFile) {
        await client.projectSwitch(projectFile.name, "", settings.switchReload);
      }
      return true;
    }, t("Full workflow completed."));
    setRunning(false);
    setStatus(result ? t("Full workflow completed.") : t("Failed"));
    if (result) setProgress(100);
  };

  const stop = () => {
    stopRef.current = true;
    setStatus(t("Workflow stopped."));
  };

  const updateRange = (index: number, patch: Partial<WorkflowSettings["readRanges"][number]>) => {
    setSettings((current) => ({
      ...current,
      readRanges: current.readRanges.map((item, itemIndex) => itemIndex === index ? { ...item, ...patch } : item),
    }));
  };

  return (
    <div className="content-stack">
      <Card
        title={t("Sample Workflow")}
        subtitle={t("API call order and dependencies")}
        actions={<Button onClick={() => setShowSettings(true)}>{t("Batch test settings")}</Button>}
      >
        <div className="button-row">
          <Button variant="primary" onClick={() => void runSafe()} disabled={!writer.connected || writer.busy || running}>{t("Run safe workflow")}</Button>
          <Button variant="danger" onClick={() => void runFull()} disabled={!writer.connected || writer.busy || running}>{t("Run full workflow (destructive)")}</Button>
          <Button onClick={stop} disabled={!running}>{t("Stop")}</Button>
          <span className="field-hint">{status || t("Not running")}</span>
        </div>
        <ProgressBar value={progress} label={t("Progress")} />
        <div className="separator" />
        <Field label={t("Project")} hint={t("The full workflow erases/writes Flash, writes OptionByte and loads an offline project.")}>
          <FilePicker
            fileName={projectFile?.name}
            placeholder={t("No file selected")}
            buttonLabel={t("Browse")}
            accept=".pkg,application/octet-stream"
            onSelect={setProjectFile}
          />
        </Field>
        <div className="field-hint">
          {t("Target")}: {settings.writeAddress ? `0x${settings.writeAddress.toString(16).toUpperCase()}` : "-"} ·{" "}
          {projectFile?.name ?? t("No file selected")}
        </div>
      </Card>

      {showSettings && (
        <Modal
          title={t("Batch test settings")}
          onClose={() => setShowSettings(false)}
          footer={<Button variant="primary" onClick={() => setShowSettings(false)}>{t("Save")}</Button>}
        >
          <Field label={t("Safe workflow")}>
            <div className="data-list">
              {settings.readRanges.map((range, index) => (
                <div className="button-row" key={index}>
                  <label className="checkbox">
                    <input type="checkbox" checked={range.enabled} onChange={(event) => updateRange(index, { enabled: event.target.checked })} />
                    {t("Read range")} {index + 1}
                  </label>
                  <input className="input mono" value={`0x${range.address.toString(16).toUpperCase()}`} onChange={(event) => updateRange(index, { address: parseNumber(event.target.value) })} style={{ maxWidth: 140 }} />
                  <input className="input" type="number" value={range.size} onChange={(event) => updateRange(index, { size: Number(event.target.value) })} style={{ maxWidth: 100 }} />
                </div>
              ))}
            </div>
          </Field>
          <div className="separator" />
          <div className="grid-2">
            <Field label={t("Sector")}>
              <input className="input mono" value={`0x${settings.sectorAddress.toString(16).toUpperCase()}`} onChange={(event) => setSettings({ ...settings, sectorAddress: parseNumber(event.target.value) })} />
            </Field>
            <Field label={t("Size")}>
              <input className="input" type="number" value={settings.sectorSize} onChange={(event) => setSettings({ ...settings, sectorSize: Number(event.target.value) })} />
            </Field>
            <Field label={t("Address")}>
              <input className="input mono" value={`0x${settings.writeAddress.toString(16).toUpperCase()}`} onChange={(event) => setSettings({ ...settings, writeAddress: parseNumber(event.target.value) })} />
            </Field>
            <Field label={t("Length")}>
              <input className="input" type="number" value={settings.writeSize} onChange={(event) => setSettings({ ...settings, writeSize: Number(event.target.value) })} />
            </Field>
            <Field label={t("Broadcast")}>
              <input className="input" value={settings.broadcastData} onChange={(event) => setSettings({ ...settings, broadcastData: event.target.value })} />
            </Field>
            <Field label={t("Reset")}>
              <input className="input" type="number" value={settings.resetDelay} onChange={(event) => setSettings({ ...settings, resetDelay: Number(event.target.value) })} />
            </Field>
          </div>
          <div className="separator" />
          <div className="grid-2">
            <label className="checkbox"><input type="checkbox" checked={settings.reset} onChange={(event) => setSettings({ ...settings, reset: event.target.checked })} />{t("Reset")}</label>
            <Field label={t("Reset")}>
              <Select
                ariaLabel={t("Reset")}
                value={String(settings.resetType)}
                options={Object.entries(ResetTypeLabels).map(([value, label]) => ({ value, label: t(label) }))}
                onChange={(value) => setSettings({ ...settings, resetType: Number(value) })}
              />
            </Field>
            <label className="checkbox"><input type="checkbox" checked={settings.vendorOb} onChange={(event) => setSettings({ ...settings, vendorOb: event.target.checked })} />{t("Write vendor default OB")}</label>
            <label className="checkbox"><input type="checkbox" checked={settings.erase} onChange={(event) => setSettings({ ...settings, erase: event.target.checked })} />{t("Chip erase")}</label>
            <label className="checkbox"><input type="checkbox" checked={settings.sectorErase} onChange={(event) => setSettings({ ...settings, sectorErase: event.target.checked })} />{t("Erase sector")}</label>
            <label className="checkbox"><input type="checkbox" checked={settings.write} onChange={(event) => setSettings({ ...settings, write: event.target.checked })} />{t("Write")}</label>
            <label className="checkbox"><input type="checkbox" checked={settings.readOb} onChange={(event) => setSettings({ ...settings, readOb: event.target.checked })} />{t("Read OB")}</label>
            <label className="checkbox"><input type="checkbox" checked={settings.userOb} onChange={(event) => setSettings({ ...settings, userOb: event.target.checked })} />{t("Write user OB")}</label>
            <label className="checkbox"><input type="checkbox" checked={settings.broadcast} onChange={(event) => setSettings({ ...settings, broadcast: event.target.checked })} />{t("Broadcast")}</label>
            <label className="checkbox"><input type="checkbox" checked={settings.factorySram} onChange={(event) => setSettings({ ...settings, factorySram: event.target.checked })} />{t("Run factory SRAM firmware")}</label>
            <label className="checkbox"><input type="checkbox" checked={settings.factoryFlash} onChange={(event) => setSettings({ ...settings, factoryFlash: event.target.checked })} />{t("Run factory Flash firmware")}</label>
            <label className="checkbox"><input type="checkbox" checked={settings.offlineStart} onChange={(event) => setSettings({ ...settings, offlineStart: event.target.checked })} />{t("Start offline write")}</label>
            <label className="checkbox"><input type="checkbox" checked={settings.switchProject} onChange={(event) => setSettings({ ...settings, switchProject: event.target.checked })} />{t("Switch")}</label>
          </div>
        </Modal>
      )}
    </div>
  );
}

async function waitTarget(client: PowerWriterClient, stop: { current: boolean }): Promise<boolean> {
  for (let i = 0; i < 50; i += 1) {
    if (stop.current) return false;
    if (await client.targetStatus()) return true;
    await sleep(200);
  }
  return false;
}

function sleep(ms: number): Promise<void> {
  return new Promise((resolve) => setTimeout(resolve, ms));
}
