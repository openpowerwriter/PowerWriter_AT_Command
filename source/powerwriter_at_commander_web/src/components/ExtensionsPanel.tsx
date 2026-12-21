import type { WriterState } from "../usePowerWriter";
import { EXTENSION_TABS, type ExtensionTabId } from "../tabs";
import { useI18n } from "../i18n-react";
import { I2CPanel } from "./I2CPanel";
import { TargetChecksumPanel } from "./TargetChecksumPanel";
import { ExtensionActionsPanel } from "./ExtensionActionsPanel";
import { BarcodeStartPanel } from "./BarcodeStartPanel";

export function ExtensionsPanel({
  writer,
  activeTab,
  onTabChange,
}: {
  writer: WriterState;
  activeTab: ExtensionTabId;
  onTabChange: (tab: ExtensionTabId) => void;
}) {
  const { t } = useI18n();
  return (
    <div className="content-stack">
      <div className="subtabs" role="tablist" aria-label={t("Extensions")}>
        {EXTENSION_TABS.map((item) => (
          <button
            key={item.id}
            type="button"
            role="tab"
            data-extension-tab={item.id}
            aria-selected={activeTab === item.id}
            className={`subtab ${activeTab === item.id ? "active" : ""}`}
            onClick={() => onTabChange(item.id)}
          >
            {t(item.label)}
          </button>
        ))}
      </div>
      {activeTab === "i2c" && <I2CPanel writer={writer} />}
      {activeTab === "checksum" && <TargetChecksumPanel writer={writer} />}
      {activeTab === "actions" && <ExtensionActionsPanel writer={writer} />}
      {activeTab === "barcode" && <BarcodeStartPanel writer={writer} />}
    </div>
  );
}
