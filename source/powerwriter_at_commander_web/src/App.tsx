import { useEffect, useMemo, useRef, useState } from "react";
import { detectBrowserSupport } from "./browserSupport";
import { useI18n } from "./i18n-react";
import { LANGUAGES } from "./i18n";
import { useTheme } from "./theme-react";
import { usePowerWriter } from "./usePowerWriter";
import { ConnectionBar } from "./components/ConnectionBar";
import { DeviceConfigPanel, DeviceInfoPanel } from "./components/DevicePanels";
import { OnlinePanel } from "./components/OnlinePanel";
import { OfflinePanel } from "./components/OfflinePanel";
import { BroadcastPanel } from "./components/BroadcastPanel";
import { I2CPanel } from "./components/I2CPanel";
import { TargetChecksumPanel } from "./components/TargetChecksumPanel";
import { WorkflowPanel } from "./components/WorkflowPanel";
import { LogPanel } from "./components/LogPanel";
import { SidebarResources } from "./components/Resources";
import { NavIcon } from "./components/NavIcons";
import { Button, Modal } from "./components/Common";
import { Select } from "./components/Select";

const tabs = [
  { id: "info", label: "Device Info", icon: "device-info" },
  { id: "config", label: "Device Config", icon: "device-config" },
  { id: "online", label: "Online Operations", icon: "online-operations" },
  { id: "offline", label: "Offline Programming", icon: "offline-programming" },
  { id: "broadcast", label: "Broadcast", icon: "broadcast" },
  { id: "i2c", label: "I2C Pass-through", icon: "i2c" },
  { id: "checksum", label: "Target Checksum", icon: "checksum" },
  { id: "workflow", label: "Sample Workflow", icon: "sample-workflow" },
] as const;

type TabId = (typeof tabs)[number]["id"];

