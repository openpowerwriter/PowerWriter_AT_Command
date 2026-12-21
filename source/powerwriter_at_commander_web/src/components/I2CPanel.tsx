import { useState } from "react";
import {
  I2C_10BIT_ADDRESS_MAX,
  I2C_7BIT_ADDRESS_MAX,
  I2C_CLOCK_MAX_KHZ,
  I2C_DEFAULT_ACCESS_ADDRESS,
  I2C_DEFAULT_ACCESS_ADDRESS_LENGTH,
  I2C_DEFAULT_CLOCK_KHZ,
  I2C_DEFAULT_TIMEOUT_MS,
  I2C_EXTENSION_NOTICE,
  I2C_INDEX_MAX,
  I2C_PAGE_SIZE,
  I2C_ACCESS_ADDRESS_MAX_BYTES,
  I2C_TIMEOUT_MAX_MS,
} from "../core/constants";
import {
  PowerWriterError,
  PowerWriterI2cError,
  describeError,
  describeI2cStatus,
} from "../core/errors";
import { parseHexSequence } from "../core/hex";
import { writeI2cInPages } from "../core/i2cPaging";
import type { WriterState } from "../usePowerWriter";
import { useI18n } from "../i18n-react";
import {
  Button,
  Card,
  Field,
  FilePicker,
  downloadBytes,
  formatMemoryDump,
  parseNumber,
} from "./Common";

type Translate = (text: string) => string;

function describeI2cFailure(error: unknown, translate: Translate): string {
  if (error instanceof PowerWriterI2cError) {
    return `${translate(describeError(error.code))} (${translate("I2C status")} ${error.i2cStatus}: ${describeI2cStatus(error.i2cStatus)})`;
  }
  if (error instanceof PowerWriterError) {
    return `${translate(describeError(error.code))} (0x${error.code.toString(16).toUpperCase().padStart(8, "0")})`;
  }
  if (error instanceof Error) return error.message;
  return String(error);
}

