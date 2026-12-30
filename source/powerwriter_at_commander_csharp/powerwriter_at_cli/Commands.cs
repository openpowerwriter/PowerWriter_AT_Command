/// <summary>
/// Command implementations and argument validation.
/// </summary>
/// <remarks>
/// Author: cshsoft (csh@icworkshop.com)
/// License: MIT (commercial use permitted)
/// SPDX-License-Identifier: MIT
/// </remarks>
using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Runtime.InteropServices;
using System.Text;
using System.Text.Json;
using System.Threading;

namespace PowerWriterAT.Cli
{
    internal static unsafe partial class Program
    {
        // ------------------------------------------------------------------
        // Helpers
        // ------------------------------------------------------------------
        private sealed class ProgressPrinter
        {
            private int _last = -1;
            public int Step = 5;

            public void Update(string label, uint processed, uint total)
            {
                if (total == 0)
                {
                    return;
                }
                int percent = (int)((ulong)processed * 100 / total);
                if (percent != _last && (percent % Step == 0 || percent == 100))
                {
                    _last = percent;
                    Console.Error.Write($"\r{label}: {percent,3}% ({processed}/{total})");
                    Console.Error.Flush();
                }
            }

            public void Finish()
            {
                if (_last >= 0)
                {
                    Console.Error.WriteLine();
                    _last = -1;
                }
            }
        }

        private static string Value(CliOptions options, string key, string fallback = "")
            => options.Values.TryGetValue(key, out string? value) ? value : fallback;

        private static bool ValueBool(CliOptions options, string key, bool fallback)
        {
            if (!options.Values.TryGetValue(key, out string? value))
            {
                return fallback;
            }
            value = value.Trim().ToLowerInvariant();
            return value is "1" or "on" or "true" or "yes";
        }

        private static bool ValueInt(CliOptions options, string key, out uint value)
        {
            if (options.Values.TryGetValue(key, out string? text))
            {
                return ParseInt(text, out value);
            }
            value = 0;
            return false;
        }

        private static bool TryGetInt(CliOptions options, string key, ref uint value)
        {
            if (options.Values.TryGetValue(key, out string? text) && ParseInt(text, out uint parsed))
            {
                value = parsed;
                return true;
            }
            return false;
        }

        private static bool ParseInt(string text, out uint value)
        {
            value = 0;
            if (string.IsNullOrWhiteSpace(text))
            {
                return false;
            }
            try
            {
                if (text.StartsWith("0x", StringComparison.OrdinalIgnoreCase))
                {
                    value = Convert.ToUInt32(text[2..], 16);
                }
                else
                {
                    value = Convert.ToUInt32(text, 10);
                }
                return true;
            }
            catch (Exception)
            {
                return false;
            }
        }

        private static void Confirm(CliOptions options, string message)
        {
            if (options.AssumeYes)
            {
                return;
            }
            if (Console.IsInputRedirected)
            {
                throw new CliException("This operation modifies device or target chip data; add --yes to confirm");
            }
            Console.Write(message + " [y/N]: ");
            string? answer = Console.ReadLine()?.Trim().ToLowerInvariant();
            if (answer != "y" && answer != "yes")
            {
                throw new CliException("Cancelled");
            }
        }

        private static string ErrorName(int code)
            => ErrorTable.Entries.TryGetValue(code, out var entry) ? entry.Name : "Unknown";

        private static string DescribeError(int code)
        {
            if (!ErrorTable.Entries.TryGetValue(code, out var entry))
            {
                return $"Unknown error (0x{code:X8})";
            }
            return entry.Message ?? entry.Name;
        }

        private const int ErrorCodeSize = 37;
        private const int ErrorCodeTargetConnect = 9;

        private static string FormatError(int code)
            => "[" + ((uint)code).ToString("X4") + "] \uFF1A " + DescribeError(code);

        private static string ErrorText(AtDevice device, string action)
        {
            int code = device.LastError;
            if (code == 0)
            {
                code = 43;
            }
            return FormatError(code) + " (" + action + " failed)";
        }

        private static int Fail(AtDevice device, string action = "")
        {
            int code = device.LastError;
            if (code == 0)
            {
                code = 43;
            }
            string message = FormatError(code);
            if (action.Length > 0)
            {
                message += " (" + action + " failed)";
            }
            Console.Error.WriteLine("[Error] " + message);
            return 1;
        }

        private static string Hexdump(byte[] data, uint baseAddress = 0)
        {
            var builder = new StringBuilder();
            for (int offset = 0; offset < data.Length; offset += 16)
            {
                int count = Math.Min(16, data.Length - offset);
                var hex = new StringBuilder();
                var ascii = new StringBuilder();
                for (int index = 0; index < count; index++)
                {
                    if (index > 0)
                    {
                        hex.Append(' ');
                    }
                    hex.Append(data[offset + index].ToString("X2"));
                    byte value = data[offset + index];
                    ascii.Append(value >= 32 && value < 127 ? (char)value : '.');
                }
                string hexText = hex.ToString().PadRight(47);
                if (builder.Length > 0)
                {
                    builder.Append('\n');
                }
                builder.Append($"{baseAddress + (uint)offset:X8}  {hexText}  |{ascii}|");
            }
            return builder.ToString();
        }

        private static string FixedString(byte* data, int size)
        {
            int length = 0;
            while (length < size && data[length] != 0)
            {
                length++;
            }
            return Encoding.UTF8.GetString(data, length);
        }

        /// <summary>Decode project/firmware name bytes to UTF-8 (UTF-8 first, GB18030 fallback).</summary>
        private static string DecodeProjectName(IntPtr pointer, uint reportedLength)
        {
            if (pointer == IntPtr.Zero || reportedLength == 0)
            {
                return "";
            }
            if (reportedLength > int.MaxValue)
            {
                throw new CliException("Project name length exceeds the supported .NET array size");
            }
            byte[] bytes = new byte[(int)reportedLength];
            Marshal.Copy(pointer, bytes, 0, bytes.Length);
            int actual = Array.IndexOf(bytes, (byte)0);
            if (actual < 0)
            {
                actual = bytes.Length;
            }
            if (actual == 0)
            {
                return "";
            }
            try
            {
                return new UTF8Encoding(false, true).GetString(bytes, 0, actual);
            }
            catch (DecoderFallbackException)
            {
                return Encoding.GetEncoding("gb18030").GetString(bytes, 0, actual);
            }
        }

        private static string HexBytes(byte* data, int size)
        {
            var builder = new StringBuilder();
            for (int index = 0; index < size; index++)
            {
                if (index > 0)
                {
                    builder.Append(' ');
                }
                builder.Append(data[index].ToString("X2"));
            }
            return builder.ToString();
        }

        private static string DescribeConfig(Bridge.WriterConfig config)
        {
            string Label(byte value, params string[] labels)
                => value < labels.Length ? labels[value] : value.ToString(CultureInfo.InvariantCulture);
            string vendor = FixedString(config.TargetVendor, 16);
            string series = FixedString(config.TargetSeries, 16);
            string model = FixedString(config.TargetModel, 16);
            var text = new StringBuilder();
            text.AppendLine($"Target chip: {(vendor.Length > 0 ? vendor : "-")} / {(series.Length > 0 ? series : "-")} / {(model.Length > 0 ? model : "-")}");
            text.AppendLine("Erase mode: " + Label(config.EraseType, "No erase", "Full-chip erase", "Sector erase"));
            text.AppendLine("Output VEXT: " + Label(config.OutputVextType, "1.8V", "3.3V", "5.0V", "External supply"));
            text.AppendLine("Clock: " + Label(config.ClockType, "20MHz (high speed)", "10MHz (default)", "5MHz", "2MHz", "1MHz"));
            text.AppendLine("Buzzer: " + (config.BuzzerEnable != 0 ? "On" : "Off"));
            text.AppendLine("OptionByte update: " + Label(config.ObUpdateType,
                "No action", "Write user OptionByte after programming",
                "Restore default OptionByte before programming",
                "Restore default before programming, write user OptionByte after"));
            text.AppendLine($"Offline programming limit: {(config.LimitNumberEnable != 0 ? "On" : "Off")} (remaining {config.LimitNumber})");
            text.AppendLine($"Target auto-detection: {(config.TargetAutoEnable != 0 ? "On" : "Off")} (insert debounce {config.TargetAutoInDebounce}ms / removal {config.TargetAutoOutDebounce}ms)");
            text.AppendLine("Power off after programming: " + (config.DisablePowerAp != 0 ? "Yes" : "No"));
            text.AppendLine("Run after programming: " + (config.RunAp != 0 ? "Yes" : "No"));
            text.AppendLine($"Power-on/off debounce: {config.PowerOnDebounce}ms / {config.PowerOffDebounce}ms");
            text.Append("Reset pin control: " + config.ResetType);
            return text.ToString();
        }

        private static string WriterInfoText(Bridge.WriterInfo info)
        {
            string model = FixedString(info.Oem, 8);
            string sn = FixedString(info.Sn, 32);
            string hardware = FixedString(info.HardwareVersion, 8);
            string bootloader = FixedString(info.BootloaderVersion, 8);
            string interfaceVersion = FixedString(info.InterfaceVersion, 8);
            return $"Model: {(model.Length > 0 ? model : "-")} | SN: {(sn.Length > 0 ? sn : "-")} | Hardware: {(hardware.Length > 0 ? hardware : "-")} | Bootloader: {(bootloader.Length > 0 ? bootloader : "-")} | Interface firmware: {(interfaceVersion.Length > 0 ? interfaceVersion : "-")}";
        }

        private static string Basename(string path)
        {
            int slash = path.LastIndexOfAny(new[] { '/', '\\' });
            return slash < 0 ? path : path[(slash + 1)..];
        }

        private static bool ParseResetType(string text, out int value)
        {
            var names = new Dictionary<string, int>
            {
                ["hw-keep-low"] = 0, ["hw-none-reset"] = 1, ["hw-reset"] = 2,
                ["hw-core-reset"] = 3, ["core-reset"] = 4, ["vector-reset"] = 5,
                ["por-only"] = 6, ["por-and-release"] = 7,
            };
            if (names.TryGetValue(text, out value))
            {
                return true;
            }
            if (ParseInt(text, out uint parsed) && parsed <= 7)
            {
                value = (int)parsed;
                return true;
            }
            value = 3;
            return false;
        }

