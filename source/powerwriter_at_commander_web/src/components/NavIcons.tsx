import type { ReactNode } from "react";

export type NavIconName =
  | "device-info"
  | "device-config"
  | "online-operations"
  | "offline-programming"
  | "broadcast"
  | "extensions"
  | "i2c"
  | "checksum"
  | "sample-workflow"
  | "about";

export function NavIcon({ name }: { name: NavIconName }) {
  return <IconFrame>{iconContent(name)}</IconFrame>;
}

function IconFrame({ children }: { children: ReactNode }) {
  return (
    <svg
      viewBox="0 0 24 24"
      fill="none"
      stroke="currentColor"
      strokeWidth="1.8"
      strokeLinecap="round"
      strokeLinejoin="round"
      aria-hidden="true"
    >
      {children}
    </svg>
  );
}

function iconContent(name: NavIconName): ReactNode {
  switch (name) {
    case "device-info":
      return (
        <>
          <rect x="6.5" y="6.5" width="11" height="11" rx="2.5" />
          <path d="M9 3v3.5M12 3v3.5M15 3v3.5M9 17.5V21M12 17.5V21M15 17.5V21M3 9h3.5M3 12h3.5M3 15h3.5M17.5 9H21M17.5 12H21M17.5 15H21" />
          <rect className="icon-fill" x="9" y="9" width="6" height="6" rx="1.2" />
          <circle cx="12" cy="10.7" r="0.65" fill="currentColor" stroke="none" />
          <path d="M12 12.2v2.1" />
        </>
      );
    case "device-config":
      return (
        <>
          <path d="M4 6.5h16M4 12h16M4 17.5h16" opacity="0.55" />
          <circle className="icon-fill" cx="9" cy="6.5" r="2.3" />
          <circle cx="9" cy="6.5" r="2.3" />
          <circle className="icon-fill" cx="15" cy="12" r="2.3" />
          <circle cx="15" cy="12" r="2.3" />
          <circle className="icon-fill" cx="8" cy="17.5" r="2.3" />
          <circle cx="8" cy="17.5" r="2.3" />
        </>
      );
    case "online-operations":
      return (
        <>
          <rect x="3.5" y="4.5" width="17" height="12.5" rx="3" />
          <rect className="icon-fill" x="5.5" y="6.5" width="13" height="8.5" rx="2" />
          <path d="M7 11h2.3l1.5-3.2 2.2 6.2 1.4-3H17" />
          <path d="M9 20.5h6M12 17v3.5" />
        </>
      );
    case "offline-programming":
      return (
        <>
          <path d="M12 3v8.5" />
          <path d="m8.5 8.5 3.5 3.5 3.5-3.5" />
          <path d="M4.5 13.5v4A2.5 2.5 0 0 0 7 20h10a2.5 2.5 0 0 0 2.5-2.5v-4" />
          <path className="icon-fill" d="M7.5 15.5h9v3.5h-9z" />
          <path d="M8 17.2h.01M10 17.2h.01" />
        </>
      );
    case "broadcast":
      return (
        <>
          <circle className="icon-fill" cx="12" cy="12" r="2.6" />
          <circle cx="12" cy="12" r="2.6" />
          <path d="M8.3 8.3a5.2 5.2 0 0 0 0 7.4M15.7 8.3a5.2 5.2 0 0 1 0 7.4" />
          <path d="M5.4 5.4a9.3 9.3 0 0 0 0 13.2M18.6 5.4a9.3 9.3 0 0 1 0 13.2" />
        </>
      );
    case "extensions":
      return (
        <>
          <rect x="3.5" y="3.5" width="7" height="7" rx="1.8" />
          <rect className="icon-fill" x="13.5" y="3.5" width="7" height="7" rx="1.8" />
          <rect x="13.5" y="13.5" width="7" height="7" rx="1.8" />
          <rect className="icon-fill" x="3.5" y="13.5" width="7" height="7" rx="1.8" />
        </>
      );
    case "i2c":
      return (
        <>
          <rect x="5" y="5" width="14" height="14" rx="3" />
          <path d="M5 9.5H2.5M5 14.5H2.5M19 9.5h2.5M19 14.5h2.5" />
          <path d="M8.5 9.5h7M8.5 14.5h7" />
          <circle className="icon-fill" cx="9.5" cy="9.5" r="1.3" />
          <circle cx="9.5" cy="9.5" r="1.3" />
          <circle className="icon-fill" cx="14.5" cy="14.5" r="1.3" />
          <circle cx="14.5" cy="14.5" r="1.3" />
        </>
      );
    case "checksum":
      return (
        <>
          <path d="M12 3 5 6v5.2c0 4.4 2.9 8.1 7 9.8 4.1-1.7 7-5.4 7-9.8V6l-7-3Z" />
          <path className="icon-fill" d="m8.6 12.1 2.3 2.3 4.6-5" />
          <path d="m8.6 12.1 2.3 2.3 4.6-5" />
        </>
      );
    case "sample-workflow":
      return (
        <>
          <rect x="3" y="4" width="6.5" height="5" rx="1.5" />
          <rect x="14.5" y="4" width="6.5" height="5" rx="1.5" />
          <rect className="icon-fill" x="8.75" y="15" width="6.5" height="5" rx="1.5" />
          <rect x="8.75" y="15" width="6.5" height="5" rx="1.5" />
          <path d="M6.25 9v3.5h11.5V9M12 12.5V15" />
          <path d="m10.9 16.7 2.4 1.4-2.4 1.4z" fill="currentColor" stroke="none" />
        </>
      );
    case "about":
      return (
        <>
          <circle cx="12" cy="12" r="8.5" />
          <path d="M12 10.8v5.2" />
          <circle cx="12" cy="7.8" r="0.8" fill="currentColor" stroke="none" />
        </>
      );
  }
}