export default function App() {
  const { t, language, setLanguage } = useI18n();
  const { theme, toggle: toggleTheme } = useTheme();
  const writer = usePowerWriter();
  const support = useMemo(() => detectBrowserSupport(), []);
  const compactLayout = useMediaQuery("(max-width: 980px)");
  const requestedTab = new URLSearchParams(location.search).get("tab");
  const [tab, setTab] = useState<TabId>(
    tabs.some((item) => item.id === requestedTab) ? requestedTab as TabId : "info",
  );
  const [copied, setCopied] = useState(false);
  const [showAbout, setShowAbout] = useState(false);
  const demoStarted = useRef(false);

  useEffect(() => {
    if (demoStarted.current) return;
    if (new URLSearchParams(location.search).get("demo") !== "1") return;
    demoStarted.current = true;
    void writer.connectDemo({ baudRate: 9600, encrypt: false, keyHex: "", ivHex: "" }).catch(() => undefined);
  }, [writer]);

  const copyUrl = async () => {
    try {
      await navigator.clipboard.writeText(location.href);
      setCopied(true);
      setTimeout(() => setCopied(false), 1600);
    } catch {
      /* clipboard may be unavailable */
    }
  };

  return (
    <div className={`app-shell ${support.supported ? "has-log-dock" : ""}`}>
      {!support.supported ? (
        <>
          <header className="topbar">
            <Brand t={t} />
            <div className="topbar-spacer" />
            <div className="topbar-controls">
              <PreferenceControls
                language={language}
                setLanguage={setLanguage}
                theme={theme}
                toggleTheme={toggleTheme}
                t={t}
              />
            </div>
          </header>
          <UnsupportedBrowser support={support} copyUrl={copyUrl} copied={copied} />
        </>
      ) : (
        <div className="layout">
          <aside className="sidebar" aria-label={t("Navigation")}>
            <Brand t={t} />
            <div className="sidebar-nav">
              <div className="sidebar-group-label">{t("Workspace")}</div>
              {tabs.map((item) => (
                <button
                  key={item.id}
                  type="button"
                  data-tab={item.id}
                  className={`nav-button ${tab === item.id ? "active" : ""}`}
                  onClick={() => setTab(item.id)}
                >
                  <span className="nav-icon"><NavIcon name={item.icon} /></span>
                  {t(item.label)}
                </button>
              ))}
              <button
                type="button"
                className="nav-button"
                onClick={() => setShowAbout(true)}
              >
                <span className="nav-icon"><NavIcon name="about" /></span>
                {t("About")}
              </button>
            </div>
            <div className={`sidebar-connection-status ${writer.connected ? "connected" : writer.connecting ? "connecting" : "disconnected"}`}>
              <span className={`dot ${writer.connected ? "ok" : writer.connecting ? "" : "error"}`} />
              <span>
                {writer.connected
                  ? t(writer.client?.encrypt ? "Connected (encrypted)" : "Connected (plaintext)")
                  : writer.connecting
                    ? t("Connecting...")
                    : t("Not connected")}
              </span>
            </div>
            <div className="sidebar-preferences">
              <PreferenceControls
                language={language}
                setLanguage={setLanguage}
                theme={theme}
                toggleTheme={toggleTheme}
                t={t}
              />
            </div>
            <SidebarResources />
          </aside>
          <div className="workspace-shell">
            <header className="topbar workspace-topbar">
              {!compactLayout && (
                <div className="workspace-connection">
                  <ConnectionBar writer={writer} />
                </div>
              )}
            </header>
            <main className="workspace">
              <div className="workspace-content">
                <div className="content-stack">
                  {compactLayout && <ConnectionBar writer={writer} />}
                  {tab === "info" && <DeviceInfoPanel writer={writer} />}
                  {tab === "config" && <DeviceConfigPanel writer={writer} />}
                  {tab === "online" && <OnlinePanel writer={writer} />}
                  {tab === "offline" && <OfflinePanel writer={writer} />}
                  {tab === "broadcast" && <BroadcastPanel writer={writer} />}
                  {tab === "i2c" && <I2CPanel writer={writer} />}
                  {tab === "checksum" && <TargetChecksumPanel writer={writer} />}
                  {tab === "workflow" && <WorkflowPanel writer={writer} />}
                </div>
              </div>
              <LogPanel writer={writer} />
            </main>
          </div>
        </div>
      )}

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

      <div className="toast-stack">
        {writer.error && (
          <div className="toast error">
            <span>{writer.error}</span>
            <div className="spacer" />
            <button className="toast-close" type="button" onClick={writer.dismissError}>×</button>
          </div>
        )}
        {writer.notice && !writer.error && (
          <div className="toast">
            <span>{writer.notice}</span>
            <div className="spacer" />
            <button className="toast-close" type="button" onClick={writer.dismissNotice}>×</button>
          </div>
        )}
      </div>
    </div>
  );
}

function useMediaQuery(query: string): boolean {
  const [matches, setMatches] = useState(() =>
    typeof window !== "undefined" && window.matchMedia(query).matches,
  );

  useEffect(() => {
    if (typeof window === "undefined") return;
    const media = window.matchMedia(query);
    const update = () => setMatches(media.matches);
    update();
    media.addEventListener("change", update);
    return () => media.removeEventListener("change", update);
  }, [query]);

  return matches;
}

function Brand({ t }: { t: ReturnType<typeof useI18n>["t"] }) {
  return (
    <div className="brand">
      <div className="brand-mark" aria-hidden="true">
        <svg viewBox="0 0 24 24" fill="none" stroke="currentColor" strokeWidth="1.6" strokeLinecap="round" strokeLinejoin="round">
          <rect x="6.5" y="6.5" width="11" height="11" rx="3" fill="rgba(255, 255, 255, 0.22)" />
          <path d="M9 3v3.5M12 3v3.5M15 3v3.5M9 17.5V21M12 17.5V21M15 17.5V21M3 9h3.5M3 12h3.5M3 15h3.5M17.5 9H21M17.5 12H21M17.5 15H21" />
          <path d="M13.2 7.8 9.6 12.8h2.2l-.9 3.4 3.6-4.9h-2.2l.9-3.5Z" fill="currentColor" stroke="none" />
        </svg>
      </div>
      <div>
        <div className="brand-title">PowerWriter AT</div>
        <div className="brand-subtitle">{t("Open AT Web Console")}</div>
      </div>
    </div>
  );
}