        private static bool WaitConnected(AtDevice device, TimeSpan timeout)
        {
            var deadline = DateTime.UtcNow + timeout;
            while (DateTime.UtcNow < deadline)
            {
                if (Bridge.powerwriter_at_bridge_target_status(device.Handle) != 0)
                {
                    return true;
                }
                Thread.Sleep(50);
            }
            return false;
        }

        private static byte[] ReadAllBytes(string path)
        {
            if (!File.Exists(path))
            {
                throw new CliException("File not found: " + path);
            }
            return File.ReadAllBytes(path);
        }

        // ------------------------------------------------------------------
        // Commands
        // ------------------------------------------------------------------
        /// <summary>Read and print writer information.</summary>
        private static int CommandInfo(CliOptions options, AtDevice device)
        {
            if (Bridge.powerwriter_at_bridge_get_writer_info(device.Handle, out var info) == 0)
            {
                return Fail(device, "read writer info");
            }
            Console.WriteLine("Model       : " + (FixedString(info.Oem, 8) is { Length: > 0 } model ? model : "-"));
            Console.WriteLine("SN          : " + (FixedString(info.Sn, 32) is { Length: > 0 } sn ? sn : "-"));
            Console.WriteLine("Hardware    : " + (FixedString(info.HardwareVersion, 8) is { Length: > 0 } hardware ? hardware : "-"));
            Console.WriteLine("Bootloader  : " + (FixedString(info.BootloaderVersion, 8) is { Length: > 0 } bootloader ? bootloader : "-"));
            Console.WriteLine("Interface FW: " + (FixedString(info.InterfaceVersion, 8) is { Length: > 0 } interfaceVersion ? interfaceVersion : "-"));
            Log(options, "info", "Writer info: " + WriterInfoText(info));
            if (ValueBool(options, "config", false))
            {
                if (Bridge.powerwriter_at_bridge_get_writer_config(device.Handle, out var config) == 0)
                {
                    return Fail(device, "read writer configuration");
                }
                Log(options, "info", "Read writer configuration");
                Console.WriteLine();
                Console.WriteLine(DescribeConfig(config));
            }
            return 0;
        }

        /// <summary>Read and print writer configuration.</summary>
        private static int CommandConfigGet(CliOptions options, AtDevice device)
        {
            if (Bridge.powerwriter_at_bridge_get_writer_config(device.Handle, out var config) == 0)
            {
                return Fail(device, "read writer configuration");
            }
            Log(options, "info", "Read writer configuration");
            Console.WriteLine(DescribeConfig(config));
            return 0;
        }

        /// <summary>Modify writer configuration from command-line options.</summary>
        private static int CommandConfigSet(CliOptions options, AtDevice device)
        {
            var stringRules = new (string Option, string[] Choices)[]
            {
                ("--erase-type", new[] { "chip", "none", "sector" }),
                ("--vext", new[] { "1.8", "3.3", "5.0", "external" }),
                ("--clock", new[] { "1", "10", "2", "20", "5" }),
                ("--buzzer", new[] { "0", "1", "off", "on" }),
                ("--auto", new[] { "0", "1", "off", "on" }),
                ("--disable-power-ap", new[] { "0", "1", "off", "on" }),
                ("--run-ap", new[] { "0", "1", "off", "on" }),
            };
            foreach (var rule in stringRules)
            {
                string key = rule.Option[2..];
                if (options.Values.TryGetValue(key, out string? value) &&
                    !IsChoice(value, rule.Choices))
                {
                    return ArgumentError("config-set",
                        InvalidChoice(rule.Option, value, rule.Choices));
                }
            }
            if (options.Values.TryGetValue("ob-update", out string? obUpdateText) &&
                !IsChoice(obUpdateText, "0", "1", "2", "3"))
            {
                return ArgumentError("config-set",
                    InvalidChoiceInt("--ob-update", obUpdateText, "0", "1", "2", "3"));
            }
            if (options.Values.TryGetValue("reset-pin", out string? resetPinText) &&
                !IsChoice(resetPinText, "0", "1", "2", "3", "4", "5", "6", "7"))
            {
                return ArgumentError("config-set",
                    InvalidChoiceInt("--reset-pin", resetPinText,
                                     "0", "1", "2", "3", "4", "5", "6", "7"));
            }

            if (Bridge.powerwriter_at_bridge_get_writer_config(device.Handle, out var config) == 0)
            {
                return Fail(device, "read writer configuration");
            }
            if (options.Values.TryGetValue("erase-type", out string? erase))
            {
                config.EraseType = erase switch { "none" => 0, "chip" => 1, "sector" => 2, _ => config.EraseType };
            }
            if (options.Values.TryGetValue("vext", out string? vext))
            {
                config.OutputVextType = vext switch { "1.8" => 0, "3.3" => 1, "5.0" => 2, "external" => 3, _ => config.OutputVextType };
            }
            if (options.Values.TryGetValue("clock", out string? clock))
            {
                config.ClockType = clock switch { "20" => 0, "10" => 1, "5" => 2, "2" => 3, "1" => 4, _ => config.ClockType };
            }
            if (options.Values.TryGetValue("buzzer", out string? buzzer))
            {
                config.BuzzerEnable = (byte)(buzzer is "on" or "1" ? 1 : 0);
            }
            if (ValueInt(options, "ob-update", out uint obUpdate)) config.ObUpdateType = (byte)obUpdate;
            if (options.Values.TryGetValue("auto", out string? auto)) config.TargetAutoEnable = (byte)(auto is "on" or "1" ? 1 : 0);
            if (ValueInt(options, "in-debounce", out uint inDebounce)) config.TargetAutoInDebounce = (ushort)inDebounce;
            if (ValueInt(options, "out-debounce", out uint outDebounce)) config.TargetAutoOutDebounce = (ushort)outDebounce;
            if (options.Values.TryGetValue("disable-power-ap", out string? disablePower)) config.DisablePowerAp = (byte)(disablePower is "on" or "1" ? 1 : 0);
            if (options.Values.TryGetValue("run-ap", out string? runAp)) config.RunAp = (byte)(runAp is "on" or "1" ? 1 : 0);
            if (ValueInt(options, "power-on-debounce", out uint powerOn)) config.PowerOnDebounce = (ushort)powerOn;
            if (ValueInt(options, "power-off-debounce", out uint powerOff)) config.PowerOffDebounce = (ushort)powerOff;
            if (ValueInt(options, "reset-pin", out uint resetPin)) config.ResetType = (byte)resetPin;

            if (Bridge.powerwriter_at_bridge_set_writer_config(device.Handle, ref config) == 0)
            {
                return Fail(device, "write writer configuration");
            }
            Log(options, "info", "Writer configuration updated");
            Console.WriteLine("Configuration updated:");
            Console.WriteLine(DescribeConfig(config));
            return 0;
        }

        /// <summary>Apply writer configuration from a JSON file.</summary>
        private static int CommandSetcfg(CliOptions options, AtDevice device)
        {
            string path = Value(options, "file");
            if (path.Length == 0)
            {
                throw new CliException("-setcfg requires -f config file");
            }
            string text = File.ReadAllText(path);
            Bridge.WriterConfig config = default;
            JsonDocument document;
            try
            {
                document = JsonDocument.Parse(text);
            }
            catch (JsonException)
            {
                throw new CliException(
                    "Failed to read config JSON: invalid JSON document");
            }
            using (document)
            {
                JsonElement root = document.RootElement;
                if (root.ValueKind != JsonValueKind.Object)
                {
                    throw new CliException(
                        "Failed to read config JSON: top-level value must be an object");
                }
                JsonElement names = JsonSection(root, "names");
                JsonElement baseConfig = JsonSection(root, "base config");
                JsonElement offline = JsonSection(root, "offline config");
                JsonElement output = JsonSection(root, "output config");
                CopyFixed(config.TargetVendor, 16, JsonText(names, "vendor", ""));
                CopyFixed(config.TargetSeries, 16, JsonText(names, "series", ""));
                CopyFixed(config.TargetModel, 16, JsonText(names, "model", ""));
                config.EraseType = (byte)JsonInt(baseConfig, "erase", 0);
                config.OutputVextType = (byte)JsonInt(baseConfig, "vext", 0);
                config.ClockType = (byte)JsonInt(baseConfig, "clock", 0);
                config.BuzzerEnable =
                    (byte)(JsonBool(baseConfig, "buzzer", false) ? 1 : 0);
                config.ObUpdateType =
                    (byte)JsonInt(baseConfig, "option byte type", 0);
                config.LimitNumberEnable =
                    (byte)(JsonBool(offline, "limit enable", false) ? 1 : 0);
                config.LimitNumber = (uint)JsonInt(offline, "limit number", 0);
                config.TargetAutoEnable =
                    (byte)(JsonBool(offline, "auto", false) ? 1 : 0);
                config.TargetAutoInDebounce =
                    (ushort)JsonInt(offline, "in debounce(ms)", 0);
                config.TargetAutoOutDebounce =
                    (ushort)JsonInt(offline, "out debounce(ms)", 0);
                config.DisablePowerAp = (byte)(JsonBool(
                    output, "disable power after programming", false) ? 1 : 0);
                config.RunAp =
                    (byte)(JsonBool(output, "run target after programming", false)
                               ? 1
                               : 0);
                config.PowerOnDebounce =
                    (ushort)JsonInt(output, "power on debounce(ms)", 0);
                config.PowerOffDebounce =
                    (ushort)JsonInt(output, "power off debounce(ms)", 0);
                config.ResetType = (byte)JsonInt(output, "reset pin ctrl", 0);
                if (Bridge.powerwriter_at_bridge_set_writer_config(device.Handle, ref config) == 0)
                {
                    return Fail(device, "write writer configuration");
                }
            }
            Log(options, "info", "Writer configuration updated");
            Console.WriteLine("Configuration updated:");
            Console.WriteLine(DescribeConfig(config));
            return 0;
        }

