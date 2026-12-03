export interface BrowserSupport {
  name: string;
  version: number;
  isChromium: boolean;
  hasWebSerial: boolean;
  secureContext: boolean;
  supported: boolean;
  reason?: string;
}

export function detectBrowserSupport(): BrowserSupport {
  const ua = typeof navigator !== "undefined" ? navigator.userAgent : "";
  const hasWebSerial = typeof navigator !== "undefined" && Boolean(navigator.serial);
  const secureContext =
    typeof window !== "undefined" &&
    (window.isSecureContext ||
      location.protocol === "https:" ||
      ["localhost", "127.0.0.1", "::1"].includes(location.hostname));

  let name = "Unknown";
  let version = 0;
  let isChromium = false;

  const edge = ua.match(/Edg\/(\d+)/);
  const chrome = ua.match(/Chrome\/(\d+)/);
  const opera = ua.match(/OPR\/(\d+)/);
  const firefox = ua.match(/Firefox\/(\d+)/);
  const safari = ua.match(/Version\/(\d+).*Safari/);

  if (edge) {
    name = "Microsoft Edge";
    version = Number(edge[1]);
    isChromium = true;
  } else if (opera) {
    name = "Opera";
    version = Number(opera[1]);
    isChromium = true;
  } else if (chrome) {
    name = "Google Chrome";
    version = Number(chrome[1]);
    isChromium = true;
  } else if (firefox) {
    name = "Mozilla Firefox";
    version = Number(firefox[1]);
  } else if (safari) {
    name = "Safari";
    version = Number(safari[1]);
  }

  let reason: string | undefined;
  let supported = true;
  if (!secureContext) {
    supported = false;
    reason = "Secure context required. Open this page over HTTPS or localhost.";
  } else if (!hasWebSerial) {
    supported = false;
    reason = isChromium
      ? "This Chromium browser does not expose Web Serial. Update to Chrome or Edge desktop 89 or later."
      : "This browser does not support Web Serial. Use Chrome or Edge desktop 89 or later.";
  } else if (isChromium && version > 0 && version < (name === "Opera" ? 75 : 89)) {
    supported = false;
    reason = name === "Opera"
      ? "Web Serial requires Opera 75 or later."
      : "Web Serial requires Chrome or Edge 89 or later.";
  }

  return {
    name,
    version,
    isChromium,
    hasWebSerial,
    secureContext,
    supported,
    reason,
  };
}
