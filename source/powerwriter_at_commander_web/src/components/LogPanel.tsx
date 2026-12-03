import { useEffect, useRef, useState } from "react";
import type { LogEntry, WriterState } from "../usePowerWriter";
import { useI18n } from "../i18n-react";
import { Button } from "./Common";

const levelLabels: Record<LogEntry["level"], string> = {
  debug: "[Debug]",
  info: "[Info]",
  warn: "[Warn]",
  error: "[Error]",
};

export function LogPanel({ writer }: { writer: WriterState }) {
  const { t } = useI18n();
  const [showDebug, setShowDebug] = useState(false);
  const entriesRef = useRef<HTMLDivElement>(null);
  const entries = showDebug ? writer.log : writer.log.filter((entry) => entry.level !== "debug");

  const formatEntry = (entry: LogEntry) =>
    `[${entry.time}] ${t(levelLabels[entry.level])} ${entry.message}`;

  useEffect(() => {
    const element = entriesRef.current;
    if (element) element.scrollTop = element.scrollHeight;
  }, [writer.log, showDebug]);

  const save = () => {
    const text = entries.map(formatEntry).join("\n");
    const blob = new Blob([text], { type: "text/plain;charset=utf-8" });
    const url = URL.createObjectURL(blob);
    const anchor = document.createElement("a");
    anchor.href = url;
    anchor.download = `powerwriter-at-web-${new Date().toISOString().replace(/[:.]/g, "-")}.log`;
    anchor.click();
    setTimeout(() => URL.revokeObjectURL(url), 1000);
  };

  return (
    <section className="log-dock" aria-label={t("Log")}>
      <div className="log-dock-header">
        <div className="log-dock-title">
          <span className="log-dock-icon" aria-hidden="true">≡</span>
          {t("Log")}
        </div>
        <label className="checkbox log-dock-filter">
          <input type="checkbox" checked={showDebug} onChange={(event) => setShowDebug(event.target.checked)} />
          {t("Show communication frames")}
        </label>
        <div className="log-dock-actions">
          <Button className="small" onClick={save} disabled={!entries.length}>{t("Save log")}</Button>
          <Button className="small" onClick={writer.clearLog} disabled={!writer.log.length}>{t("Clear")}</Button>
        </div>
      </div>
      <div className="log-entries" ref={entriesRef} role="log">
        {!entries.length && <div className="empty">{t("Log is empty.")}</div>}
        {entries.map((entry) => (
          <div className={`log-entry ${entry.level}`} key={entry.id}>
            <span className="log-time">[{entry.time}]</span>
            <span className="log-level">{t(levelLabels[entry.level])}</span>
            <span className="log-message">{entry.message}</span>
          </div>
        ))}
      </div>
    </section>
  );
}