        private static void CopyFixed(byte* destination, int size, string text)
        {
            for (int index = 0; index < size; index++)
            {
                destination[index] = 0;
            }
            byte[] encoded = Encoding.UTF8.GetBytes(text);
            int length = Math.Min(size, encoded.Length);
            for (int index = 0; index < length; index++)
            {
                destination[index] = encoded[index];
            }
        }

        private static JsonElement JsonSection(JsonElement root, string name)
        {
            if (root.TryGetProperty(name, out JsonElement value) &&
                value.ValueKind == JsonValueKind.Object)
            {
                return value;
            }
            return default;
        }

        private static string JsonText(JsonElement section, string key, string fallback)
        {
            if (section.ValueKind != JsonValueKind.Object ||
                !section.TryGetProperty(key, out JsonElement value))
            {
                return fallback;
            }
            return value.ValueKind switch
            {
                JsonValueKind.String => value.GetString() ?? "",
                JsonValueKind.Number =>
                    value.GetDouble().ToString(CultureInfo.InvariantCulture),
                JsonValueKind.True => "True",
                JsonValueKind.False => "False",
                _ => fallback,
            };
        }

        private static int JsonInt(JsonElement section, string key, int fallback)
        {
            if (section.ValueKind != JsonValueKind.Object ||
                !section.TryGetProperty(key, out JsonElement value))
            {
                return fallback;
            }
            switch (value.ValueKind)
            {
                case JsonValueKind.Number:
                    return (int)value.GetDouble();
                case JsonValueKind.True:
                    return 1;
                case JsonValueKind.False:
                    return 0;
                case JsonValueKind.String:
                    return int.TryParse(value.GetString(), NumberStyles.Integer,
                                        CultureInfo.InvariantCulture, out int parsed)
                        ? parsed
                        : fallback;
                default:
                    return fallback;
            }
        }

        private static bool JsonBool(JsonElement section, string key, bool fallback)
        {
            if (section.ValueKind != JsonValueKind.Object ||
                !section.TryGetProperty(key, out JsonElement value))
            {
                return fallback;
            }
            switch (value.ValueKind)
            {
                case JsonValueKind.True:
                    return true;
                case JsonValueKind.False:
                    return false;
                case JsonValueKind.Number:
                    return value.GetDouble() != 0.0;
                case JsonValueKind.String:
                    string lowered = (value.GetString() ?? "").ToLowerInvariant();
                    return lowered is "1" or "on" or "true" or "yes";
                default:
                    return fallback;
            }
        }

        /// <summary>Change the AT baud rate.</summary>
        private static int CommandSetBaud(CliOptions options, AtDevice device)
        {
            if (options.Positional.Count == 0 ||
                !uint.TryParse(options.Positional[0], out uint baudrate))
            {
                return ArgumentError("set-baud",
                    "the following arguments are required: baudrate");
            }
            if (!device.SetBaudrate((int)baudrate))
            {
                return Fail(device, "set AT baud rate");
            }
            Log(options, "info", $"AT baud rate switched to {baudrate}");
            Console.WriteLine($"AT baud rate set to {baudrate} (the device replies at the old baud rate first; the host serial port has switched over)");
            return 0;
        }

        /// <summary>Send the target connect command.</summary>
        private static int CommandConnect(CliOptions options, AtDevice device)
        {
            if (Bridge.powerwriter_at_bridge_target_connect(device.Handle) == 0)
            {
                return Fail(device, "connect target chip");
            }
            Log(options, "info", "Sent target chip connect command");
            Console.WriteLine("Target chip connect command sent");
            Console.WriteLine("To check the connection status, run: status");
            return 0;
        }

        /// <summary>Poll and print target connection status.</summary>
        private static int CommandStatus(AtDevice device)
        {
            if (WaitConnected(device, TimeSpan.FromSeconds(5)))
            {
                Console.WriteLine("Target chip connected");
                return 0;
            }
            Console.WriteLine("Target chip not connected (error: " + FormatError(device.LastError) + ")");
            return 1;
        }

        /// <summary>Read and print the target chip ID.</summary>
        private static int CommandId(CliOptions options, AtDevice device)
        {
            if (Bridge.powerwriter_at_bridge_target_get_id(device.Handle, out var chip) == 0)
            {
                return Fail(device, "read target chip ID");
            }
            int size = Math.Min((int)chip.Size, 16);
            var data = new byte[size];
            for (int index = 0; index < size; index++)
            {
                data[index] = chip.Data[index];
            }
            string hex = string.Join(" ", data.Select(value => value.ToString("X2")));
            string valueHex = Convert.ToHexString(data).TrimStart('0');
            if (valueHex.Length == 0)
            {
                valueHex = "0";
            }
            Log(options, "info", "Target chip ID: " + hex);
            Console.WriteLine("Target chip ID: " + hex);
            Console.WriteLine("Value       : 0x" + valueHex);
            return 0;
        }

        /// <summary>Read target memory in 256-byte chunks.</summary>
        private static int CommandRead(CliOptions options, AtDevice device)
        {
            if (options.Positional.Count < 2)
            {
                string missing = options.Positional.Count == 0 ? "address, size" : "size";
                return ArgumentError("read", "the following arguments are required: " + missing);
            }
            if (!long.TryParse(options.Positional[0], NumberStyles.AllowLeadingSign,
                               CultureInfo.InvariantCulture, out long addressValue))
            {
                return ArgumentError("read", "argument address: invalid parse_int value: '" +
                                             options.Positional[0] + "'");
            }
            if (!long.TryParse(options.Positional[1], NumberStyles.AllowLeadingSign,
                               CultureInfo.InvariantCulture, out long sizeValue))
            {
                return ArgumentError("read", "argument size: invalid parse_int value: '" +
                                             options.Positional[1] + "'");
            }
            if (sizeValue <= 0)
            {
                throw new CliException("Read length must be greater than 0");
            }
            if (sizeValue > uint.MaxValue)
            {
                throw new CliException("Read length is too large: " +
                                       options.Positional[1]);
            }
            uint address = (uint)addressValue;
            uint size = (uint)sizeValue;
            var data = new List<byte>((int)size);
            uint offset = 0;
            var progress = new ProgressPrinter();
            bool showProgress = size > PackageSize && !Console.IsErrorRedirected;
            while (offset < size)
            {
                uint chunk = Math.Min((uint)PackageSize, size - offset);
                if (Bridge.powerwriter_at_bridge_target_read(device.Handle, address + offset, chunk, out var block) == 0)
                {
                    return Fail(device, "read target memory");
                }
                int received = (int)Math.Min(block.Size, (uint)PackageSize);
                for (int index = 0; index < received; index++)
                {
                    data.Add(block.Data[index]);
                }
                offset += (uint)received;
                if (received == 0)
                {
                    break;
                }
                if (showProgress)
                {
                    progress.Update("Read", offset, size);
                }
            }
            if (showProgress)
            {
                progress.Finish();
            }
            string output = Value(options, "output");
            if (output.Length > 0)
            {
                File.WriteAllBytes(output, data.ToArray());
                Console.WriteLine($"Saved {data.Count} bytes to {output}");
            }
            else
            {
                Console.WriteLine(Hexdump(data.ToArray(), address));
            }
            return 0;
        }

        /// <summary>Write a file to target memory with optional verification.</summary>
        private static int CommandWrite(CliOptions options, AtDevice device)
        {
            if (options.Positional.Count < 2)
            {
                string missing = options.Positional.Count == 0 ? "address, file" : "file";
                return ArgumentError("write", "the following arguments are required: " + missing);
            }
            if (!ParseInt(options.Positional[0], out uint address))
            {
                return ArgumentError("write", "argument address: invalid parse_int value: '" +
                                              options.Positional[0] + "'");
            }
            byte[] data = ReadAllBytes(options.Positional[1]);
            if (data.Length == 0)
            {
                throw new CliException("File is empty: " + options.Positional[1]);
            }
            bool prepare = !ValueBool(options, "no-prepare", false);
            if (prepare && Bridge.powerwriter_at_bridge_target_write_prepare(device.Handle, (uint)data.Length) == 0)
            {
                return Fail(device, "prepare to write target memory");
            }
            var progress = new ProgressPrinter();
            int offset = 0;
            while (offset < data.Length)
            {
                int chunk = Math.Min(PackageSize, data.Length - offset);
                var part = new byte[chunk];
                Array.Copy(data, offset, part, 0, chunk);
                if (Bridge.powerwriter_at_bridge_target_write(device.Handle, address + (uint)offset, part, (uint)chunk) == 0)
                {
                    return Fail(device, "write target memory");
                }
                offset += chunk;
                progress.Update("Write", (uint)offset, (uint)data.Length);
            }
            progress.Finish();
            Log(options, "info", $"Write complete: 0x{address:X8}, {data.Length} bytes");
            Console.WriteLine($"Write complete: {data.Length} bytes @ 0x{address:X8}");
            if (ValueBool(options, "verify", false))
            {
                Console.Error.WriteLine("Verifying...");
                var readback = new List<byte>(data.Length);
                uint readOffset = 0;
                while (readOffset < data.Length)
                {
                    uint chunk = Math.Min((uint)PackageSize, (uint)data.Length - readOffset);
                    if (Bridge.powerwriter_at_bridge_target_read(device.Handle, address + readOffset, chunk, out var block) == 0)
                    {
                        return Fail(device, "read target memory");
                    }
                    int received = (int)Math.Min(block.Size, (uint)PackageSize);
                    for (int index = 0; index < received; index++)
                    {
                        readback.Add(block.Data[index]);
                    }
                    readOffset += (uint)received;
                    if (received == 0)
                    {
                        break;
                    }
                }
                for (int index = 0; index < data.Length; index++)
                {
                    if (index >= readback.Count || readback[index] != data[index])
                    {
                        Console.Error.WriteLine($"Verification failed: offset 0x{index:X} expected 0x{data[index]:X2} got 0x{(index < readback.Count ? readback[index] : 0):X2}");
                        return 1;
                    }
                }
                Console.WriteLine("Verification passed");
            }
            return 0;
        }

