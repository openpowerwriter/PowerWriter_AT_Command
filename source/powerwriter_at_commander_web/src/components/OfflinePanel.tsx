import { useEffect, useRef, useState } from "react";
import { describeError, formatError } from "../core/errors";
import type { ProjectInfo } from "../core/protocol";
import type { ProjectNameEncoding } from "../core/textEncoding";
import type { WriterState } from "../usePowerWriter";
import { useI18n } from "../i18n-react";
import { Button, Card, DataRow, Field, FilePicker, ProgressBar } from "./Common";
import { Select } from "./Select";

const formatChecksum32 = (value: number) =>
  `0x${(value >>> 0).toString(16).toUpperCase().padStart(8, "0")}`;
const formatChecksum64 = (value: bigint) =>
  `0x${value.toString(16).toUpperCase().padStart(16, "0")}`;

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

  useEffect(() => {
    return () => {
      pollingRef.current = false;
    };
  }, []);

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
      setProjectStatus(error instanceof Error ? error.message : String(error));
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
      setOfflineStatus(`${t("Failed")}: ${formatError(result.errorCode, t(describeError(result.errorCode)))}`);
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

  const encodingOptions = ["auto", "utf-8", "gbk"];

  return (
    <div className="content-stack">
      <Card
        title={t("Project Info")}
        actions={<Button onClick={() => void refreshProject()} disabled={!writer.connected || writer.busy}>{t("Refresh")}</Button>}
      >
        <div className="project-summary-grid">
          <DataRow label={t("Project status")} value={project ? (project.active ? t("Valid") : t("Invalid")) : "-"} />
          <DataRow label={t("Size")} value={project ? `${project.size} ${t("Bytes")}` : "-"} />
          <DataRow label={t("CRC32")} value={project ? formatChecksum32(project.crc32) : "-"} />
        </div>
        {project && !project.legacy ? (
          <>
            <DataRow className="project-name-row" label={t("Project name")} value={project.projectName || "-"} />
            <div className="project-meta-grid">
              <DataRow label={t("Project readback")} value={project.disableReadable ? t("Enabled (password excluded)") : t("Disabled")} />
              <DataRow label={t("Option byte checksum")} value={formatChecksum32(project.optionByteChecksum)} />
              <DataRow label={t("Firmware count")} value={project.firmwaresCount} />
              <DataRow label={t("Total checksum")} value={formatChecksum64(project.totalChecksum)} />
            </div>
            {project.firmwares.length > 0 ? (
              <div className="firmware-table-wrap">
                <table className="firmware-table">
                  <thead>
                    <tr>
                      <th className="firmware-index">#</th>
                      <th>{t("Firmware")}</th>
                      <th>{t("Address")}</th>
                      <th className="firmware-number">{t("Size")}</th>
                      <th>CRC32</th>
                      <th>{t("Checksum")}</th>
                    </tr>
                  </thead>
                  <tbody>
                    {project.firmwares.map((firmware, index) => (
                      <tr key={`${index}-${firmware.firmwareName}`}>
                        <td className="firmware-index mono">{index}</td>
                        <td className="firmware-name">{firmware.firmwareName || "-"}</td>
                        <td className="mono">{formatChecksum32(firmware.flashAddr)}</td>
                        <td className="firmware-number mono">{firmware.flashSize}</td>
                        <td className="mono">{formatChecksum32(firmware.originDataCrc32)}</td>
                        <td className="mono">{formatChecksum64(firmware.originDataChecksum)}</td>
                      </tr>
                    ))}
                  </tbody>
                </table>
              </div>
            ) : null}
          </>
        ) : null}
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
    </div>
  );
}
