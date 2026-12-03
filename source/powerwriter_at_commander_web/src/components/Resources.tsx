import { useI18n } from "../i18n-react";

const resources = [
  {
    id: "at-command",
    label: "AT Command",
    title: "AT Command reference",
    href: "https://docs.powerwriter.com/docs/next/powerwriter_for_arm/reference/ATCommand",
    icon: "document",
  },
  {
    id: "at-cli",
    label: "AT CLI",
    title: "AT CLI guide",
    href: "https://docs.powerwriter.com/docs/next/powerwriter_for_arm/application_note/ATCli",
    icon: "terminal",
  },
  {
    id: "gitee",
    label: "Gitee",
    title: "Gitee",
    href: "https://gitee.com/openpowerwriter/PowerWriter_AT_Command",
    icon: "gitee",
  },
  {
    id: "github",
    label: "GitHub",
    title: "GitHub",
    href: "https://github.com/openpowerwriter/PowerWriter_AT_Command",
    icon: "github",
  },
] as const;

export function SidebarResources() {
  const { t } = useI18n();
  return (
    <nav className="sidebar-links" aria-label={t("Documentation and repositories")}>
      {resources.map((item) => (
        <a
          key={item.id}
          className="sidebar-link"
          href={item.href}
          target="_blank"
          rel="noreferrer"
          title={t(item.title)}
          aria-label={t(item.title)}
        >
          <ResourceIcon icon={item.icon} />
          <span>{t(item.label)}</span>
        </a>
      ))}
    </nav>
  );
}

function ResourceIcon({ icon }: { icon: string }) {
  if (icon === "gitee") {
    return (
      <svg viewBox="0 0 24 24" aria-hidden="true">
        <path
          fill="currentColor"
          d="M11.984 0A12 12 0 0 0 0 12a12 12 0 0 0 12 12 12 12 0 0 0 12-12A12 12 0 0 0 12 0a12 12 0 0 0-.016 0zm6.09 5.333c.328 0 .593.266.592.593v1.482a.594.594 0 0 1-.593.592H9.777c-.982 0-1.778.796-1.778 1.778v5.63c0 .327.266.592.593.592h5.63c.982 0 1.778-.796 1.778-1.778v-.296a.593.593 0 0 0-.592-.593h-4.15a.592.592 0 0 1-.592-.592v-1.482a.593.593 0 0 1 .593-.592h6.815c.327 0 .593.265.593.592v3.408a4 4 0 0 1-4 4H5.926a.593.593 0 0 1-.593-.593V9.778a4.444 4.444 0 0 1 4.445-4.444h8.296Z"
        />
      </svg>
    );
  }
  if (icon === "github") {
    return (
      <svg viewBox="0 0 24 24" aria-hidden="true">
        <path
          fill="currentColor"
          d="M12 .297c-6.63 0-12 5.373-12 12 0 5.303 3.438 9.8 8.205 11.385.6.113.82-.258.82-.577 0-.285-.01-1.04-.015-2.04-3.338.724-4.042-1.61-4.042-1.61C4.422 18.07 3.633 17.7 3.633 17.7c-1.087-.744.084-.729.084-.729 1.205.084 1.838 1.236 1.838 1.236 1.07 1.835 2.809 1.305 3.495.998.108-.776.417-1.305.76-1.605-2.665-.3-5.466-1.332-5.466-5.93 0-1.31.465-2.38 1.235-3.22-.135-.303-.54-1.523.105-3.176 0 0 1.005-.322 3.3 1.23.96-.267 1.98-.399 3-.405 1.02.006 2.04.138 3 .405 2.28-1.552 3.285-1.23 3.285-1.23.645 1.653.24 2.873.12 3.176.765.84 1.23 1.91 1.23 3.22 0 4.61-2.805 5.625-5.475 5.92.42.36.81 1.096.81 2.22 0 1.606-.015 2.896-.015 3.286 0 .315.21.69.825.57C20.565 22.092 24 17.592 24 12.297c0-6.627-5.373-12-12-12"
        />
      </svg>
    );
  }
  if (icon === "terminal") {
    return (
      <svg viewBox="0 0 24 24" fill="none" stroke="currentColor" strokeWidth="1.8" strokeLinecap="round" strokeLinejoin="round" aria-hidden="true">
        <path d="m4 17 6-6-6-6" />
        <path d="M12 19h8" />
      </svg>
    );
  }
  return (
    <svg viewBox="0 0 24 24" fill="none" stroke="currentColor" strokeWidth="1.8" strokeLinecap="round" strokeLinejoin="round" aria-hidden="true">
      <path d="M4 19.5A2.5 2.5 0 0 1 6.5 17H20" />
      <path d="M6.5 2H20v20H6.5A2.5 2.5 0 0 1 4 19.5v-15A2.5 2.5 0 0 1 6.5 2z" />
    </svg>
  );
}