        /// <summary>Send the write prepare command.</summary>
        private static int CommandWritePrepare(CliOptions options, AtDevice device)
        {
            if (options.Positional.Count == 0)
            {
                return ArgumentError("write-prepare",
                    "the following arguments are required: total");
            }
            if (!ParseInt(options.Positional[0], out uint total))
            {
                return ArgumentError("write-prepare",
                    "argument total: invalid parse_int value: '" + options.Positional[0] + "'");
            }
            if (Bridge.powerwriter_at_bridge_target_write_prepare(device.Handle, total) == 0)
            {
                return Fail(device, "prepare to write target memory");
            }
            Console.WriteLine($"Write prepare command sent: total length {total} bytes");
            return 0;
        }

        /// <summary>Erase the whole target chip.</summary>
        private static int CommandErase(CliOptions options, AtDevice device)
        {
            uint timeout = uint.TryParse(Value(options, "timeout"), out uint eraseTimeout)
                ? eraseTimeout
                : 10000;
            if (Bridge.powerwriter_at_bridge_target_erase(device.Handle, (int)timeout) == 0)
            {
                return Fail(device, "erase target chip");
            }
            Log(options, "info", "Target chip erase complete");
            Console.WriteLine("Full-chip erase complete");
            return 0;
        }

        /// <summary>Erase target sectors.</summary>
        private static int CommandEraseSector(CliOptions options, AtDevice device)
        {
            if (options.Positional.Count < 2)
            {
                string missing = options.Positional.Count == 0 ? "address, size" : "size";
                return ArgumentError("erase-sector",
                    "the following arguments are required: " + missing);
            }
            if (!ParseInt(options.Positional[0], out uint address))
            {
                return ArgumentError("erase-sector",
                    "argument address: invalid parse_int value: '" + options.Positional[0] + "'");
            }
            if (!ParseInt(options.Positional[1], out uint size))
            {
                return ArgumentError("erase-sector",
                    "argument size: invalid parse_int value: '" + options.Positional[1] + "'");
            }
            uint timeout = uint.TryParse(Value(options, "timeout"), out uint sectorTimeout)
                ? sectorTimeout
                : 10000;
            if (Bridge.powerwriter_at_bridge_target_erase_sector(device.Handle, address, size, (int)timeout) == 0)
            {
                return Fail(device, "erase target sector");
            }
            Log(options, "info", $"Target sector erase complete: 0x{address:X8}+0x{size:X}");
            Console.WriteLine("Sector erase complete");
            return 0;
        }

        /// <summary>Read and print the target OptionByte.</summary>
        private static int CommandObRead(CliOptions options, AtDevice device)
        {
            if (Bridge.powerwriter_at_bridge_target_read_ob(device.Handle, out var optionByte) == 0)
            {
                return Fail(device, "read target OptionByte");
            }
            uint size = (uint)Math.Min((int)optionByte.Size, 1024);
            var data = new byte[size];
            for (int index = 0; index < size; index++)
            {
                data[index] = optionByte.Data[index];
            }
            Log(options, "info", $"Read target OptionByte ({size} bytes)");
            string output = Value(options, "output");
            if (output.Length > 0)
            {
                File.WriteAllBytes(output, data);
                Console.WriteLine($"Saved {size} bytes to {output}");
            }
            else
            {
                Console.WriteLine($"OptionByte ({size} bytes):");
                Console.WriteLine(Hexdump(data));
            }
            return 0;
        }

        /// <summary>Write the vendor default OptionByte.</summary>
        private static int CommandObWriteVendor(CliOptions options, AtDevice device)
        {
            uint timeout = uint.TryParse(Value(options, "timeout"), out uint vendorTimeout)
                ? vendorTimeout
                : 5000;
            if (Bridge.powerwriter_at_bridge_target_write_vendor_ob(device.Handle, (int)timeout) == 0)
            {
                return Fail(device, "write vendor default OptionByte");
            }
            Log(options, "info", "Wrote vendor default OptionByte");
            Console.WriteLine("Vendor default OptionByte written");
            return 0;
        }

        /// <summary>Write the user OptionByte.</summary>
        private static int CommandObWriteUser(CliOptions options, AtDevice device)
        {
            uint timeout = uint.TryParse(Value(options, "timeout"), out uint userTimeout)
                ? userTimeout
                : 5000;
            if (Bridge.powerwriter_at_bridge_target_write_user_ob(device.Handle, (int)timeout) == 0)
            {
                return Fail(device, "write user OptionByte");
            }
            Log(options, "info", "Wrote user OptionByte");
            Console.WriteLine("User OptionByte written");
            return 0;
        }

        /// <summary>Reset the target chip.</summary>
        private static int CommandReset(CliOptions options, AtDevice device)
        {
            string text = Value(options, "type", "hw-core-reset");
            if (!ParseResetType(text, out int resetType))
            {
                throw new CliException("Invalid reset type: " + text);
            }
            if (Bridge.powerwriter_at_bridge_target_reset(device.Handle, (uint)resetType) == 0)
            {
                return Fail(device, "reset target chip");
            }
            Log(options, "info", $"Sent target reset command (type={resetType})");
            Console.WriteLine($"Reset command sent (type={resetType})");
            return 0;
        }

        /// <summary>Print offline project information.</summary>
        private static int CommandProjectInfo(CliOptions options, AtDevice device)
        {
            if (Bridge.powerwriter_at_bridge_project_info_extended(device.Handle, out var info) == 0)
            {
                return Fail(device, "read offline project info");
            }
            Log(options, "info",
                $"Offline project: {(info.Activate != 0 ? "active" : "inactive")}, {info.Size} bytes, CRC32=0x{info.Crc32:X8}");
            Console.WriteLine("Project status: " + (info.Activate != 0 ? "valid" : "invalid"));
            Console.WriteLine($"Project size: {info.Size} bytes");
            Console.WriteLine($"CRC32   : 0x{info.Crc32:X8}");
            if (info.ProjectNameLength == 0)
            {
                return 0;
            }
            IntPtr projectNamePointer = Bridge.powerwriter_at_bridge_project_name(
                device.Handle, out uint projectNameLength);
            if (projectNamePointer == IntPtr.Zero)
            {
                return Fail(device, "read project name");
            }
            string projectName = DecodeProjectName(projectNamePointer, projectNameLength);
            Console.WriteLine("Project name: " + (projectName.Length > 0 ? projectName : "-"));
            Console.WriteLine("Project readback: " +
                              (info.DisableReadable != 0 ? "enabled (password excluded)" : "disabled"));
            Console.WriteLine($"Option byte checksum: 0x{info.OptionByteChecksum:X8}");
            Console.WriteLine($"Firmware count: {info.FirmwaresCount}");
            Console.WriteLine($"Total checksum: 0x{info.TotalChecksum:X16}");
            for (uint index = 0; index < info.FirmwaresCount; index++)
            {
                if (Bridge.powerwriter_at_bridge_project_firmware_info(
                        device.Handle, index, out var firmware) == 0)
                {
                    return Fail(device, "read project firmware info");
                }
                IntPtr namePointer = Bridge.powerwriter_at_bridge_project_firmware_name(
                    device.Handle, index, out uint nameLength);
                if (nameLength > 0 && namePointer == IntPtr.Zero)
                {
                    return Fail(device, "read project firmware name");
                }
                string firmwareName = DecodeProjectName(namePointer, nameLength);
                Console.WriteLine(
                    $"Firmware[{index}]: {(firmwareName.Length > 0 ? firmwareName : "-")} | " +
                    $"addr=0x{firmware.FlashAddr:X8} | size={firmware.FlashSize} | " +
                    $"CRC32=0x{firmware.OriginDataCrc32:X8} | checksum=0x{firmware.OriginDataChecksum:X16}");
            }
            return 0;
        }

        /// <summary>Load an offline project into the writer.</summary>
        private static int CommandProjectLoad(CliOptions options, AtDevice device)
        {
            if (options.Positional.Count == 0)
            {
                return ArgumentError("project-load", "the following arguments are required: file");
            }
            byte[] data = ReadAllBytes(options.Positional[0]);
            if (data.Length == 0)
            {
                throw new CliException("[Error] " + FormatError(ErrorCodeSize) + " (Project file is empty)");
            }
            string name = Value(options, "name");
            if (name.Length == 0)
            {
                name = Basename(options.Positional[0]);
            }
            string password = Value(options, "password");
            string nameEncoding = Value(options, "name-encoding", "auto");
            string encoding = nameEncoding;
            if (encoding == "auto")
            {
                Bridge.WriterInfo writer;
                if (Bridge.powerwriter_at_bridge_get_writer_info(device.Handle, out writer) != 0)
                {
                    Log(options, "info", "Writer info: " + WriterInfoText(writer));
                }
                string oem = FixedString(writer.Oem, 8).ToUpperInvariant();
                encoding = oem.StartsWith("PWX1", StringComparison.Ordinal) ? "utf-8" : "gbk";
            }
            byte[] encodedName = EncodeProjectName(name, encoding);
            var progress = new ProgressPrinter();
            Bridge.ProgressCallback callback = (user, total, processed) =>
                progress.Update("Loading project", processed, total);
            int result = Bridge.powerwriter_at_bridge_project_load(device.Handle, encodedName, Utf8Z(password),
                                                  data, (uint)data.Length, callback,
                                                  IntPtr.Zero);
            progress.Finish();
            GC.KeepAlive(callback);
            if (result == 0)
            {
                return Fail(device, "load offline project");
            }
            Log(options, "info", $"Offline project loaded: {name} ({data.Length} bytes)");
            Console.WriteLine("Project loaded: " + name);
            return 0;
        }

        /// <summary>Disable the offline project.</summary>
        private static int CommandProjectDisable(CliOptions options, AtDevice device)
        {
            if (Bridge.powerwriter_at_bridge_project_disable(device.Handle) == 0)
            {
                return Fail(device, "disable offline project");
            }
            Log(options, "info", "Offline project disabled");
            Console.WriteLine("Offline project disabled");
            return 0;
        }

        /// <summary>Start offline programming.</summary>
        private static int CommandOfflineStart(CliOptions options, AtDevice device)
        {
            if (Bridge.powerwriter_at_bridge_offline_start(device.Handle) == 0)
            {
                return Fail(device, "start offline write");
            }
            Log(options, "info", "Offline write started");
            Console.WriteLine("Offline programming started");
            Console.WriteLine("To check progress, run: offline-status");
            return 0;
        }

