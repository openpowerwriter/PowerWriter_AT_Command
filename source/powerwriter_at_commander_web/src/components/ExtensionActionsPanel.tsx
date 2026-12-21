import { useState } from "react";
import {
  BUS_RECOVER_BUS_I2C,
  BUS_RECOVER_DEFAULT_SCL_PULSES,
  BUS_RECOVER_MAX_SCL_PULSES,
  TARGET_ACTION_EXTENSION_NOTICE,
  TARGET_ACTION_INDEX_MAX,
  TARGET_ACTION_TIMEOUT_DEFAULT_MS,
  TARGET_ACTION_TIMEOUT_MAX_MS,
  TARGET_TEST_MODE_DEFAULT,
} from "../core/constants";
import type { PowerWriterClient } from "../core/client";
import {
  PowerWriterError,
  PowerWriterTargetActionError,
  describeError,
  describeTargetActionStatus,
} from "../core/errors";
import type { WriterState } from "../usePowerWriter";
import { useI18n } from "../i18n-react";
import { Button, Card, Field, parseNumber } from "./Common";

type Translate = (text: string, params?: Record<string, string | number>) => string;

function describeActionFailure(error: unknown, translate: Translate): string {
  if (error instanceof PowerWriterTargetActionError) {
    return `${translate(describeError(error.code))} (${translate("Target action status")} ${error.actionStatus}: ${describeTargetActionStatus(error.actionStatus)})`;
  }
  if (error instanceof PowerWriterError) {
    return `${translate(describeError(error.code))} (0x${error.code.toString(16).toUpperCase().padStart(8, "0")})`;
  }
  if (error instanceof Error) return error.message;
  return String(error);
}

