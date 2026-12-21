import { useState } from "react";
import {
  TARGET_CHECKSUM_EXTENSION_NOTICE,
  TARGET_CHECKSUM_INDEX_MAX,
  TARGET_CHECKSUM_TIMEOUT_DEFAULT_MS,
  TARGET_CHECKSUM_TIMEOUT_MAX_MS,
} from "../core/constants";
import {
  PowerWriterError,
  PowerWriterTargetChecksumError,
  describeError,
  describeTargetChecksumStatus,
} from "../core/errors";
import type { WriterState } from "../usePowerWriter";
import { useI18n } from "../i18n-react";
import { Button, Card, Field, parseNumber } from "./Common";

type Translate = (text: string, params?: Record<string, string | number>) => string;

function describeChecksumFailure(error: unknown, translate: Translate): string {
  if (error instanceof PowerWriterTargetChecksumError) {
    return `${translate(describeError(error.code))} (${translate("Target checksum status")} ${error.checksumStatus}: ${describeTargetChecksumStatus(error.checksumStatus)})`;
  }
  if (error instanceof PowerWriterError) {
    return `${translate(describeError(error.code))} (0x${error.code.toString(16).toUpperCase().padStart(8, "0")})`;
  }
  if (error instanceof Error) return error.message;
  return String(error);
}

function checksumBytes(checksum: number): string {
  return [0, 8, 16, 24]
    .map((shift) => ((checksum >>> shift) & 0xff).toString(16).toUpperCase().padStart(2, "0"))
    .join(" ");
}

function checksumHex(checksum: number): string {
  return `0x${(checksum >>> 0).toString(16).toUpperCase().padStart(8, "0")}`;
}

export function TargetChecksumPanel({ writer }: { writer: WriterState }) {
  const { t } = useI18n();
  const [timeoutText, setTimeoutText] = useState(String(TARGET_CHECKSUM_TIMEOUT_DEFAULT_MS));
  const [indexText, setIndexText] = useState("0");
  const [result, setResult] = useState<number | null>(null);
  const [status, setStatus] = useState("");
  const [error, setError] = useState("");

  const timeoutValue = parseNumber(timeoutText, Number.NaN);
  const indexValue = parseNumber(indexText, Number.NaN);
  const timeoutError = !Number.isInteger(timeoutValue) || timeoutValue < 0 ||
      timeoutValue > TARGET_CHECKSUM_TIMEOUT_MAX_MS
    ? t("Timeout must be 0..120000 ms")
    : "";
  const indexError = !Number.isInteger(indexValue) || indexValue < 0 ||
      indexValue > TARGET_CHECKSUM_INDEX_MAX
    ? t("Index must be 0..0xFFFFFFFF")
    : "";
  const valid = !timeoutError && !indexError;
  const actionsDisabled = !writer.connected || writer.busy;
  const effectiveTimeout = timeoutValue || TARGET_CHECKSUM_TIMEOUT_DEFAULT_MS;

  const successMessage = (checksum: number) => t(
    "Target checksum complete: 0x{checksum} (timeout={timeout} ms, index={index})",
    {
      checksum: (checksum >>> 0).toString(16).toUpperCase().padStart(8, "0"),
      timeout: effectiveTimeout,
      index: indexValue,
    },
  );

  const readChecksum = async () => {
    if (!valid) return;
    setStatus("");
    setError("");
    setResult(null);
    const value = await writer.run(
      t("Reading..."),
      async (client) => {
        try {
          return await client.targetReadChecksum({
            timeoutMs: timeoutValue,
            index: indexValue,
          });
        } catch (reason) {
          setError(describeChecksumFailure(reason, t));
          throw reason;
        }
      },
      successMessage,
    );
    if (value !== undefined) {
      setResult(value);
      setStatus(successMessage(value));
    } else {
      setStatus(t("Target checksum read failed"));
    }
  };

  return (
    <div className="content-stack">
      <div className="i2c-notice" role="note">{t(TARGET_CHECKSUM_EXTENSION_NOTICE)}</div>

      <Card className="i2c-params-card" title={t("Checksum parameters")}>
        <div className="i2c-form-stack">
          <Field
            label={t("Timeout (ms)")}
            hint={timeoutError
              ? undefined
              : t("Default 3000 ms, max 120000 ms; 0 selects the device default")}
          >
            <input
              className={`input ${timeoutError ? "invalid" : ""}`}
              value={timeoutText}
              onChange={(event) => setTimeoutText(event.target.value)}
              placeholder="3000"
              aria-invalid={Boolean(timeoutError)}
            />
            {timeoutError && <div className="field-hint danger-text">{timeoutError}</div>}
          </Field>

          <Field
            label={t("Index")}
            hint={indexError
              ? undefined
              : t("Passed to PowerWriter only (e.g. channel index); not sent to the target chip")}
          >
            <input
              className={`input ${indexError ? "invalid" : ""}`}
              value={indexText}
              onChange={(event) => setIndexText(event.target.value)}
              placeholder="0"
              aria-label={t("Index")}
              aria-invalid={Boolean(indexError)}
            />
            {indexError && <div className="field-hint danger-text">{indexError}</div>}
          </Field>

          <div className="i2c-actions">
            <Button
              variant="primary"
              onClick={() => void readChecksum()}
              disabled={actionsDisabled || !valid}
            >
              {t("Read Target Checksum")}
            </Button>
            <span className={`i2c-status ${error ? "danger-text" : "notice"}`}>
              {error || status}
            </span>
          </div>
        </div>
      </Card>

      <Card title={t("Checksum result")}>
        <div className="checksum-result-grid">
          <div>
            <div className="field-hint">{t("Checksum value")}</div>
            <div className="checksum-value mono">
              {result !== null ? checksumHex(result) : "-"}
            </div>
          </div>
          <div>
            <div className="field-hint">{t("4-byte value (little-endian)")}</div>
            <div className="checksum-bytes mono">
              {result !== null ? checksumBytes(result) : "-"}
            </div>
          </div>
        </div>
      </Card>
    </div>
  );
}