        /// <summary>Start offline programming with barcode data.</summary>
        private static int CommandOfflineStartWithBarcode(CliOptions options, AtDevice device)
        {
            string code = Value(options, "code");
            if (!long.TryParse(Value(options, "address"), NumberStyles.AllowLeadingSign,
                               CultureInfo.InvariantCulture, out long addressValue) ||
                addressValue < 0 || addressValue > 0xFFFFFFFFL)
            {
                throw new CliException(
                    "[Error] " + FormatError(ErrorCodeSize) + " (write_address must be 0..0xFFFFFFFF)");
            }
            uint address = (uint)addressValue;
            uint valueType = 0;
            if (long.TryParse(Value(options, "type", "0"), NumberStyles.AllowLeadingSign,
                              CultureInfo.InvariantCulture, out long typeValue))
            {
                if (typeValue < 0 || typeValue > 0xFFFFFFFFL)
                {
                    throw new CliException(
                        "[Error] " + FormatError(ErrorCodeSize) + " (value_type must be 0..0xFFFFFFFF)");
                }
                valueType = (uint)typeValue;
            }
            uint programType = 1;
            if (long.TryParse(Value(options, "program", "1"), NumberStyles.AllowLeadingSign,
                              CultureInfo.InvariantCulture, out long programValue))
            {
                if (programValue < 0 || programValue > 0xFFFFFFFFL)
                {
                    throw new CliException(
                        "[Error] " + FormatError(ErrorCodeSize) + " (programming_type must be 0..0xFFFFFFFF)");
                }
                programType = (uint)programValue;
            }
            bool align = ValueBool(options, "align", false);
            long alignValue = 4;
            if (!long.TryParse(Value(options, "align-to"), NumberStyles.AllowLeadingSign,
                               CultureInfo.InvariantCulture, out alignValue))
            {
                alignValue = 4;
            }
            long paddingValue = 0xFF;
            if (!long.TryParse(Value(options, "padding"), NumberStyles.AllowLeadingSign,
                               CultureInfo.InvariantCulture, out paddingValue))
            {
                paddingValue = 0xFF;
            }
            if (alignValue < 0 || alignValue > 0xFFFF)
            {
                throw new CliException(
                    "[Error] " + FormatError(ErrorCodeSize) + " (align_to_bytes must be 0..65535)");
            }
            if (paddingValue < 0 || paddingValue > 0xFF)
            {
                throw new CliException(
                    "[Error] " + FormatError(ErrorCodeSize) + " (align_padding_value must be 0..255)");
            }
            uint alignTo = (uint)alignValue;
            uint padding = (uint)paddingValue;
            if (Bridge.powerwriter_at_bridge_offline_start_with_barcode(device.Handle, code, valueType,
                                                       programType, address, align ? 1 : 0,
                                                       (ushort)alignTo, (byte)padding) == 0)
            {
                return Fail(device, "start offline write with barcode");
            }
            Log(options, "info", "Offline write started with barcode: " + code);
            Console.WriteLine("Offline programming started with barcode");
            Console.WriteLine("To check progress, run: offline-status");
            return 0;
        }

        /// <summary>Query offline programming status once.</summary>
        private static int CommandOfflineStatus(AtDevice device)
        {
            if (Bridge.powerwriter_at_bridge_offline_status(device.Handle, out var status) == 0)
            {
                int code = device.LastError;
                if (code == 0)
                {
                    code = 43;
                }
                Console.Error.WriteLine("[Error] " + FormatError(code) + " (Failed to query offline write status)");
                return 1;
            }
            if (status.Status == Bridge.StatusOk)
            {
                Console.WriteLine("Offline programming complete");
                return 0;
            }
            if (status.Status == Bridge.StatusError)
            {
                int code = device.LastError;
                Console.WriteLine($"Offline status query returned error code {code} ({FormatError(code)}) (the device may not be programming)");
                return 1;
            }
            if (status.Status == Bridge.StatusProgress)
            {
                if (status.Processed > status.Total)
                {
                    Console.WriteLine("Offline programming: preparing...");
                }
                else
                {
                    Console.WriteLine($"Offline programming: {status.Processed}/{status.Total}");
                }
                return 0;
            }
            Console.WriteLine("Offline programming status unknown");
            return 0;
        }

        /// <summary>Switch the offline project.</summary>
        private static int CommandProjectSwitch(CliOptions options, AtDevice device)
        {
            if (options.Positional.Count == 0)
            {
                return ArgumentError("project-switch",
                    "the following arguments are required: name");
            }
            string name = options.Positional[0];
            string password = Value(options, "password");
            string nameEncoding = Value(options, "name-encoding", "auto");
            bool reload = ValueBool(options, "reload", false);
            string encoding = nameEncoding;
            if (encoding == "auto")
            {
                Bridge.WriterInfo writer;
                if (Bridge.powerwriter_at_bridge_get_writer_info(device.Handle, out writer) != 0)
                {
                    Log(options, "info", "Writer info: " + WriterInfoText(writer));
                }
                string oem = FixedString(writer.Oem, 8).ToUpperInvariant();
                encoding = oem.StartsWith("PWX1", StringComparison.Ordinal) ? "utf-8" : "gbk";
            }
            byte[] encodedName = EncodeProjectName(name, encoding);
            if (Bridge.powerwriter_at_bridge_project_switch(device.Handle, reload ? 1 : 0, encodedName,
                                           Utf8Z(password)) == 0)
            {
                return Fail(device, "switch offline project");
            }
            Log(options, "info", "Switched offline project: " + name);
            Console.WriteLine("Switched project: " + name);
            return 0;
        }

        /// <summary>Send broadcast data.</summary>
        private static int CommandBroadcast(CliOptions options, AtDevice device)
        {
            if (options.Positional.Count == 0 && !options.Values.ContainsKey("data"))
            {
                return ArgumentError("broadcast",
                    "the following arguments are required: data");
            }
            string directionText = Value(options, "dir", "cdc2uart");
            string source = options.Positional[0];
            byte[] data;
            if (ValueBool(options, "hex", false))
            {
                if (!TryHexPayload(source, out data, out string error))
                {
                    throw new CliException("Invalid hexadecimal data format: " + error);
                }
            }
            else
            {
                data = Encoding.UTF8.GetBytes(source);
            }
            if (data.Length == 0)
            {
                throw new CliException(
                    "[Error] " + FormatError(ErrorCodeSize) + " (Broadcast data is empty)");
            }
            int direction = directionText == "uart2cdc" ? 1 : 0;
            bool keepFrame = ValueBool(options, "keep-frame", false);
            bool waitResponse = ValueBool(options, "wait-rsp", false);
            uint timeout = uint.TryParse(Value(options, "timeout"), out uint parsedTimeout)
                ? parsedTimeout
                : 5000;
            Bridge.BroadcastResponse response = default;
            int packets = 0;
            for (int offset = 0; offset < data.Length; offset += PackageSize)
            {
                int chunk = Math.Min(PackageSize, data.Length - offset);
                var part = new byte[chunk];
                Array.Copy(data, offset, part, 0, chunk);
                if (Bridge.powerwriter_at_bridge_broadcast(device.Handle, part, (uint)chunk, direction,
                                          keepFrame ? 1 : 0, waitResponse ? 1 : 0,
                                          (int)timeout, out Bridge.BroadcastResponse chunkResponse) == 0)
                {
                    return Fail(device, "send broadcast");
                }
                response = chunkResponse;
                packets++;
            }
            Log(options, "info",
                $"Broadcast sent: {data.Length} bytes ({packets} packets)");
            Console.WriteLine($"Broadcast sent: {data.Length} bytes");
            if (waitResponse)
            {
                uint size = Math.Min(response.Size, 256);
                var payload = new byte[size];
                for (int index = 0; index < size; index++)
                {
                    payload[index] = response.Data[index];
                }
                Console.WriteLine($"Response received: {size} bytes");
                Console.WriteLine(Hexdump(payload));
            }
            return 0;
        }

        /// <summary>Read one normalized I2C option as a signed 64-bit integer.</summary>
        private static bool ReadI2cNumber(CliOptions options, string key, long fallback,
                                          out long value)
        {
            if (!options.Values.TryGetValue(key, out string? text) || text.Length == 0)
            {
                value = fallback;
                return true;
            }
            return long.TryParse(text, NumberStyles.AllowLeadingSign,
                                 CultureInfo.InvariantCulture, out value);
        }

        /// <summary>Parse and validate the I2C options shared by write and read.</summary>
        private static void LoadI2cCommon(CliOptions options)
        {
            if (!ReadI2cNumber(options, "slave", 0, out long slave) ||
                !ReadI2cNumber(options, "access-address", 0, out long accessAddress) ||
                !ReadI2cNumber(options, "access-address-length", 1, out long accessAddressLength) ||
                !ReadI2cNumber(options, "clock", 100, out long clock) ||
                !ReadI2cNumber(options, "timeout", 1000, out long timeout) ||
                !ReadI2cNumber(options, "index", 0, out long index))
            {
                throw new CliException("Invalid I2C option value");
            }
            bool tenBit = options.Values.ContainsKey("ten-bit");
            long slaveMaximum = tenBit ? 0x3FF : 0x7F;
            if (slave < 0 || slave > slaveMaximum)
            {
                throw new CliException(
                    "I2C slave address must be 0x00..0x7F (or 0x000..0x3FF with --ten-bit)");
            }
            if (accessAddressLength < 0 || accessAddressLength > 4)
            {
                throw new CliException("I2C access address length must be 0..4");
            }
            if (accessAddressLength > 0)
            {
                long accessMaximum = (1L << (int)(8 * accessAddressLength)) - 1L;
                if (accessAddress < 0 || accessAddress > accessMaximum)
                {
                    throw new CliException(
                        $"I2C access address does not fit in {accessAddressLength} byte(s)");
                }
            }
            if (clock < 0 || clock > 3400)
            {
                throw new CliException("I2C clock must be 0..3400 kHz");
            }
            if (timeout < 0 || timeout > 60000)
            {
                throw new CliException("I2C timeout must be 0..60000 ms");
            }
            if (index < 0 || index > 0xFFFFFFFFL)
            {
                throw new CliException("I2C index must be 0..0xFFFFFFFF");
            }
            options.I2cSlave = slave;
            options.I2cAccessAddress = accessAddress;
            options.I2cAccessAddressLength = accessAddressLength;
            options.I2cClock = clock;
            options.I2cTimeout = timeout;
            options.I2cIndex = index;
            options.I2cTenBit = tenBit;
            options.I2cPrepared = true;
        }