export function ExtensionActionsPanel({ writer }: { writer: WriterState }) {
  const { t } = useI18n();
  const [timeoutText, setTimeoutText] = useState(String(TARGET_ACTION_TIMEOUT_DEFAULT_MS));
  const [indexText, setIndexText] = useState("0");
  const [modeText, setModeText] = useState(String(TARGET_TEST_MODE_DEFAULT));
  const [busText, setBusText] = useState(String(BUS_RECOVER_BUS_I2C));
  const [sclText, setSclText] = useState(String(BUS_RECOVER_DEFAULT_SCL_PULSES));
  const [status, setStatus] = useState("");
  const [error, setError] = useState("");

  const timeoutValue = parseNumber(timeoutText, Number.NaN);
  const indexValue = parseNumber(indexText, Number.NaN);
  const modeValue = parseNumber(modeText, Number.NaN);
  const busValue = parseNumber(busText, Number.NaN);
  const sclValue = parseNumber(sclText, Number.NaN);
  const timeoutError = !Number.isInteger(timeoutValue) || timeoutValue < 0 ||
      timeoutValue > TARGET_ACTION_TIMEOUT_MAX_MS
    ? t("Timeout must be 0..120000 ms")
    : "";
  const indexError = !Number.isInteger(indexValue) || indexValue < 0 ||
      indexValue > TARGET_ACTION_INDEX_MAX
    ? t("Index must be 0..0xFFFFFFFF")
    : "";
  const modeError = !Number.isInteger(modeValue) || modeValue < 0 ||
      modeValue > TARGET_ACTION_INDEX_MAX
    ? t("Mode must be 0..0xFFFFFFFF")
    : "";
  const busError = !Number.isInteger(busValue) || busValue < 0 ||
      busValue > TARGET_ACTION_INDEX_MAX
    ? t("Bus must be 0..0xFFFFFFFF")
    : "";
  const sclError = !Number.isInteger(sclValue) || sclValue < 0 ||
      sclValue > BUS_RECOVER_MAX_SCL_PULSES
    ? t("SCL pulses must be 0..255")
    : "";
  const commonValid = !timeoutError && !indexError;
  const actionsDisabled = !writer.connected || writer.busy;
  const effectiveTimeout = timeoutValue || TARGET_ACTION_TIMEOUT_DEFAULT_MS;
  const effectiveScl = sclValue || BUS_RECOVER_DEFAULT_SCL_PULSES;

  const runAction = async (
    call: (client: PowerWriterClient) => Promise<void>,
    successMessage: string,
    failedMessage: string,
  ) => {
    setStatus("");
    setError("");
    const completed = await writer.run(
      t("Working..."),
      async (client) => {
        try {
          await call(client);
          return true;
        } catch (reason) {
          setError(describeActionFailure(reason, t));
          throw reason;
        }
      },
      successMessage,
    );
    if (completed !== undefined) {
      setStatus(successMessage);
    } else {
      setStatus(failedMessage);
    }
  };

  const powerOnReset = async () => {
    if (!commonValid) return;
    const message = t("PowerOnReset complete (timeout={timeout} ms, index={index})", {
      timeout: effectiveTimeout,
      index: indexValue,
    });
    await runAction(
      (client) => client.targetPowerOnReset({
        timeoutMs: timeoutValue,
        index: indexValue,
      }),
      message,
      t("PowerOnReset failed"),
    );
  };

  const enterTestMode = async () => {
    if (!commonValid || modeError) return;
    const message = t(
      "Enter test mode complete: mode={mode} (timeout={timeout} ms, index={index})",
      { mode: modeValue, timeout: effectiveTimeout, index: indexValue },
    );
    await runAction(
      (client) => client.targetEnterTestMode({
        timeoutMs: timeoutValue,
        index: indexValue,
        mode: modeValue,
      }),
      message,
      t("Enter test mode failed"),
    );
  };

  const busRecover = async () => {
    if (!commonValid || busError || sclError) return;
    const message = t(
      "Bus recover complete: bus={bus}, scl-pulses={sclPulses} (timeout={timeout} ms, index={index})",
      {
        bus: busValue,
        sclPulses: effectiveScl,
        timeout: effectiveTimeout,
        index: indexValue,
      },
    );
    await runAction(
      (client) => client.busRecover({
        timeoutMs: timeoutValue,
        index: indexValue,
        bus: busValue,
        sclPulses: sclValue,
      }),
      message,
      t("Bus recover failed"),
    );
  };

  return (
    <div className="content-stack">
      <div className="i2c-notice" role="note">{t(TARGET_ACTION_EXTENSION_NOTICE)}</div>

      <Card className="i2c-params-card" title={t("Action parameters")}>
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
        </div>
      </Card>

      <Card title={t("PowerOnReset")}>
        <div className="i2c-form-stack">
          <div className="field-hint">{t("Execute one board-level PowerOnReset sequence.")}</div>
          <div className="i2c-actions">
            <Button
              variant="primary"
              onClick={() => void powerOnReset()}
              disabled={actionsDisabled || !commonValid}
            >
              {t("PowerOnReset")}
            </Button>
          </div>
        </div>
      </Card>

      <Card title={t("Enter Test Mode")}>
        <div className="i2c-form-stack">
          <Field
            label={t("Mode")}
            hint={modeError ? undefined : t("0 = default test mode")}
          >
            <input
              className={`input ${modeError ? "invalid" : ""}`}
              value={modeText}
              onChange={(event) => setModeText(event.target.value)}
              placeholder="0"
              aria-label={t("Mode")}
              aria-invalid={Boolean(modeError)}
            />
            {modeError && <div className="field-hint danger-text">{modeError}</div>}
          </Field>
          <div className="i2c-actions">
            <Button
              variant="primary"
              onClick={() => void enterTestMode()}
              disabled={actionsDisabled || !commonValid || Boolean(modeError)}
            >
              {t("Enter Test Mode")}
            </Button>
          </div>
        </div>
      </Card>

      <Card title={t("Bus Recover")}>
        <div className="i2c-form-stack">
          <Field
            label={t("Bus")}
            hint={busError ? undefined : t("0 = I2C")}
          >
            <input
              className={`input ${busError ? "invalid" : ""}`}
              value={busText}
              onChange={(event) => setBusText(event.target.value)}
              placeholder="0"
              aria-label={t("Bus")}
              aria-invalid={Boolean(busError)}
            />
            {busError && <div className="field-hint danger-text">{busError}</div>}
          </Field>
          <Field
            label={t("SCL pulses")}
            hint={sclError ? undefined : t("0 = default 9; range 1..255")}
          >
            <input
              className={`input ${sclError ? "invalid" : ""}`}
              value={sclText}
              onChange={(event) => setSclText(event.target.value)}
              placeholder="9"
              aria-label={t("SCL pulses")}
              aria-invalid={Boolean(sclError)}
            />
            {sclError && <div className="field-hint danger-text">{sclError}</div>}
          </Field>
          <div className="i2c-actions">
            <Button
              variant="primary"
              onClick={() => void busRecover()}
              disabled={actionsDisabled || !commonValid || Boolean(busError) || Boolean(sclError)}
            >
              {t("Recover Bus")}
            </Button>
          </div>
        </div>
      </Card>

      <Card title={t("Action result")}>
        <span className={`i2c-status ${error ? "danger-text" : "notice"}`}>
          {error || status}
        </span>
      </Card>
    </div>
  );
}