export function I2CPanel({ writer }: { writer: WriterState }) {
  const { t } = useI18n();
  const [slaveAddress, setSlaveAddress] = useState("0x49");
  const [tenBit, setTenBit] = useState(false);
  const [accessAddress, setAccessAddress] = useState(
    `0x${I2C_DEFAULT_ACCESS_ADDRESS.toString(16).toUpperCase().padStart(2, "0")}`);
  const [accessAddressLength, setAccessAddressLength] = useState(
    String(I2C_DEFAULT_ACCESS_ADDRESS_LENGTH));
  const [clockKhz, setClockKhz] = useState(String(I2C_DEFAULT_CLOCK_KHZ));
  const [timeoutMs, setTimeoutMs] = useState(String(I2C_DEFAULT_TIMEOUT_MS));
  const [indexText, setIndexText] = useState("0");
  const [repeatedStart, setRepeatedStart] = useState(true);

  const [writeText, setWriteText] = useState("");
  const [writeFile, setWriteFile] = useState<{ name: string; data: Uint8Array } | null>(null);
  const [writeLengthText, setWriteLengthText] = useState("");
  const [writePage, setWritePage] = useState(0);
  const [writeStatus, setWriteStatus] = useState("");
  const [writeError, setWriteError] = useState("");

  const [readLengthText, setReadLengthText] = useState("4");
  const [readData, setReadData] = useState<Uint8Array | null>(null);
  const [readBaseAddress, setReadBaseAddress] = useState(0);
  const [readFileName, setReadFileName] = useState("i2c_read.bin");
  const [readStatus, setReadStatus] = useState("");
  const [readError, setReadError] = useState("");

  const slaveAddressValue = parseNumber(slaveAddress, Number.NaN);
  const accessAddressLengthValue = parseNumber(accessAddressLength, Number.NaN);
  const accessAddressParsed = parseNumber(accessAddress, Number.NaN);
  const accessAddressValue = accessAddress.trim() === "" && accessAddressLengthValue === 0
    ? 0
    : accessAddressParsed;
  const clockKhzValue = parseNumber(clockKhz, 0);
  const timeoutMsValue = parseNumber(timeoutMs, 0);
  const indexValue = parseNumber(indexText, Number.NaN);

  let slaveAddressError = "";
  if (!Number.isInteger(slaveAddressValue) || slaveAddressValue < 0) {
    slaveAddressError = t("Invalid value");
  } else if (tenBit) {
    if (slaveAddressValue > I2C_10BIT_ADDRESS_MAX) {
      slaveAddressError = t("10-bit slave address must be 0x000..0x3FF");
    }
  } else if (slaveAddressValue > I2C_7BIT_ADDRESS_MAX) {
    slaveAddressError = t("7-bit slave address must be 0x00..0x7F");
  }

  let accessAddressLengthError = "";
  if (
    !Number.isInteger(accessAddressLengthValue) ||
    accessAddressLengthValue < 0 ||
    accessAddressLengthValue > I2C_ACCESS_ADDRESS_MAX_BYTES
  ) {
    accessAddressLengthError = t("Access address length must be 0..4");
  }

  let accessAddressError = "";
  if (
    !Number.isInteger(accessAddressValue) ||
    accessAddressValue < 0 ||
    accessAddressValue > 0xffffffff
  ) {
    accessAddressError = t("Invalid value");
  } else if (accessAddressLengthValue > 0 && accessAddressLengthValue < I2C_ACCESS_ADDRESS_MAX_BYTES) {
    const maximum = 2 ** (accessAddressLengthValue * 8) - 1;
    if (accessAddressValue > maximum) {
      accessAddressError = t("Access address does not fit in the selected access address length");
    }
  }

  const clockError = !Number.isInteger(clockKhzValue) || clockKhzValue < 0 || clockKhzValue > I2C_CLOCK_MAX_KHZ
    ? t("Clock must be 0..3400 kHz")
    : "";
  const timeoutError = !Number.isInteger(timeoutMsValue) || timeoutMsValue < 0 || timeoutMsValue > I2C_TIMEOUT_MAX_MS
    ? t("Timeout must be 0..60000 ms")
    : "";
  const indexError = !Number.isInteger(indexValue) || indexValue < 0 || indexValue > I2C_INDEX_MAX
    ? t("Index must be 0..0xFFFFFFFF")
    : "";

  let writeSourceData: Uint8Array;
  let writeSourceError = "";
  if (writeFile) {
    writeSourceData = writeFile.data;
  } else {
    try {
      writeSourceData = parseHexSequence(writeText);
    } catch (error) {
      writeSourceData = new Uint8Array(0);
      writeSourceError = t(error instanceof Error ? error.message : String(error));
    }
  }

  let writeLengthValue = writeSourceData.length;
  let writeLengthError = "";
  if (writeLengthText.trim()) {
    const parsed = parseNumber(writeLengthText, Number.NaN);
    if (writeFile) {
      if (!Number.isInteger(parsed) || parsed < 0 || parsed > writeSourceData.length) {
        writeLengthError = t("Write length must be 0..%d").replace("%d", String(writeSourceData.length));
      } else {
        writeLengthValue = parsed;
      }
    } else if (!Number.isInteger(parsed) || parsed < 0 || parsed > I2C_PAGE_SIZE) {
      writeLengthError = t("Write length must be 0..256");
    } else if (parsed > writeSourceData.length) {
      writeLengthError = t("Write length exceeds the available data");
    } else {
      writeLengthValue = parsed;
    }
  } else if (!writeFile && writeSourceData.length > I2C_PAGE_SIZE) {
    writeLengthError = t("Write data exceeds 256 bytes; set a write length of 0..256");
  }

  const writePageCount = Math.max(1, Math.ceil(writeSourceData.length / I2C_PAGE_SIZE));
  const writeCurrentPage = Math.min(Math.max(writePage, 0), writePageCount - 1);
  const writeBufferStart = writeCurrentPage * I2C_PAGE_SIZE;
  const writeBufferPage = writeSourceData.subarray(
    writeBufferStart, writeBufferStart + I2C_PAGE_SIZE);
  const writePageLabel = t("Page %d / %d")
    .replace("%d", String(writeCurrentPage + 1))
    .replace("%d", String(writePageCount));

  const readLengthValue = parseNumber(readLengthText, Number.NaN);
  const readLengthError = !Number.isInteger(readLengthValue) || readLengthValue < 1 || readLengthValue > I2C_PAGE_SIZE
    ? t("Read length must be 1..256")
    : "";

  const commonValid = !slaveAddressError && !accessAddressLengthError && !accessAddressError &&
    !clockError && !timeoutError && !indexError;
  const writeValid = commonValid && !writeSourceError && !writeLengthError;
  const readValid = commonValid && !readLengthError;
  const actionsDisabled = !writer.connected || writer.busy;

  const loadWriteFile = async (file: File) => {
    setWriteError("");
    setWriteStatus("");
    try {
      const data = new Uint8Array(await file.arrayBuffer());
      setWriteFile({ name: file.name, data });
      setWritePage(0);
      writer.appendLog("info", `${file.name} · ${data.length} ${t("Bytes")}`);
    } catch (error) {
      setWriteError(error instanceof Error ? error.message : String(error));
    }
  };

  const writeTransfer = async () => {
    if (!writeValid) return;
    const payload = writeSourceData.slice(0, writeLengthValue);
    const indexLabel = `0x${(indexValue >>> 0).toString(16).toUpperCase()}`;
    const successText = (count: number) =>
      `${t("I2C write completed: %d byte(s) acknowledged").replace("%d", String(count))} · ${t("Index")} ${indexLabel}`;
    setWriteStatus("");
    setWriteError("");
    const acknowledged = await writer.run(
      t("Writing..."),
      async (client) => {
        try {
          return await writeI2cInPages(client, {
            slaveAddress: slaveAddressValue,
            accessAddress: accessAddressValue,
            accessAddressLength: accessAddressLengthValue,
            tenBit,
            clockKhz: clockKhzValue,
            timeoutMs: timeoutMsValue,
            index: indexValue,
          }, payload);
        } catch (error) {
          setWriteError(describeI2cFailure(error, t));
          throw error;
        }
      },
      successText,
    );
    if (acknowledged !== undefined) {
      setWriteStatus(successText(acknowledged));
    }
  };

  const readTransfer = async () => {
    if (!readValid) return;
    const indexLabel = `0x${(indexValue >>> 0).toString(16).toUpperCase()}`;
    const successText = (count: number) =>
      `${t("I2C read completed: %d byte(s)").replace("%d", String(count))} · ${t("Index")} ${indexLabel}`;
    setReadStatus("");
    setReadError("");
    const bytes = await writer.run(
      t("Reading..."),
      async (client) => {
        try {
          return await client.i2cRead({
            slaveAddress: slaveAddressValue,
            accessAddress: accessAddressValue,
            accessAddressLength: accessAddressLengthValue,
            tenBit,
            readLength: readLengthValue,
            repeatedStart,
            clockKhz: clockKhzValue,
            timeoutMs: timeoutMsValue,
            index: indexValue,
          });
        } catch (error) {
          setReadError(describeI2cFailure(error, t));
          throw error;
        }
      },
      (result) => successText(result.length),
    );
    if (bytes) {
      setReadData(bytes);
      setReadBaseAddress(accessAddressLengthValue > 0 ? accessAddressValue >>> 0 : 0);
      setReadFileName(`i2c_read_0x${(slaveAddressValue >>> 0).toString(16).toUpperCase()}.bin`);
      setReadStatus(successText(bytes.length));
    }
  };

  const saveReadData = () => {
    if (!readData) return;
    downloadBytes(readFileName || "i2c_read.bin", readData);
  };

  return (
    <div className="content-stack">
      <div className="i2c-notice" role="note">{t(I2C_EXTENSION_NOTICE)}</div>

      <Card className="i2c-params-card" title={t("Bus parameters")}>
        <div className="i2c-params-grid">
          <Field
            label={t("Slave address")}
            hint={slaveAddressError ? undefined : t("7-bit 0x00..0x7F; 10-bit 0x000..0x3FF")}
          >
            <input
              className={`input ${slaveAddressError ? "invalid" : ""}`}
              value={slaveAddress}
              onChange={(event) => setSlaveAddress(event.target.value)}
              placeholder="0x49"
              aria-invalid={Boolean(slaveAddressError)}
            />
            {slaveAddressError && <div className="field-hint danger-text">{slaveAddressError}</div>}
          </Field>

          <Field label={t("Address width")}>
            <label className="checkbox">
              <input type="checkbox" checked={tenBit} onChange={(event) => setTenBit(event.target.checked)} />
              {t("10-bit address")}
            </label>
          </Field>

          <Field
            label={t("Access address")}
            hint={accessAddressError ? undefined : t("MSB first; only the low access-address-length bytes are sent")}
          >
            <input
              className={`input ${accessAddressError ? "invalid" : ""}`}
              value={accessAddress}
              onChange={(event) => setAccessAddress(event.target.value)}
              placeholder="0x10"
              aria-invalid={Boolean(accessAddressError)}
            />
            {accessAddressError && <div className="field-hint danger-text">{accessAddressError}</div>}
          </Field>

          <Field
            label={t("Access address length")}
            hint={accessAddressLengthError ? undefined : t("0..4; 0 sends no access address prefix")}
          >
            <input
              className={`input ${accessAddressLengthError ? "invalid" : ""}`}
              value={accessAddressLength}
              onChange={(event) => setAccessAddressLength(event.target.value)}
              placeholder="1"
              aria-invalid={Boolean(accessAddressLengthError)}
            />
            {accessAddressLengthError && <div className="field-hint danger-text">{accessAddressLengthError}</div>}
          </Field>

          <Field
            label={t("Clock (kHz)")}
            hint={clockError ? undefined : t("0 = default 100 kHz")}
          >
            <input
              className={`input ${clockError ? "invalid" : ""}`}
              value={clockKhz}
              onChange={(event) => setClockKhz(event.target.value)}
              placeholder="0"
              aria-invalid={Boolean(clockError)}
            />
            {clockError && <div className="field-hint danger-text">{clockError}</div>}
          </Field>

          <Field
            label={t("Timeout (ms)")}
            hint={timeoutError ? undefined : t("0 = default 1000 ms")}
          >
            <input
              className={`input ${timeoutError ? "invalid" : ""}`}
              value={timeoutMs}
              onChange={(event) => setTimeoutMs(event.target.value)}
              placeholder="0"
              aria-invalid={Boolean(timeoutError)}
            />
            {timeoutError && <div className="field-hint danger-text">{timeoutError}</div>}
          </Field>

          <Field
            label={t("Index")}
            hint={indexError
              ? undefined
              : t("Passed to PowerWriter only (e.g. channel index); not sent to the I2C slave")}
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

          <Field label={t("Read phase")} hint={t("Repeated START is ignored for direct reads")}>
            <label className="checkbox">
              <input
                type="checkbox"
                checked={repeatedStart}
                onChange={(event) => setRepeatedStart(event.target.checked)}
              />
              {t("Repeated START (read)")}
            </label>
          </Field>
        </div>
        <div className="field-hint i2c-defaults">
          {`${t("Clock 0 selects")} ${I2C_DEFAULT_CLOCK_KHZ} kHz · ${t("Timeout 0 selects")} ${I2C_DEFAULT_TIMEOUT_MS} ms`}
        </div>
      </Card>

      <div className="grid-2">
        <Card title={t("Write")}>
          <div className="i2c-form-stack">
            <Field
              label={t("Write data (hex)")}
              hint={writeSourceError || writeFile
                ? undefined
                : t("Hex bytes separated by spaces, commas, colons, dashes or 0x prefixes")}
            >
              <textarea
                className={`textarea ${writeSourceError ? "invalid" : ""}`}
                value={writeText}
                onChange={(event) => {
                  setWriteText(event.target.value);
                  setWritePage(0);
                  if (writeFile) setWriteFile(null);
                }}
                placeholder="01 02 03 04"
                aria-invalid={Boolean(writeSourceError)}
              />
              {writeSourceError && <div className="field-hint danger-text">{writeSourceError}</div>}
            </Field>

            <div className="hex-input-meta">
              <span>{`${t("Parsed bytes")}: ${writeSourceError ? "-" : writeSourceData.length}`}</span>
              <span className={writeFile ? "notice" : "muted"}>
                {writeFile
                  ? `${writeFile.name} · ${writeFile.data.length} ${t("Bytes")}`
                  : t("Hex input")}
              </span>
            </div>

            <Field
              label={t("Write buffer:")}
              hint={t("Loaded files are sent in 256-byte pages with the same I2C parameters; the last page uses the actual remaining length.")}
            >
              <div className="i2c-pager">
                <Button
                  variant="small"
                  onClick={() => setWritePage(Math.max(0, writeCurrentPage - 1))}
                  disabled={writePageCount <= 1 || writeCurrentPage === 0}
                  title={t("Previous page")}
                >
                  {"<"}
                </Button>
                <input
                  className="i2c-page-slider"
                  type="range"
                  min={0}
                  max={Math.max(0, writePageCount - 1)}
                  value={writeCurrentPage}
                  onChange={(event) => setWritePage(Number(event.target.value))}
                  disabled={writePageCount <= 1}
                  aria-label={t("Write buffer page")}
                />
                <Button
                  variant="small"
                  onClick={() => setWritePage(Math.min(writePageCount - 1, writeCurrentPage + 1))}
                  disabled={writePageCount <= 1 || writeCurrentPage >= writePageCount - 1}
                  title={t("Next page")}
                >
                  {">"}
                </Button>
                <span className="i2c-page-label">{writePageLabel}</span>
              </div>
              <div className="code-box mono memory-dump i2c-write-dump">
                {writeBufferPage.length === 0
                  ? t("No data")
                  : formatMemoryDump(writeBufferPage, writeBufferStart)}
              </div>
            </Field>

            <Field label={t("Load data from file")}>
              <div className="i2c-file-row">
                <FilePicker
                  fileName={writeFile?.name}
                  placeholder={t("No file selected")}
                  buttonLabel={t("Browse")}
                  onSelect={(file) => void loadWriteFile(file)}
                />
                {writeFile && (
                  <Button variant="small" onClick={() => {
                    setWriteFile(null);
                    setWritePage(0);
                  }}>{t("Clear file")}</Button>
                )}
              </div>
            </Field>

            <Field
              label={t("Write length")}
              hint={writeLengthError
                ? undefined
                : writeFile
                  ? t("Optional (0..%d); empty writes all loaded bytes; sent in 256-byte pages")
                    .replace("%d", String(writeSourceData.length))
                  : t("Optional (0..256); empty writes all input bytes")}
            >
              <input
                className={`input ${writeLengthError ? "invalid" : ""}`}
                value={writeLengthText}
                onChange={(event) => setWriteLengthText(event.target.value)}
                placeholder={writeFile ? `0..${writeSourceData.length}` : "0..256"}
                aria-invalid={Boolean(writeLengthError)}
              />
              {writeLengthError && <div className="field-hint danger-text">{writeLengthError}</div>}
            </Field>

            <div className="i2c-actions">
              <Button
                variant="primary"
                onClick={() => void writeTransfer()}
                disabled={actionsDisabled || !writeValid}
              >
                {t("Write")}
              </Button>
              <span className={`i2c-status ${writeError ? "danger-text" : "notice"}`}>
                {writeError || writeStatus}
              </span>
            </div>
          </div>
        </Card>

        <Card title={t("Read")}>
          <div className="i2c-form-stack">
            <Field
              label={t("Read length")}
              hint={readLengthError ? undefined : t("1..256")}
            >
              <input
                className={`input ${readLengthError ? "invalid" : ""}`}
                value={readLengthText}
                onChange={(event) => setReadLengthText(event.target.value)}
                placeholder="1..256"
                aria-invalid={Boolean(readLengthError)}
              />
              {readLengthError && <div className="field-hint danger-text">{readLengthError}</div>}
            </Field>

            <div className="i2c-actions">
              <Button onClick={() => void readTransfer()} disabled={actionsDisabled || !readValid}>
                {t("Read")}
              </Button>
              <Button onClick={saveReadData} disabled={!readData}>
                {t("Save read data to file")}
              </Button>
            </div>
            <div className={`i2c-status ${readError ? "danger-text" : "notice"}`}>
              {readError || readStatus}
            </div>

            <Field label={t("Read output")}>
              <div className="code-box mono memory-dump i2c-read-dump">
                {readData ? formatMemoryDump(readData, readBaseAddress) : t("Not read yet")}
              </div>
            </Field>
          </div>
        </Card>
      </div>
    </div>
  );
}