        /// <summary>Validate an i2c-write command and prepare its payload before opening.</summary>
        private static void PrepareI2cWrite(CliOptions options)
        {
            LoadI2cCommon(options);
            byte[] inputData;
            if (options.Values.TryGetValue("data", out string? dataText))
            {
                if (!TryParseHexBytes(dataText, out inputData, out string error))
                {
                    throw new CliException("Invalid hexadecimal data format: " + error);
                }
            }
            else if (options.Values.TryGetValue("data-file", out string? dataFile))
            {
                if (!File.Exists(dataFile))
                {
                    throw new CliException("File not found: " + dataFile);
                }
                try
                {
                    inputData = File.ReadAllBytes(dataFile);
                }
                catch (Exception)
                {
                    throw new CliException("Cannot read " + dataFile);
                }
            }
            else
            {
                inputData = Array.Empty<byte>();
            }
            int writeLength;
            if (options.Values.TryGetValue("length", out string? lengthText))
            {
                if (!long.TryParse(lengthText, NumberStyles.AllowLeadingSign,
                                   CultureInfo.InvariantCulture, out long length) ||
                    length < 0 || length > 256)
                {
                    throw new CliException("I2C write length must be 0..256");
                }
                if (length > inputData.Length)
                {
                    throw new CliException("I2C write length exceeds input data length");
                }
                writeLength = (int)length;
            }
            else
            {
                if (inputData.Length > 256)
                {
                    throw new CliException("I2C write data must be at most 256 bytes");
                }
                writeLength = inputData.Length;
            }
            if (writeLength != inputData.Length)
            {
                byte[] sliced = new byte[writeLength];
                Array.Copy(inputData, sliced, writeLength);
                inputData = sliced;
            }
            options.I2cWriteData = inputData;
            options.I2cPrepared = true;
        }

        /// <summary>Validate an i2c-read command before opening the device.</summary>
        private static void PrepareI2cRead(CliOptions options)
        {
            LoadI2cCommon(options);
            if (!ReadI2cNumber(options, "length", 0, out long length) ||
                length < 1 || length > 256)
            {
                throw new CliException("I2C read length must be 1..256");
            }
            options.I2cLength = length;
            options.I2cNoRepeatedStart = options.Values.ContainsKey("no-repeated-start");
            options.I2cPrepared = true;
        }

        /// <summary>Write bytes to an I2C slave through the pass-through extension command.</summary>
        private static int CommandI2cWrite(CliOptions options, AtDevice device)
        {
            uint flags = options.I2cTenBit ? 1u : 0u;
            uint effectiveAccessAddress = options.I2cAccessAddressLength > 0
                ? unchecked((uint)options.I2cAccessAddress) : 0u;
            uint index = unchecked((uint)options.I2cIndex);
            byte[] data = options.I2cWriteData;
            byte[]? payload = data.Length > 0 ? data : null;
            uint status = 0;
            if (Bridge.powerwriter_at_bridge_i2c_write(
                    device.Handle, flags, unchecked((uint)options.I2cSlave),
                    effectiveAccessAddress, unchecked((uint)options.I2cAccessAddressLength),
                    payload, (uint)data.Length, unchecked((uint)options.I2cClock),
                    unchecked((uint)options.I2cTimeout), index, out status) == 0)
            {
                return Fail(device, "i2c write");
            }
            Log(options, "info",
                $"I2C write: slave=0x{options.I2cSlave:X} access-address=0x{effectiveAccessAddress:X} access-address-length={options.I2cAccessAddressLength} data={data.Length} byte(s) index=0x{index:X}");
            uint effectiveClock = options.I2cClock != 0
                ? (uint)options.I2cClock : 100u;
            uint effectiveTimeout = options.I2cTimeout != 0
                ? (uint)options.I2cTimeout : 1000u;
            Console.WriteLine(
                $"I2C write complete: slave=0x{options.I2cSlave:X}, access-address=0x{effectiveAccessAddress:X}, access-address-length={options.I2cAccessAddressLength}, data={data.Length} byte(s), clock={effectiveClock} kHz, timeout={effectiveTimeout} ms, index={index}");
            return 0;
        }

        /// <summary>Read bytes from an I2C slave through the pass-through extension command.</summary>
        private static int CommandI2cRead(CliOptions options, AtDevice device)
        {
            uint flags = 0u;
            if (options.I2cTenBit)
            {
                flags |= 1u;
            }
            if (!options.I2cNoRepeatedStart)
            {
                flags |= 2u;
            }
            uint effectiveAccessAddress = options.I2cAccessAddressLength > 0
                ? unchecked((uint)options.I2cAccessAddress) : 0u;
            uint index = unchecked((uint)options.I2cIndex);
            int requestedLength = (int)options.I2cLength;
            var buffer = new byte[requestedLength];
            uint actualLength = 0;
            uint status = 0;
            if (Bridge.powerwriter_at_bridge_i2c_read(
                    device.Handle, flags, unchecked((uint)options.I2cSlave),
                    effectiveAccessAddress, unchecked((uint)options.I2cAccessAddressLength),
                    buffer, (uint)buffer.Length, (uint)requestedLength,
                    out actualLength, unchecked((uint)options.I2cClock),
                    unchecked((uint)options.I2cTimeout), index, out status) == 0)
            {
                return Fail(device, "i2c read");
            }
            int actual = actualLength < (uint)requestedLength
                ? (int)actualLength : requestedLength;
            if (actual != buffer.Length)
            {
                Array.Resize(ref buffer, actual);
            }
            Log(options, "info",
                $"I2C read: slave=0x{options.I2cSlave:X} access-address=0x{effectiveAccessAddress:X} access-address-length={options.I2cAccessAddressLength} read={buffer.Length} byte(s) index=0x{index:X}");
            string output = Value(options, "output");
            if (output.Length > 0)
            {
                try
                {
                    File.WriteAllBytes(output, buffer);
                }
                catch (Exception)
                {
                    throw new CliException("Cannot write " + output);
                }
                Console.WriteLine($"Saved {buffer.Length} bytes to {output}");
            }
            else
            {
                Console.WriteLine(Hexdump(buffer));
            }
            return 0;
        }

        /// <summary>Validate target checksum options before opening the device.</summary>
        private static void PrepareTargetChecksum(CliOptions options)
        {
            if (!ReadI2cNumber(options, "timeout", 3000, out long timeout) ||
                !ReadI2cNumber(options, "index", 0, out long index))
            {
                throw new CliException("Invalid target checksum option value");
            }
            if (timeout < 0 || timeout > 120000)
            {
                throw new CliException("Target checksum timeout must be 0..120000 ms");
            }
            if (index < 0 || index > 0xFFFFFFFFL)
            {
                throw new CliException("Target checksum index must be 0..0xFFFFFFFF");
            }
            options.ChecksumTimeout = timeout;
            options.ChecksumIndex = index;
            options.ChecksumPrepared = true;
        }

        /// <summary>Read the target chip 4-byte checksum through the extension command.</summary>
        private static int CommandTargetChecksum(CliOptions options, AtDevice device)
        {
            uint timeoutMs = unchecked((uint)options.ChecksumTimeout);
            uint index = unchecked((uint)options.ChecksumIndex);
            uint checksum = 0;
            uint status = 0;
            if (Bridge.powerwriter_at_bridge_target_read_checksum(
                    device.Handle, timeoutMs, index, out checksum, out status) == 0)
            {
                return Fail(device, "target checksum");
            }
            uint effectiveTimeout = timeoutMs != 0 ? timeoutMs : 3000u;
            Log(options, "info",
                $"Target checksum: 0x{checksum:X8} timeout={effectiveTimeout} ms index=0x{index:X}");
            Console.WriteLine(
                $"Target checksum complete: 0x{checksum:X8}, timeout={effectiveTimeout} ms, index={index}");
            return 0;
        }

        /// <summary>Validate target action options before opening the device.</summary>
        private static void PrepareTargetAction(string command, CliOptions options)
        {
            string label = command switch
            {
                "enter-test-mode" => "Enter test mode",
                "bus-recover" => "Bus recover",
                _ => "PowerOnReset",
            };
            if (!ReadI2cNumber(options, "timeout", 3000, out long timeout) ||
                !ReadI2cNumber(options, "index", 0, out long index))
            {
                throw new CliException("Invalid target action option value");
            }
            if (timeout < 0 || timeout > 120000)
            {
                throw new CliException($"{label} timeout must be 0..120000 ms");
            }
            if (index < 0 || index > 0xFFFFFFFFL)
            {
                throw new CliException($"{label} index must be 0..0xFFFFFFFF");
            }
            long mode = 0;
            long bus = 0;
            long sclPulses = 0;
            if (command == "enter-test-mode")
            {
                if (!ReadI2cNumber(options, "mode", 0, out mode))
                {
                    throw new CliException("Invalid target action option value");
                }
                if (mode < 0 || mode > 0xFFFFFFFFL)
                {
                    throw new CliException("Enter test mode mode must be 0..0xFFFFFFFF");
                }
            }
            else if (command == "bus-recover")
            {
                if (!ReadI2cNumber(options, "bus", 0, out bus) ||
                    !ReadI2cNumber(options, "scl-pulses", 9, out sclPulses))
                {
                    throw new CliException("Invalid target action option value");
                }
                if (bus < 0 || bus > 0xFFFFFFFFL)
                {
                    throw new CliException("Bus recover bus must be 0..0xFFFFFFFF");
                }
                if (sclPulses < 0 || sclPulses > 255)
                {
                    throw new CliException("Bus recover SCL pulses must be 0..255");
                }
            }
            options.ActionTimeout = timeout;
            options.ActionIndex = index;
            options.ActionMode = mode;
            options.ActionBus = bus;
            options.ActionSclPulses = sclPulses;
            options.ActionPrepared = true;
        }

