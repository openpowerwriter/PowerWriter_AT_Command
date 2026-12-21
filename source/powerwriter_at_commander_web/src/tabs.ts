export const tabs = [
  { id: "info", label: "Device Info", icon: "device-info" },
  { id: "config", label: "Device Config", icon: "device-config" },
  { id: "online", label: "Online Operations", icon: "online-operations" },
  { id: "offline", label: "Offline Programming", icon: "offline-programming" },
  { id: "broadcast", label: "Broadcast", icon: "broadcast" },
  { id: "extensions", label: "Extensions", icon: "extensions" },
  { id: "workflow", label: "Sample Workflow", icon: "sample-workflow" },
] as const;

export type TabId = (typeof tabs)[number]["id"];

export const EXTENSION_TABS = [
  { id: "i2c", label: "I2C Pass-through" },
  { id: "checksum", label: "Target Checksum" },
  { id: "actions", label: "Extension Actions" },
  { id: "barcode", label: "Barcode Start" },
] as const;

export type ExtensionTabId = (typeof EXTENSION_TABS)[number]["id"];

const LEGACY_EXTENSION_TABS: Record<string, ExtensionTabId> = {
  i2c: "i2c",
  checksum: "checksum",
};

function isExtensionTabId(value: string | null): value is ExtensionTabId {
  return value !== null && EXTENSION_TABS.some((item) => item.id === value);
}

export function resolveInitialTab(search: string): {
  tab: TabId;
  extensionTab: ExtensionTabId;
} {
  const params = new URLSearchParams(search);
  const requestedTab = params.get("tab");
  const requestedExtension = params.get("ext");
  const legacyExtension = requestedTab !== null
    ? LEGACY_EXTENSION_TABS[requestedTab]
    : undefined;
  const extensionTab: ExtensionTabId = legacyExtension
    ?? (isExtensionTabId(requestedExtension) ? requestedExtension : "i2c");
  if (legacyExtension) {
    return { tab: "extensions", extensionTab };
  }
  if (requestedTab === "extensions") {
    return { tab: "extensions", extensionTab };
  }
  if (requestedTab !== null && tabs.some((item) => item.id === requestedTab)) {
    return { tab: requestedTab as TabId, extensionTab };
  }
  return { tab: "info", extensionTab };
}