function PreferenceControls({
  language,
  setLanguage,
  theme,
  toggleTheme,
  t,
}: {
  language: ReturnType<typeof useI18n>["language"];
  setLanguage: ReturnType<typeof useI18n>["setLanguage"];
  theme: ReturnType<typeof useTheme>["theme"];
  toggleTheme: ReturnType<typeof useTheme>["toggle"];
  t: ReturnType<typeof useI18n>["t"];
}) {
  return (
    <>
      <Select
        className="language-select"
        value={language}
        options={LANGUAGES.map((item) => ({ value: item.code, label: item.name }))}
        onChange={(value) => setLanguage(value as import("./i18n").Language)}
        ariaLabel={t("Language")}
        title={t("Language")}
      />
      <button
        type="button"
        className="theme-toggle"
        onClick={toggleTheme}
        title={t("Switch theme")}
        aria-label={t("Switch theme")}
      >
        {theme === "dark" ? (
          <svg viewBox="0 0 24 24" fill="none" stroke="currentColor" strokeWidth="1.8" strokeLinecap="round" aria-hidden="true">
            <circle cx="12" cy="12" r="4" />
            <path d="M12 2v2M12 20v2M4.93 4.93l1.41 1.41M17.66 17.66l1.41 1.41M2 12h2M20 12h2M4.93 19.07l1.41-1.41M17.66 6.34l1.41-1.41" />
          </svg>
        ) : (
          <svg viewBox="0 0 24 24" fill="none" stroke="currentColor" strokeWidth="1.8" strokeLinecap="round" strokeLinejoin="round" aria-hidden="true">
            <path d="M20.5 14.6A8.6 8.6 0 0 1 9.4 3.5 8.6 8.6 0 1 0 20.5 14.6Z" />
          </svg>
        )}
      </button>
    </>
  );
}

function UnsupportedBrowser({
  support,
  copyUrl,
  copied,
}: {
  support: ReturnType<typeof detectBrowserSupport>;
  copyUrl: () => Promise<void>;
  copied: boolean;
}) {
  const { t } = useI18n();
  return (
    <main className="unsupported">
      <div className="unsupported-card">
        <div className="unsupported-header">
          <div className="unsupported-icon" aria-hidden="true">
            <svg viewBox="0 0 24 24" fill="none" stroke="currentColor" strokeWidth="1.8" strokeLinecap="round" strokeLinejoin="round">
              <circle cx="12" cy="12" r="8.5" />
              <path d="M12 7.5v5.5M12 16.5v.01" />
            </svg>
          </div>
          <div>
            <h1>{t("Current browser is not supported")}</h1>
            <p className="unsupported-lead">
              {t("This page requires the Web Serial API. Use a Chromium-based desktop browser.")}
            </p>
          </div>
        </div>

        <div className="unsupported-diagnostics">
          <div className="unsupported-diagnostic">
            <span>{t("Detected browser")}</span>
            <strong>{support.name} {support.version || ""}</strong>
          </div>
          <div className="unsupported-diagnostic">
            <span>Web Serial</span>
            <strong className={support.hasWebSerial ? "notice" : "danger-text"}>
              {support.hasWebSerial ? t("Enabled") : t("Web Serial unavailable")}
            </strong>
          </div>
        </div>

        <p className="unsupported-reason">
          {support.reason ? t(support.reason) : t("If your browser is unsupported, use Chrome or Edge desktop 89+.")}
        </p>

        {support.secureContext && (
          <div className="unsupported-browsers">
            <div className="unsupported-section-label">{t("Recommended")}</div>
            <div className="browser-list">
              <a className="browser-link" href="https://www.google.com/chrome/" target="_blank" rel="noreferrer">
                <span>Google Chrome</span><span>→</span>
              </a>
              <a className="browser-link" href="https://www.microsoft.com/edge" target="_blank" rel="noreferrer">
                <span>Microsoft Edge</span><span>→</span>
              </a>
            </div>
          </div>
        )}

        <div className="button-row">
          <Button onClick={() => void copyUrl()}>{copied ? t("Copied") : t("Copy URL")}</Button>
          <Button onClick={() => location.reload()}>{t("Retry")}</Button>
        </div>
        <p className="tiny muted">{t("Device operations require explicit authorization.")}</p>
      </div>
    </main>
  );
}