        /// <summary>Execute a board-level PowerOnReset action.</summary>
        private static int CommandPowerOnReset(CliOptions options, AtDevice device)
        {
            uint timeoutMs = unchecked((uint)options.ActionTimeout);
            uint index = unchecked((uint)options.ActionIndex);
            uint status = 0;
            if (Bridge.powerwriter_at_bridge_target_power_on_reset(
                    device.Handle, timeoutMs, index, out status) == 0)
            {
                return Fail(device, "power on reset");
            }
            uint effectiveTimeout = timeoutMs != 0 ? timeoutMs : 3000u;
            Log(options, "info",
                $"PowerOnReset: timeout={effectiveTimeout} ms index=0x{index:X}");
            Console.WriteLine(
                $"PowerOnReset complete: timeout={effectiveTimeout} ms, index={index}");
            return 0;
        }

        /// <summary>Enter the target test mode through the board-level action.</summary>
        private static int CommandEnterTestMode(CliOptions options, AtDevice device)
        {
            uint timeoutMs = unchecked((uint)options.ActionTimeout);
            uint index = unchecked((uint)options.ActionIndex);
            uint mode = unchecked((uint)options.ActionMode);
            uint status = 0;
            if (Bridge.powerwriter_at_bridge_target_enter_test_mode(
                    device.Handle, timeoutMs, index, mode, out status) == 0)
            {
                return Fail(device, "enter test mode");
            }
            uint effectiveTimeout = timeoutMs != 0 ? timeoutMs : 3000u;
            Log(options, "info",
                $"Enter test mode: mode={mode} timeout={effectiveTimeout} ms index=0x{index:X}");
            Console.WriteLine(
                $"Enter test mode complete: mode={mode}, timeout={effectiveTimeout} ms, index={index}");
            return 0;
        }

        /// <summary>Recover the target bus through the board-level action.</summary>
        private static int CommandBusRecover(CliOptions options, AtDevice device)
        {
            uint timeoutMs = unchecked((uint)options.ActionTimeout);
            uint index = unchecked((uint)options.ActionIndex);
            uint bus = unchecked((uint)options.ActionBus);
            uint sclPulses = unchecked((uint)options.ActionSclPulses);
            uint status = 0;
            if (Bridge.powerwriter_at_bridge_bus_recover(
                    device.Handle, timeoutMs, index, bus, sclPulses, out status) == 0)
            {
                return Fail(device, "bus recover");
            }
            uint effectiveTimeout = timeoutMs != 0 ? timeoutMs : 3000u;
            uint effectivePulses = sclPulses != 0 ? sclPulses : 9u;
            Log(options, "info",
                $"Bus recover: bus={bus} scl-pulses={effectivePulses} timeout={effectiveTimeout} ms index=0x{index:X}");
            Console.WriteLine(
                $"Bus recover complete: bus={bus}, scl-pulses={effectivePulses}, timeout={effectiveTimeout} ms, index={index}");
            return 0;
        }

        /// <summary>Run factory SRAM or Flash firmware.</summary>
        private static int CommandFactory(CliOptions options, AtDevice device)
        {
            string which = Value(options, "which", "sram");
            uint timeout = 5000;
            TryGetInt(options, "timeout", ref timeout);
            int result = which == "sram"
                ? Bridge.powerwriter_at_bridge_factory_run_sram_fw(device.Handle, (int)timeout)
                : Bridge.powerwriter_at_bridge_factory_run_flash_fw(device.Handle, (int)timeout);
            if (result == 0)
            {
                return Fail(device, which == "sram" ? "run factory SRAM firmware" : "run factory Flash firmware");
            }
            Log(options, "info", which == "sram" ? "Ran factory SRAM firmware"
                                                 : "Ran factory Flash firmware");
            Console.WriteLine($"Factory {which.ToUpperInvariant()} firmware command executed");
            return 0;
        }

        private static bool IsCppCommand(string token) => token is
            "-info" or "-cfg" or "-setcfg" or "-setbaud" or "-connect" or "-status" or "-cid"
            or "-read" or "-erase" or "-write" or "-i2c-write" or "-i2c-read"
            or "-target-checksum" or "-read-ob" or "-write-vob" or "-write-uob"
            or "-reset" or "-prj-info" or "-prj-ld" or "-prj-sw" or "-prj-dis" or "-start"
            or "-barcode-start" or "-offline-status" or "-factory-sram-fw" or "-factory-flash-fw"
            or "-bcst" or "-sleep" or "-scan";

