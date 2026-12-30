import { useRef, type ReactNode } from "react";
import { createPortal } from "react-dom";

export function Card({
  title,
  subtitle,
  actions,
  children,
  className = "",
}: {
  title?: string;
  subtitle?: string;
  actions?: ReactNode;
  children: ReactNode;
  className?: string;
}) {
  return (
    <section className={`card ${className}`}>
      {(title || actions) && (
        <header className="card-header">
          <div>
            {title && <div className="card-title">{title}</div>}
            {subtitle && <div className="card-subtitle">{subtitle}</div>}
          </div>
          <div className="spacer" />
          {actions}
        </header>
      )}
      <div className="card-body">{children}</div>
    </section>
  );
}

export function Field({
  label,
  hint,
  children,
  className = "",
}: {
  label?: string;
  hint?: string;
  children: ReactNode;
  className?: string;
}) {
  return (
    <div className={`field ${className}`}>
      {label && <label>{label}</label>}
      {children}
      {hint && <div className="field-hint">{hint}</div>}
    </div>
  );
}

export function Button({
  children,
  onClick,
  disabled,
  variant = "default",
  className = "",
  type = "button",
  title,
}: {
  children: ReactNode;
  onClick?: () => void;
  disabled?: boolean;
  variant?: "default" | "primary" | "danger" | "ghost" | "small";
  className?: string;
  type?: "button" | "submit";
  title?: string;
}) {
  const variantClass = variant === "small" ? "small" : variant;
  return (
    <button
      type={type}
      className={`button ${variantClass} ${className}`}
      onClick={onClick}
      disabled={disabled}
      title={title}
    >
      {children}
    </button>
  );
}

export function FilePicker({
  fileName,
  placeholder,
  buttonLabel,
  accept,
  disabled = false,
  onSelect,
}: {
  fileName?: string;
  placeholder: string;
  buttonLabel: string;
  accept?: string;
  disabled?: boolean;
  onSelect: (file: File) => void;
}) {
  const inputRef = useRef<HTMLInputElement | null>(null);
  return (
    <div className="file-control">
      <Button variant="small" onClick={() => inputRef.current?.click()} disabled={disabled}>{buttonLabel}</Button>
      <span className={`file-name ${fileName ? "" : "muted"}`} title={fileName}>
        {fileName || placeholder}
      </span>
      <input
        ref={inputRef}
        className="file-input"
        type="file"
        accept={accept}
        disabled={disabled}
        tabIndex={-1}
        aria-hidden="true"
        onChange={(event) => {
          const file = event.target.files?.[0];
          event.target.value = "";
          if (file) onSelect(file);
        }}
      />
    </div>
  );
}

export function ProgressBar({
  value,
  label,
  detail,
}: {
  value: number;
  label?: string;
  detail?: string;
}) {
  const clamped = Math.max(0, Math.min(100, value));
  return (
    <div>
      {(label || detail) && (
        <div className="progress-label">
          <span>{label}</span>
          <span>{detail ?? `${clamped.toFixed(0)}%`}</span>
        </div>
      )}
      <div className="progress" role="progressbar" aria-valuenow={clamped} aria-valuemin={0} aria-valuemax={100}>
        <span style={{ width: `${clamped}%` }} />
      </div>
    </div>
  );
}

export function Modal({
  title,
  children,
  onClose,
  footer,
}: {
  title: string;
  children: ReactNode;
  onClose: () => void;
  footer?: ReactNode;
}) {
  if (typeof document === "undefined") return null;

  return createPortal(
    <div className="modal-backdrop" role="presentation" onMouseDown={(event) => {
      if (event.target === event.currentTarget) onClose();
    }}>
      <div className="modal" role="dialog" aria-modal="true" aria-label={title}>
        <header className="modal-header">
          <h2>{title}</h2>
          <div className="spacer" />
          <button className="toast-close modal-close" type="button" aria-label="Close" onClick={onClose}>
            <svg viewBox="0 0 16 16" fill="none" stroke="currentColor" strokeWidth="1.8" strokeLinecap="round" aria-hidden="true">
              <path d="m4 4 8 8M12 4l-8 8" />
            </svg>
          </button>
        </header>
        <div className="modal-body">{children}</div>
        {footer && <footer className="modal-footer">{footer}</footer>}
      </div>
    </div>,
    document.body,
  );
}

export function DataRow({ label, value, className = "" }: { label: string; value: ReactNode; className?: string }) {
  return (
    <div className={`data-row ${className}`}>
      <span className="data-label">{label}</span>
      <span className="data-value">{value ?? "-"}</span>
    </div>
  );
}

export function StatusPill({ tone, children }: { tone: "ok" | "warn" | "danger" | "idle"; children: ReactNode }) {
  const cls = tone === "idle" ? "badge" : `badge ${tone}`;
  return <span className={cls}>{children}</span>;
}

export function parseNumber(text: string, fallback = 0): number {
  const value = text.trim();
  if (!value) return fallback;
  if (/^0x/i.test(value)) return Number.parseInt(value, 16);
  return Number.parseInt(value, 10);
}

export function formatBytes(data: Uint8Array, limit = 64): string {
  const shown = Array.from(data.subarray(0, limit), (value) => value.toString(16).toUpperCase().padStart(2, "0")).join(" ");
  return data.length > limit ? `${shown} … (${data.length} bytes)` : shown;
}

export const MEMORY_DUMP_LIMIT = 64 * 1024;

export function formatMemoryDump(data: Uint8Array, baseAddress = 0, limit = MEMORY_DUMP_LIMIT): string {
  const shown = data.subarray(0, limit);
  const lines: string[] = [];
  for (let offset = 0; offset < shown.length; offset += 16) {
    const chunk = shown.subarray(offset, offset + 16);
    const hexPart = Array.from(chunk, (value) => value.toString(16).toUpperCase().padStart(2, "0"))
      .join(" ")
      .padEnd(47, " ");
    const asciiPart = Array.from(chunk, (value) => (value >= 0x20 && value < 0x7f ? String.fromCharCode(value) : ".")).join("");
    const lineAddress = ((baseAddress + offset) >>> 0).toString(16).toUpperCase().padStart(8, "0");
    lines.push(`${lineAddress}  ${hexPart}  |${asciiPart}|`);
  }
  return lines.join("\n");
}

export function downloadBytes(name: string, data: Uint8Array): void {
  const copy = data.slice().buffer as ArrayBuffer;
  const blob = new Blob([copy], { type: "application/octet-stream" });
  const url = URL.createObjectURL(blob);
  const anchor = document.createElement("a");
  anchor.href = url;
  anchor.download = name;
  anchor.click();
  setTimeout(() => URL.revokeObjectURL(url), 1000);
}