        private static int RunCpp(CliOptions options)
        {
            string flag = options.Command;
            var adjusted = new CliOptions
            {
                Port = options.Port,
                Baudrate = options.Baudrate,
                Encrypt = options.Encrypt,
                EncryptKey = options.EncryptKey,
                EncryptIv = options.EncryptIv,
                AssumeYes = true,
                Values = new Dictionary<string, string>(options.Values),
                Positional = new List<string>(options.Positional),
            };
            void Take(string from, string to)
            {
                if (adjusted.Values.TryGetValue(from, out string? value))
                {
                    adjusted.Values[to] = value;
                    adjusted.Values.Remove(from);
                }
            }
            Take("addr", "address");
            Take("s", "size");
            Take("t", "timeout");
            Take("f", "file");
            Take("pwd", "password");
            Take("b", "baudrate");
            Take("kf", "keep-frame");
            Take("wtrsp", "wait-rsp");

            uint CppInt(string key, uint fallback, string? display = null)
            {
                if (!adjusted.Values.TryGetValue(key, out string? text) || text.Length == 0)
                {
                    return fallback;
                }
                if (!PythonInteger(text, 0, true, out long value))
                {
                    throw new CliException(
                        $"Parameter -{display ?? key} is not a valid number: {text}");
                }
                return unchecked((uint)value);
            }

            long CppInt64(string key, long fallback, string? display = null)
            {
                if (!adjusted.Values.TryGetValue(key, out string? text) || text.Length == 0)
                {
                    return fallback;
                }
                if (!PythonInteger(text, 0, true, out long value))
                {
                    throw new CliException(
                        $"Parameter -{display ?? key} is not a valid number: {text}");
                }
                return value;
            }

            CliOptions For(string command)
            {
                var copy = new CliOptions
                {
                    Port = adjusted.Port,
                    Baudrate = adjusted.Baudrate,
                    Encrypt = adjusted.Encrypt,
                    EncryptKey = adjusted.EncryptKey,
                    EncryptIv = adjusted.EncryptIv,
                    AssumeYes = true,
                    Command = command,
                    Values = adjusted.Values,
                    Positional = adjusted.Positional,
                };
                return copy;
            }

            if (flag is "-h" or "-help" or "help")
            {
                Console.Write(HelpTexts.CppHelp);
                return 0;
            }
            if (!IsCppCommand(flag))
            {
                throw new CliException("Unknown command: " + flag);
            }
            switch (flag)
            {
                case "-info":
                    adjusted.Values.Remove("config");
                    return Dispatch(For("info"));
                case "-cfg": return Dispatch(For("config-get"));
                case "-setcfg": return Dispatch(For("setcfg"));
                case "-setbaud":
                    adjusted.Values["baudrate"] = CppInt("baudrate", 9600, "b")
                        .ToString(CultureInfo.InvariantCulture);
                    adjusted.Positional = new List<string> { adjusted.Values["baudrate"] };
                    return Dispatch(For("set-baud"));
                case "-connect": return Dispatch(For("connect"));
                case "-status": return Dispatch(For("status"));
                case "-cid": return Dispatch(For("id"));
                case "-read":
                {
                    long addressValue = CppInt64("address", 0, "addr");
                    long sizeValue = CppInt64("size", 0, "s");
                    if (sizeValue <= 0)
                    {
                        throw new CliException("Read length must be greater than 0");
                    }
                    adjusted.Positional = new List<string>
                    {
                        addressValue.ToString(CultureInfo.InvariantCulture),
                        sizeValue.ToString(CultureInfo.InvariantCulture),
                    };
                    return Dispatch(For("read"));
                }
                case "-erase":
                    adjusted.Values["timeout"] = CppInt("timeout", 10000, "t")
                        .ToString(CultureInfo.InvariantCulture);
                    if (adjusted.Values.ContainsKey("address") || adjusted.Values.ContainsKey("size"))
                    {
                        adjusted.Positional = new List<string>
                        {
                            CppInt("address", 0, "addr").ToString(CultureInfo.InvariantCulture),
                            CppInt("size", 0, "s").ToString(CultureInfo.InvariantCulture),
                        };
                        return Dispatch(For("erase-sector"));
                    }
                    return Dispatch(For("erase"));
                case "-write":
                {
                    string file = Value(adjusted, "file");
                    if (file.Length == 0)
                    {
                        throw new CliException("-write requires -f file");
                    }
                    adjusted.Positional = new List<string>
                    {
                        CppInt("address", 0, "addr").ToString(CultureInfo.InvariantCulture),
                        file,
                    };
                    return Dispatch(For("write"));
                }
                case "-i2c-write":
                {
                    if (!adjusted.Values.TryGetValue("slave", out string? slaveText) ||
                        slaveText.Length == 0)
                    {
                        throw new CliException("-i2c-write requires -slave ADDRESS");
                    }
                    if (adjusted.Values.ContainsKey("data") &&
                        adjusted.Values.ContainsKey("file"))
                    {
                        throw new CliException(
                            "-i2c-write accepts either -data or -f, not both");
                    }
                    long? length = null;
                    if (adjusted.Values.TryGetValue("len", out string? lengthText) &&
                        lengthText.Length > 0)
                    {
                        length = CppInt64("len", 0, "len");
                    }
                    long slave = CppInt64("slave", 0, "slave");
                    long accessAddress = CppInt64("access-address", 0, "access-address");
                    long accessAddressLength = CppInt64("access-address-length", 1, "access-address-length");
                    long clock = CppInt64("clock", 100, "clock");
                    long timeout = CppInt64("timeout", 1000, "t");
                    long index = CppInt64("index", 0, "index");
                    bool tenBit = adjusted.Values.ContainsKey("tenbit");
                    bool dataPresent = adjusted.Values.ContainsKey("data");
                    bool filePresent = adjusted.Values.TryGetValue("file", out string? fileValue);
                    adjusted.Values["slave"] =
                        slave.ToString(CultureInfo.InvariantCulture);
                    adjusted.Values["access-address"] =
                        accessAddress.ToString(CultureInfo.InvariantCulture);
                    adjusted.Values["access-address-length"] =
                        accessAddressLength.ToString(CultureInfo.InvariantCulture);
                    adjusted.Values["clock"] =
                        clock.ToString(CultureInfo.InvariantCulture);
                    adjusted.Values["timeout"] =
                        timeout.ToString(CultureInfo.InvariantCulture);
                    adjusted.Values["index"] =
                        index.ToString(CultureInfo.InvariantCulture);
                    if (tenBit)
                    {
                        adjusted.Values["ten-bit"] = "true";
                    }
                    else
                    {
                        adjusted.Values.Remove("ten-bit");
                    }
                    if (length.HasValue)
                    {
                        adjusted.Values["length"] =
                            length.Value.ToString(CultureInfo.InvariantCulture);
                    }
                    else
                    {
                        adjusted.Values.Remove("length");
                    }
                    if (filePresent)
                    {
                        adjusted.Values["data-file"] = fileValue ?? "";
                    }
                    else
                    {
                        adjusted.Values.Remove("data-file");
                    }
                    if (!dataPresent)
                    {
                        adjusted.Values.Remove("data");
                    }
                    return Dispatch(For("i2c-write"));
                }
                case "-i2c-read":
                {
                    if (!adjusted.Values.TryGetValue("slave", out string? slaveText) ||
                        slaveText.Length == 0)
                    {
                        throw new CliException("-i2c-read requires -slave ADDRESS");
                    }
                    if (!adjusted.Values.TryGetValue("size", out string? sizeText) ||
                        sizeText.Length == 0)
                    {
                        throw new CliException("-i2c-read requires -s LENGTH");
                    }
                    long slave = CppInt64("slave", 0, "slave");
                    long accessAddress = CppInt64("access-address", 0, "access-address");
                    long accessAddressLength = CppInt64("access-address-length", 1, "access-address-length");
                    long length = CppInt64("size", 0, "s");
                    long clock = CppInt64("clock", 100, "clock");
                    long timeout = CppInt64("timeout", 1000, "t");
                    long index = CppInt64("index", 0, "index");
                    bool tenBit = adjusted.Values.ContainsKey("tenbit");
                    bool noRepeatedStart = adjusted.Values.ContainsKey("no-rs");
                    bool hasOutput = adjusted.Values.TryGetValue("o", out string? output);
                    adjusted.Values["slave"] =
                        slave.ToString(CultureInfo.InvariantCulture);
                    adjusted.Values["access-address"] =
                        accessAddress.ToString(CultureInfo.InvariantCulture);
                    adjusted.Values["access-address-length"] =
                        accessAddressLength.ToString(CultureInfo.InvariantCulture);
                    adjusted.Values["length"] =
                        length.ToString(CultureInfo.InvariantCulture);
                    adjusted.Values["clock"] =
                        clock.ToString(CultureInfo.InvariantCulture);
                    adjusted.Values["timeout"] =
                        timeout.ToString(CultureInfo.InvariantCulture);
                    adjusted.Values["index"] =
                        index.ToString(CultureInfo.InvariantCulture);
                    if (tenBit)
                    {
                        adjusted.Values["ten-bit"] = "true";
                    }
                    else
                    {
                        adjusted.Values.Remove("ten-bit");
                    }
                    if (noRepeatedStart)
                    {
                        adjusted.Values["no-repeated-start"] = "true";
                    }
                    else
                    {
                        adjusted.Values.Remove("no-repeated-start");
                    }
                    if (hasOutput)
                    {
                        adjusted.Values["output"] = output ?? "";
                    }
                    else
                    {
                        adjusted.Values.Remove("output");
                    }
                    return Dispatch(For("i2c-read"));
                }
                case "-target-checksum":
                {
                    long timeout = CppInt64("timeout", 3000, "t");
                    long index = CppInt64("index", 0, "index");
                    adjusted.Values["timeout"] =
                        timeout.ToString(CultureInfo.InvariantCulture);
                    adjusted.Values["index"] =
                        index.ToString(CultureInfo.InvariantCulture);
                    return Dispatch(For("target-checksum"));
                }
                case "-read-ob": return Dispatch(For("ob-read"));
                case "-write-vob":
                    adjusted.Values["timeout"] = CppInt("timeout", 5000, "t")
                        .ToString(CultureInfo.InvariantCulture);
                    return Dispatch(For("ob-write-vendor"));
                case "-write-uob":
                    adjusted.Values["timeout"] = CppInt("timeout", 5000, "t")
                        .ToString(CultureInfo.InvariantCulture);
                    return Dispatch(For("ob-write-user"));
                case "-reset":
                    adjusted.Values["type"] = Value(adjusted, "type", "3");
                    return Dispatch(For("reset"));
                case "-prj-info": return Dispatch(For("project-info"));
                case "-prj-ld":
                {
                    string file = Value(adjusted, "file");
                    if (file.Length == 0)
                    {
                        throw new CliException("-prj-ld requires -f project file");
                    }
                    adjusted.Positional = new List<string> { file };
                    return Dispatch(For("project-load"));
                }
                case "-prj-sw":
                {
                    string file = Value(adjusted, "file");
                    if (file.Length == 0)
                    {
                        throw new CliException("-prj-sw requires -f project file");
                    }
                    adjusted.Positional = new List<string> { Basename(file) };
                    adjusted.Values["reload"] = CppInt("mode", 0) == 1 ? "true" : "false";
                    return Dispatch(For("project-switch"));
                }
                case "-prj-dis": return Dispatch(For("project-disable"));
                case "-start": return Dispatch(For("offline-start"));
                case "-barcode-start":
                {
                    if (adjusted.Values.ContainsKey("type"))
                    {
                        throw new CliException("-barcode-start uses -barcode-type; -type is the reset type");
                    }
                    string code = Value(adjusted, "code");
                    string image = Value(adjusted, "image");
                    if (code.Length > 0 && image.Length > 0)
                    {
                        throw new CliException("-barcode-start accepts either -code or -image, not both");
                    }
                    if (code.Length == 0 && image.Length == 0)
                    {
                        throw new CliException("-barcode-start requires -code CODE or -image FILE");
                    }
                    if (!adjusted.Values.ContainsKey("address"))
                    {
                        throw new CliException("-barcode-start requires -addr ADDRESS (for example 0x08001000; verify the target memory map)");
                    }
                    uint valueType;
                    uint programType;
                    string typeText = Value(adjusted, "barcode-type", "string-little");
                    string programText = Value(adjusted, "program", "with-offline");
                    if (!BarcodeTypeValue(typeText, out valueType, out string typeError))
                    {
                        throw new CliException(typeError);
                    }
                    if (!BarcodeProgramValue(programText, out programType,
                                             out string programError))
                    {
                        throw new CliException(programError);
                    }
                    uint address = CppInt("address", 0, "addr");
                    uint alignTo = CppInt("align-to", 4, "align-to");
                    uint padding = CppInt("padding", 0xFF, "padding");
                    adjusted.Values["type"] = valueType.ToString(CultureInfo.InvariantCulture);
                    adjusted.Values["program"] = programType.ToString(CultureInfo.InvariantCulture);
                    adjusted.Values["code"] = code;
                    adjusted.Values["address"] = address.ToString(CultureInfo.InvariantCulture);
                    adjusted.Values["align-to"] = alignTo.ToString(CultureInfo.InvariantCulture);
                    adjusted.Values["padding"] = padding.ToString(CultureInfo.InvariantCulture);
                    if (image.Length > 0)
                    {
                        adjusted.Values["image"] = "true";
                    }
                    return Dispatch(For("offline-start-with-barcode"));
                }
                case "-offline-status": return Dispatch(For("offline-status"));
                case "-factory-sram-fw":
                case "-factory-flash-fw":
                    adjusted.Values["which"] = flag == "-factory-sram-fw" ? "sram" : "flash";
                    adjusted.Values["timeout"] = CppInt("timeout", 5000, "t")
                        .ToString(CultureInfo.InvariantCulture);
                    return Dispatch(For(flag == "-factory-sram-fw" ? "factory-sram"
                                                                  : "factory-flash"));
                case "-bcst":
                {
                    bool isHex = false;
                    string data;
                    string file = Value(adjusted, "file");
                    if (file.Length > 0)
                    {
                        byte[] raw = ReadAllBytes(file);
                        if (file.EndsWith(".bin", StringComparison.OrdinalIgnoreCase))
                        {
                            isHex = true;
                            data = Convert.ToHexString(raw).ToLowerInvariant();
                        }
                        else
                        {
                            data = Encoding.UTF8.GetString(raw);
                        }
                    }
                    else
                    {
                        data = Value(adjusted, "data");
                    }
                    string direction = Value(adjusted, "dir", "usbtouart");
                    direction = direction switch
                    {
                        "usbtouart" => "cdc2uart",
                        "uarttousb" => "uart2cdc",
                        _ => direction,
                    };
                    adjusted.Positional = new List<string> { data };
                    adjusted.Values["dir"] = direction;
                    adjusted.Values["hex"] = isHex ? "true" : "false";
                    adjusted.Values["timeout"] = CppInt("timeout", 5000, "t")
                        .ToString(CultureInfo.InvariantCulture);
                    return Dispatch(For("broadcast"));
                }
                case "-sleep":
                {
                    long milliseconds = CppInt64("timeout", 1000, "t");
                    if (milliseconds < 0)
                    {
                        throw new CliException(
                            "Parameter -t is not a valid number: " + Value(adjusted, "timeout"));
                    }
                    while (milliseconds > int.MaxValue)
                    {
                        Thread.Sleep(int.MaxValue);
                        milliseconds -= int.MaxValue;
                    }
                    Thread.Sleep((int)milliseconds);
                    return 0;
                }
                case "-scan":
                    adjusted.Values["powerwriter"] = "true";
                    return CommandList(adjusted);
                default:
                    throw new CliException("Unknown command: " + flag);
            }
        }
    }
}
