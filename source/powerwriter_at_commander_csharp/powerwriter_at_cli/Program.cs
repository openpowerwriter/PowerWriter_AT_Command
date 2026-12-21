/// <summary>
/// CLI entry point and argument parsing.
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
    internal sealed class CliOptions
    {
        public string Port = "";
        public int Baudrate = 9600;
        public bool Encrypt;
        public string EncryptKey = "";
        public string EncryptIv = "";
        public bool Debug;
        public bool Quiet;
        public bool AssumeYes;
        public bool CppStyle;
        public string Command = "";
        public Dictionary<string, string> Values = new();
        public List<string> Positional = new();
        public bool I2cPrepared;
        public long I2cSlave;
        public long I2cAccessAddress;
        public long I2cAccessAddressLength = 1;
        public long I2cClock;
        public long I2cTimeout;
        public long I2cIndex;
        public long I2cLength;
        public bool I2cTenBit;
        public bool I2cNoRepeatedStart;
        public byte[] I2cWriteData = Array.Empty<byte>();
        public bool ChecksumPrepared;
        public long ChecksumTimeout = 3000;
        public long ChecksumIndex;
        public bool ActionPrepared;
        public long ActionTimeout = 3000;
        public long ActionIndex;
        public long ActionMode;
        public long ActionBus;
        public long ActionSclPulses;
    }

    internal sealed class AtDevice : IDisposable
    {
        private IntPtr _handle;
        private Transport? _transport;
        private Bridge.WriteCallback? _writeCallback;
        private Bridge.EventCallback? _eventCallback;

        public string Port = "";
        public int Baudrate = 9600;
        public bool Encrypt;
        public bool Debug;
        public bool Quiet;

        public IntPtr Handle => _handle;

        public void Open(CliOptions options)
        {
            byte[]? key = null;
            byte[]? iv = null;
            if (options.EncryptKey.Length > 0 || options.EncryptIv.Length > 0)
            {
                if (!options.Encrypt)
                {
                    throw new CliException("AES key/IV require encrypted communication to be enabled");
                }
                if (options.EncryptKey.Length == 0 || options.EncryptIv.Length == 0)
                {
                    throw new CliException("AES key and IV must be provided together");
                }
                key = ParseAesMaterial(options.EncryptKey, "AES key");
                iv = ParseAesMaterial(options.EncryptIv, "AES IV");
            }

            string port = options.Port;
            if (port.Length == 0)
            {
                var ports = TransportFactory.ListPorts();
                var matched = ports.Where(item => item.IsPowerWriter).ToList();
                if (matched.Count == 1)
                {
                    port = matched[0].Device;
                }
                else if (matched.Count == 0 && ports.Count == 1)
                {
                    port = ports[0].Device;
                }
                else
                {
                    throw new CliException(matched.Count > 1
                        ? "Multiple PowerWriter devices found; specify one with --port"
                        : "No serial port available; connect a device and specify one with --port");
                }
            }

            _writeCallback = OnWrite;
            _eventCallback = OnEvent;
            _handle = Bridge.powerwriter_at_bridge_create(options.Encrypt ? 1 : 0, _writeCallback, _eventCallback,
                                         IntPtr.Zero);
            if (_handle == IntPtr.Zero)
            {
                throw new CliException("Initial PowerWriter AT commander failed");
            }
            if (key != null && iv != null)
            {
                Bridge.powerwriter_at_bridge_set_encrypt_key_iv(_handle, key, iv);
            }

            try
            {
                _transport = TransportFactory.Open(port, options.Baudrate, OnBytes);
            }
            catch (Exception exception)
            {
                Bridge.powerwriter_at_bridge_destroy(_handle);
                _handle = IntPtr.Zero;
                throw new CliException($"Failed to connect to {port}: {exception.Message}");
            }
            Port = port;
            Baudrate = options.Baudrate;
            Encrypt = options.Encrypt;
            Debug = options.Debug;
            Quiet = options.Quiet;
        }

        private int OnWrite(IntPtr user, IntPtr frame, uint size, int timeoutMs)
        {
            var buffer = new byte[size];
            Marshal.Copy(frame, buffer, 0, (int)size);
            if (Debug && buffer.Length >= 12)
            {
                int command = BitConverter.ToInt32(buffer, 8);
                Console.Error.WriteLine(
                    $"[Debug] TX AT frame {size} bytes (cmd=0x{(uint)command:X8})");
            }
            var transport = _transport;
            return transport != null && transport.Write(buffer, (int)size) ? 1 : 0;
        }

        private void OnEvent(IntPtr user, int eventId)
        {
            if (!Debug)
            {
                return;
            }
            string message = eventId switch
            {
                2 => "communication error",
                1 => "command received",
                _ => eventId.ToString(CultureInfo.InvariantCulture),
            };
            Console.Error.WriteLine("[Debug] AT event: " + message);
        }

        private void OnBytes(byte[] data)
        {
            if (_handle != IntPtr.Zero)
            {
                Bridge.powerwriter_at_bridge_feed(_handle, data, (uint)data.Length);
            }
        }

        public int LastError => _handle == IntPtr.Zero ? 0 : (int)Bridge.powerwriter_at_bridge_last_error(_handle);

        public bool SetBaudrate(int baudrate)
        {
            if (Bridge.powerwriter_at_bridge_set_baudrate(_handle, (uint)baudrate) == 0)
            {
                return false;
            }
            _transport?.SetBaudrate(baudrate);
            Baudrate = baudrate;
            return true;
        }

        public void Dispose()
        {
            _transport?.Close();
            _transport?.Dispose();
            _transport = null;
            if (_handle != IntPtr.Zero)
            {
                Bridge.powerwriter_at_bridge_destroy(_handle);
                _handle = IntPtr.Zero;
            }
            GC.KeepAlive(_writeCallback);
            GC.KeepAlive(_eventCallback);
        }

        private static byte[] ParseAesMaterial(string text, string label)
        {
            var cleaned = new StringBuilder();
            for (int index = 0; index < text.Length;)
            {
                if (index + 1 < text.Length && text[index] == '0' &&
                    (text[index + 1] == 'x' || text[index + 1] == 'X'))
                {
                    index += 2;
                    continue;
                }
                char value = text[index];
                if (value == ' ' || value == ':' || value == ',' || value == '-' ||
                    char.IsWhiteSpace(value))
                {
                    index++;
                    continue;
                }
                if (!Uri.IsHexDigit(value))
                {
                    throw new CliException($"{label} must contain exactly 32 hexadecimal digits (16 bytes)");
                }
                cleaned.Append(value);
                index++;
            }
            if (cleaned.Length != 32)
            {
                throw new CliException($"{label} must contain exactly 32 hexadecimal digits (16 bytes)");
            }
            var result = new byte[16];
            for (int index = 0; index < 16; index++)
            {
                result[index] = Convert.ToByte(cleaned.ToString(index * 2, 2), 16);
            }
            return result;
        }
    }

    internal sealed class CliException : Exception
    {
        public CliException(string message) : base(message)
        {
        }
    }

    internal static unsafe partial class Program
    {
        private const int PackageSize = 256;

        private enum ArgKind
        {
            Flag,
            Text,
            IntegerBase10,
            IntegerAuto,
            BarcodeType,
            BarcodeProgram,
        }

        private sealed record OptionSpec(
            string Name,
            string? ShortName,
            string? AliasName,
            string? Destination,
            ArgKind Kind,
            string[]? Choices = null,
            bool Required = false);

        private sealed record PositionalSpec(string Name, ArgKind Kind);

        private sealed record CommandSpec(
            string Name,
            OptionSpec[] Options,
            PositionalSpec[] Positionals,
            bool BarcodeSource = false,
            bool I2cDataSource = false);

        private static readonly string[] EraseChoices = { "chip", "none", "sector" };
        private static readonly string[] VextChoices = { "1.8", "3.3", "5.0", "external" };
        private static readonly string[] ClockChoices = { "1", "10", "2", "20", "5" };
        private static readonly string[] BooleanChoices = { "0", "1", "off", "on" };
        private static readonly string[] ObUpdateChoices = { "0", "1", "2", "3" };
        private static readonly string[] ResetPinChoices = { "0", "1", "2", "3", "4", "5", "6", "7" };
        private static readonly string[] EncodingChoices = { "auto", "gbk", "utf-8" };
        private static readonly string[] DirectionChoices = { "cdc2uart", "uart2cdc" };

        private static readonly OptionSpec[] CommonOptions =
        {
            new("port", null, null, null, ArgKind.Text),
            new("baud", null, null, null, ArgKind.IntegerBase10),
            new("encrypt", null, null, null, ArgKind.Flag),
            new("encrypt-key", null, null, null, ArgKind.Text),
            new("encrypt-iv", null, null, null, ArgKind.Text),
            new("debug", null, null, null, ArgKind.Flag),
            new("quiet", null, null, null, ArgKind.Flag),
        };

        /// <summary>Implicit argparse help option, participating in prefix matching.</summary>
        private static readonly OptionSpec HelpOption =
            new("help", "-h", null, null, ArgKind.Flag);

        private static readonly OptionSpec[] YesOptions =
        {
            new("yes", "-y", null, null, ArgKind.Flag),
        };

        private static readonly CommandSpec[] CommandSpecs =
        {
            new("list", new[] { new OptionSpec("powerwriter", null, null, "powerwriter", ArgKind.Flag) }, Array.Empty<PositionalSpec>()),
            new("doctor", Array.Empty<OptionSpec>(), Array.Empty<PositionalSpec>()),
            new("about", Array.Empty<OptionSpec>(), Array.Empty<PositionalSpec>()),
            new("guide", Array.Empty<OptionSpec>(), Array.Empty<PositionalSpec>()),
            new("info", new[] { new OptionSpec("config", null, null, null, ArgKind.Flag) }, Array.Empty<PositionalSpec>()),
            new("config-get", Array.Empty<OptionSpec>(), Array.Empty<PositionalSpec>()),
            new("config-set", new[]
            {
                new OptionSpec("erase-type", null, null, null, ArgKind.Text, EraseChoices),
                new OptionSpec("vext", null, null, null, ArgKind.Text, VextChoices),
                new OptionSpec("clock", null, null, null, ArgKind.Text, ClockChoices),
                new OptionSpec("buzzer", null, null, null, ArgKind.Text, BooleanChoices),
                new OptionSpec("ob-update", null, null, null, ArgKind.IntegerBase10, ObUpdateChoices),
                new OptionSpec("auto", null, null, null, ArgKind.Text, BooleanChoices),
                new OptionSpec("in-debounce", null, null, null, ArgKind.IntegerBase10),
                new OptionSpec("out-debounce", null, null, null, ArgKind.IntegerBase10),
                new OptionSpec("disable-power-ap", null, null, null, ArgKind.Text, BooleanChoices),
                new OptionSpec("run-ap", null, null, null, ArgKind.Text, BooleanChoices),
                new OptionSpec("power-on-debounce", null, null, null, ArgKind.IntegerBase10),
                new OptionSpec("power-off-debounce", null, null, null, ArgKind.IntegerBase10),
                new OptionSpec("reset-pin", null, null, null, ArgKind.IntegerBase10, ResetPinChoices),
            }, Array.Empty<PositionalSpec>()),
            new("set-baud", Array.Empty<OptionSpec>(), new[] { new PositionalSpec("baudrate", ArgKind.IntegerBase10) }),
            new("connect", Array.Empty<OptionSpec>(), Array.Empty<PositionalSpec>()),
            new("status", Array.Empty<OptionSpec>(), Array.Empty<PositionalSpec>()),
            new("id", Array.Empty<OptionSpec>(), Array.Empty<PositionalSpec>()),
            new("read", new[] { new OptionSpec("output", "-o", null, null, ArgKind.Text) }, new[]
            {
                new PositionalSpec("address", ArgKind.IntegerAuto),
                new PositionalSpec("size", ArgKind.IntegerAuto),
            }),
            new("write", new[]
            {
                new OptionSpec("verify", null, null, null, ArgKind.Flag),
                new OptionSpec("no-prepare", null, null, null, ArgKind.Flag),
                new OptionSpec("yes", "-y", null, null, ArgKind.Flag),
            }, new[]
            {
                new PositionalSpec("address", ArgKind.IntegerAuto),
                new PositionalSpec("file", ArgKind.Text),
            }),
            new("i2c-write", new[]
            {
                new OptionSpec("slave", null, null, null, ArgKind.IntegerAuto, null, true),
                new OptionSpec("access-address", null, "register", null, ArgKind.IntegerAuto),
                new OptionSpec("access-address-length", null, "register-length", null, ArgKind.IntegerAuto),
                new OptionSpec("ten-bit", null, null, null, ArgKind.Flag),
                new OptionSpec("data", null, null, null, ArgKind.Text),
                new OptionSpec("data-file", "-f", null, null, ArgKind.Text),
                new OptionSpec("length", null, null, null, ArgKind.IntegerAuto),
                new OptionSpec("clock", null, null, null, ArgKind.IntegerAuto),
                new OptionSpec("timeout", null, null, null, ArgKind.IntegerAuto),
                new OptionSpec("index", null, null, null, ArgKind.IntegerAuto),
            }, Array.Empty<PositionalSpec>(), false, true),
            new("i2c-read", new[]
            {
                new OptionSpec("slave", null, null, null, ArgKind.IntegerAuto, null, true),
                new OptionSpec("access-address", null, "register", null, ArgKind.IntegerAuto),
                new OptionSpec("access-address-length", null, "register-length", null, ArgKind.IntegerAuto),
                new OptionSpec("ten-bit", null, null, null, ArgKind.Flag),
                new OptionSpec("length", null, null, null, ArgKind.IntegerAuto, null, true),
                new OptionSpec("no-repeated-start", null, null, null, ArgKind.Flag),
                new OptionSpec("clock", null, null, null, ArgKind.IntegerAuto),
                new OptionSpec("timeout", null, null, null, ArgKind.IntegerAuto),
                new OptionSpec("index", null, null, null, ArgKind.IntegerAuto),
                new OptionSpec("output", "-o", null, null, ArgKind.Text),
            }, Array.Empty<PositionalSpec>()),
            new("target-checksum", new[]
            {
                new OptionSpec("timeout", null, null, null, ArgKind.IntegerAuto),
                new OptionSpec("index", null, null, null, ArgKind.IntegerAuto),
            }, Array.Empty<PositionalSpec>()),
            new("power-on-reset", new[]
            {
                new OptionSpec("timeout", null, null, null, ArgKind.IntegerAuto),
                new OptionSpec("index", null, null, null, ArgKind.IntegerAuto),
            }, Array.Empty<PositionalSpec>()),
            new("enter-test-mode", new[]
            {
                new OptionSpec("timeout", null, null, null, ArgKind.IntegerAuto),
                new OptionSpec("index", null, null, null, ArgKind.IntegerAuto),
                new OptionSpec("mode", null, null, null, ArgKind.IntegerAuto),
            }, Array.Empty<PositionalSpec>()),
            new("bus-recover", new[]
            {
                new OptionSpec("timeout", null, null, null, ArgKind.IntegerAuto),
                new OptionSpec("index", null, null, null, ArgKind.IntegerAuto),
                new OptionSpec("bus", null, null, null, ArgKind.IntegerAuto),
                new OptionSpec("scl-pulses", null, null, null, ArgKind.IntegerAuto),
            }, Array.Empty<PositionalSpec>()),
            new("write-prepare", Array.Empty<OptionSpec>(), new[] { new PositionalSpec("total", ArgKind.IntegerAuto) }),
            new("erase", new[]
            {
                new OptionSpec("timeout", null, null, null, ArgKind.IntegerBase10),
                new OptionSpec("yes", "-y", null, null, ArgKind.Flag),
            }, Array.Empty<PositionalSpec>()),
            new("erase-sector", new[]
            {
                new OptionSpec("timeout", null, null, null, ArgKind.IntegerBase10),
                new OptionSpec("yes", "-y", null, null, ArgKind.Flag),
            }, new[]
            {
                new PositionalSpec("address", ArgKind.IntegerAuto),
                new PositionalSpec("size", ArgKind.IntegerAuto),
            }),
            new("ob-read", new[] { new OptionSpec("output", "-o", null, null, ArgKind.Text) }, Array.Empty<PositionalSpec>()),
            new("ob-write-vendor", new[]
            {
                new OptionSpec("timeout", null, null, null, ArgKind.IntegerBase10),
                new OptionSpec("yes", "-y", null, null, ArgKind.Flag),
            }, Array.Empty<PositionalSpec>()),
            new("ob-write-user", new[]
            {
                new OptionSpec("timeout", null, null, null, ArgKind.IntegerBase10),
                new OptionSpec("yes", "-y", null, null, ArgKind.Flag),
            }, Array.Empty<PositionalSpec>()),
            new("reset", new[] { new OptionSpec("type", null, null, null, ArgKind.Text) }, Array.Empty<PositionalSpec>()),
            new("project-info", Array.Empty<OptionSpec>(), Array.Empty<PositionalSpec>()),
            new("project-load", new[]
            {
                new OptionSpec("name", null, null, null, ArgKind.Text),
                new OptionSpec("password", null, null, null, ArgKind.Text),
                new OptionSpec("name-encoding", null, null, null, ArgKind.Text, EncodingChoices),
                new OptionSpec("yes", "-y", null, null, ArgKind.Flag),
            }, new[] { new PositionalSpec("file", ArgKind.Text) }),
            new("project-disable", YesOptions, Array.Empty<PositionalSpec>()),
            new("offline-start", YesOptions, Array.Empty<PositionalSpec>()),
            new("offline-start-with-barcode", new[]
            {
                new OptionSpec("code", null, null, null, ArgKind.Text),
                new OptionSpec("image", null, null, null, ArgKind.Text),
                new OptionSpec("type", null, null, "type", ArgKind.BarcodeType),
                new OptionSpec("program", null, null, null, ArgKind.BarcodeProgram),
                new OptionSpec("address", null, null, null, ArgKind.IntegerAuto, null, true),
                new OptionSpec("align", null, null, null, ArgKind.Flag),
                new OptionSpec("align-to", null, null, null, ArgKind.IntegerBase10),
                new OptionSpec("padding", null, null, null, ArgKind.IntegerAuto),
                new OptionSpec("yes", "-y", null, null, ArgKind.Flag),
            }, Array.Empty<PositionalSpec>(), true),
            new("offline-status", Array.Empty<OptionSpec>(), Array.Empty<PositionalSpec>()),
            new("project-switch", new[]
            {
                new OptionSpec("password", null, null, null, ArgKind.Text),
                new OptionSpec("reload", null, null, null, ArgKind.Flag),
                new OptionSpec("name-encoding", null, null, null, ArgKind.Text, EncodingChoices),
            }, new[] { new PositionalSpec("name", ArgKind.Text) }),
            new("broadcast", new[]
            {
                new OptionSpec("hex", null, null, null, ArgKind.Flag),
                new OptionSpec("dir", null, null, null, ArgKind.Text, DirectionChoices),
                new OptionSpec("keep-frame", null, null, null, ArgKind.Flag),
                new OptionSpec("wait-rsp", null, null, null, ArgKind.Flag),
                new OptionSpec("timeout", null, null, null, ArgKind.IntegerBase10),
            }, new[] { new PositionalSpec("data", ArgKind.Text) }),
            new("factory-sram", new[] { new OptionSpec("timeout", null, null, null, ArgKind.IntegerBase10) }, Array.Empty<PositionalSpec>()),
            new("factory-flash", new[] { new OptionSpec("timeout", null, null, null, ArgKind.IntegerBase10) }, Array.Empty<PositionalSpec>()),
            new("benchmark", new[]
            {
                new OptionSpec("destructive", null, null, null, ArgKind.Flag),
                new OptionSpec("yes", "-y", null, null, ArgKind.Flag),
                new OptionSpec("project", null, null, null, ArgKind.Text),
                new OptionSpec("project-name", null, null, null, ArgKind.Text),
            }, Array.Empty<PositionalSpec>()),
        };

        private static readonly string[] CommandChoices =
        {
            "list", "doctor", "about", "guide", "info", "config-get", "config-set",
            "set-baud", "connect", "status", "id", "read", "write", "i2c-write",
            "i2c-read", "target-checksum", "power-on-reset", "enter-test-mode",
            "bus-recover", "write-prepare", "erase", "erase-sector", "ob-read",
            "ob-write-vendor", "ob-write-user", "reset", "project-info",
            "project-load", "project-disable", "offline-start",
            "offline-start-with-barcode", "barcode-start", "offline-status",
            "project-switch", "broadcast", "factory-sram", "factory-flash", "benchmark",
            "extension",
        };

        private static readonly string[] ExtensionCommands =
        {
            "i2c-write", "i2c-read", "target-checksum", "power-on-reset",
            "enter-test-mode", "bus-recover",
            "offline-start-with-barcode", "barcode-start",
        };

        /// <summary>Translate embedded newlines to the platform convention.</summary>
        private sealed class PowerWriterTextWriter : TextWriter
        {
            private readonly TextWriter inner;

            public PowerWriterTextWriter(TextWriter inner)
            {
                this.inner = inner;
            }

            public override Encoding Encoding => inner.Encoding;

            public override string NewLine
            {
                get => inner.NewLine;
                set => inner.NewLine = value;
            }

            public override void Write(char value)
            {
                if (value == '\n')
                {
                    inner.Write(NewLine);
                }
                else
                {
                    inner.Write(value);
                }
            }

            public override void Write(string? value)
            {
                if (value == null)
                {
                    return;
                }
                inner.Write(value.Replace("\r\n", "\n").Replace("\n", NewLine));
            }

            public override void WriteLine(string? value)
            {
                Write(value);
                Write(NewLine);
            }

            public override void WriteLine()
            {
                Write(NewLine);
            }

            public override void Flush()
            {
                inner.Flush();
            }
        }

        private static int Main(string[] args)
        {
            Console.OutputEncoding = Encoding.UTF8;
            Console.SetOut(new PowerWriterTextWriter(Console.Out));
            Console.SetError(new PowerWriterTextWriter(Console.Error));
            Encoding.RegisterProvider(CodePagesEncodingProvider.Instance);
            try
            {
                int? parsed = ParseArguments(args, out CliOptions options);
                if (parsed.HasValue)
                {
                    return parsed.Value;
                }
                return Dispatch(options);
            }
            catch (CliException exception)
            {
                Console.Error.WriteLine(exception.Message);
                return 1;
            }
            catch (DllNotFoundException exception)
            {
                Console.Error.WriteLine("[Error] " + exception.Message);
                return 1;
            }
            catch (BadImageFormatException exception)
            {
                Console.Error.WriteLine("[Error] " + exception.Message);
                return 1;
            }
            catch (Exception exception)
            {
                Console.Error.WriteLine("[Error] " + exception.Message);
                return 1;
            }
        }

        // ------------------------------------------------------------------
        // Argument contract helpers
        // ------------------------------------------------------------------
        /// <summary>Return the usage line for one command parser.</summary>
        private static string UsageText(string command)
        {
            if (!HelpTexts.Commands.TryGetValue(command, out string? text))
            {
                return "";
            }
            int start = text.IndexOf("usage:", StringComparison.Ordinal);
            if (start < 0)
            {
                return "";
            }
            int end = text.IndexOf("\r\n\r\n", start, StringComparison.Ordinal);
            if (end < 0)
            {
                end = text.IndexOf("\n\n", start, StringComparison.Ordinal);
            }
            string usage = end < 0 ? text[start..] : text[start..end];
            return usage.Replace("\r\n", "\n");
        }

        /// <summary>Print an argparse-style argument error and return exit code 2.</summary>
        private static int ArgumentError(string command, string message)
        {
            string usage = UsageText(command);
            if (usage.Length > 0)
            {
                Console.Error.WriteLine(usage);
            }
            Console.Error.WriteLine(command.Length == 0
                ? "powerwriter_at_commander: error: " + message
                : "powerwriter_at_commander " + command + ": error: " + message);
            return 2;
        }

        private static bool IsChoice(string value, params string[] choices) =>
            choices.Contains(value);

        private static string InvalidChoice(string option, string value, params string[] choices) =>
            $"argument {option}: invalid choice: '{value}' (choose from " +
            string.Join(", ", choices.Select(choice => $"'{choice}'")) + ")";

        private static string InvalidChoiceInt(string option, string value, params string[] choices) =>
            $"argument {option}: invalid choice: {value} (choose from " +
            string.Join(", ", choices) + ")";

        private static CommandSpec? CommandSpecFor(string name)
        {
            var spec = CommandSpecs.FirstOrDefault(candidate => candidate.Name == name);
            if (spec == null && name == "barcode-start")
            {
                spec = CommandSpecs.First(candidate =>
                    candidate.Name == "offline-start-with-barcode");
            }
            return spec;
        }

        private static bool CommandHasCommon(string name) =>
            name is not ("list" or "doctor" or "about" or "guide");

        /// <summary>Return the argparse-style option name used in error messages.</summary>
        private static string OptionDisplay(OptionSpec option)
        {
            string text = "";
            if (option.ShortName != null)
            {
                text = option.ShortName + "/";
            }
            text += "--" + option.Name;
            if (option.AliasName != null)
            {
                text += "/--" + option.AliasName;
            }
            return text;
        }

        private static string OptionDestination(OptionSpec option) =>
            option.Destination ?? option.Name;

        private static bool OptionMatches(OptionSpec option, string name) =>
            name == option.Name || (option.AliasName != null && name == option.AliasName);

        private static bool IsNegativeNumber(string text)
        {
            if (text.Length < 2 || text[0] != '-')
            {
                return false;
            }
            int index = 1;
            bool digits = false;
            while (index < text.Length && char.IsAsciiDigit(text[index]))
            {
                digits = true;
                index++;
            }
            if (index == text.Length)
            {
                return digits;
            }
            if (text[index] != '.')
            {
                return false;
            }
            index++;
            bool fraction = false;
            while (index < text.Length && char.IsAsciiDigit(text[index]))
            {
                fraction = true;
                index++;
            }
            return fraction && index == text.Length;
        }

        private static bool OptionLike(string token) =>
            token.Length > 1 && token[0] == '-' && !IsNegativeNumber(token);

        /// <summary>Map Unicode decimal digits to ASCII so int(text, 0) matches Python.</summary>
        private static string NormalizeDecimalDigits(string input)
        {
            var builder = new StringBuilder(input.Length);
            for (int index = 0; index < input.Length;)
            {
                int digit = CharUnicodeInfo.GetDecimalDigitValue(input, index);
                if (digit >= 0)
                {
                    builder.Append((char)('0' + digit));
                    index += char.IsSurrogatePair(input, index) ? 2 : 1;
                    continue;
                }
                builder.Append(input[index]);
                index++;
            }
            return builder.ToString();
        }

        /// <summary>Parse an integer with Python int()/int(text, 0) syntax.</summary>
        private static bool PythonInteger(string input, int numberBase, bool allowSign, out long value)
        {
            value = 0;
            string text = NormalizeDecimalDigits(input.Trim());
            if (text.Length == 0)
            {
                return false;
            }
            int index = 0;
            bool negative = false;
            if (allowSign && (text[index] == '+' || text[index] == '-'))
            {
                negative = text[index] == '-';
                index++;
            }
            int resolvedBase = numberBase == 0 ? 10 : numberBase;
            if (numberBase == 0 && index + 1 < text.Length && text[index] == '0')
            {
                char prefix = char.ToLowerInvariant(text[index + 1]);
                if (prefix == 'x')
                {
                    resolvedBase = 16;
                    index += 2;
                }
                else if (prefix == 'o')
                {
                    resolvedBase = 8;
                    index += 2;
                }
                else if (prefix == 'b')
                {
                    resolvedBase = 2;
                    index += 2;
                }
                else
                {
                    // int("00", 0) is 0, but int("010", 0) is invalid: leading
                    // zeros are accepted only when every remaining digit is zero.
                    bool seenDigit = false;
                    bool previousZeroUnderscore = false;
                    for (int scan = index; scan < text.Length; scan++)
                    {
                        char ch = text[scan];
                        if (ch == '_')
                        {
                            if (!seenDigit || previousZeroUnderscore)
                            {
                                return false;
                            }
                            previousZeroUnderscore = true;
                            continue;
                        }
                        if (ch != '0')
                        {
                            return false;
                        }
                        seenDigit = true;
                        previousZeroUnderscore = false;
                    }
                    if (!seenDigit || previousZeroUnderscore)
                    {
                        return false;
                    }
                    value = 0;
                    return true;
                }
            }
            var digits = new StringBuilder();
            bool previousUnderscore = false;
            for (; index < text.Length; index++)
            {
                char ch = text[index];
                if (ch == '_')
                {
                    if (digits.Length == 0 || previousUnderscore)
                    {
                        return false;
                    }
                    previousUnderscore = true;
                    continue;
                }
                int digit = ch switch
                {
                    >= '0' and <= '9' => ch - '0',
                    >= 'a' and <= 'z' => ch - 'a' + 10,
                    >= 'A' and <= 'Z' => ch - 'A' + 10,
                    _ => -1,
                };
                if (digit < 0 || digit >= resolvedBase)
                {
                    return false;
                }
                digits.Append(ch);
                previousUnderscore = false;
            }
            if (digits.Length == 0 || previousUnderscore)
            {
                return false;
            }
            ulong parsed = 0;
            foreach (char ch in digits.ToString())
            {
                int digit = ch switch
                {
                    >= '0' and <= '9' => ch - '0',
                    >= 'a' and <= 'z' => ch - 'a' + 10,
                    _ => ch - 'A' + 10,
                };
                parsed = parsed * (ulong)resolvedBase + (ulong)digit;
            }
            value = (long)parsed;
            if (negative)
            {
                value = -value;
            }
            return true;
        }

        /// <summary>Parse a barcode value type name or numeric value.</summary>
        private static bool BarcodeTypeValue(string input, out uint value, out string error)
        {
            value = 0;
            error = "";
            string text = input.Trim();
            string lowered = text.ToLowerInvariant();
            var names = new Dictionary<string, uint>
            {
                ["string-little"] = 0, ["string-big"] = 1,
                ["bcd8421-compressed-little"] = 2, ["bcd8421-compressed-big"] = 3,
                ["bcd8421-uncompressed-little"] = 4, ["bcd8421-uncompressed-big"] = 5,
                ["decimal-little"] = 6, ["decimal-big"] = 7,
                ["hexadecimal-little"] = 8, ["hexadecimal-big"] = 9,
                ["four-char-big"] = 10,
            };
            if (names.TryGetValue(lowered, out value))
            {
                return true;
            }
            if (!PythonInteger(text, 0, true, out long parsed))
            {
                error = "invalid barcode type '" + input +
                        "'; use bcd8421-compressed-big, bcd8421-compressed-little, " +
                        "bcd8421-uncompressed-big, bcd8421-uncompressed-little, decimal-big, " +
                        "decimal-little, four-char-big, hexadecimal-big, hexadecimal-little, " +
                        "string-big, string-little or a numeric value";
                return false;
            }
            if (parsed < 0 || parsed > 0xFFFFFFFFL)
            {
                error = "barcode type must be 0..0xFFFFFFFF";
                return false;
            }
            value = (uint)parsed;
            return true;
        }

        /// <summary>Parse a barcode programming type name or numeric value.</summary>
        private static bool BarcodeProgramValue(string input, out uint value, out string error)
        {
            value = 0;
            error = "";
            string text = input.Trim().ToLowerInvariant();
            if (text == "program-only")
            {
                value = 0;
                return true;
            }
            if (text == "with-offline")
            {
                value = 1;
                return true;
            }
            if (!PythonInteger(input.Trim(), 0, true, out long parsed))
            {
                error = "invalid barcode program type '" + input +
                        "'; use program-only, with-offline or a numeric value";
                return false;
            }
            if (parsed < 0 || parsed > 0xFFFFFFFFL)
            {
                error = "barcode program type must be 0..0xFFFFFFFF";
                return false;
            }
            value = (uint)parsed;
            return true;
        }

        private static bool ValidateValue(OptionSpec option, string display, string input,
                                          out string normalized, out string error)
        {
            normalized = "";
            error = "";
            switch (option.Kind)
            {
                case ArgKind.Flag:
                    normalized = "true";
                    return true;
                case ArgKind.Text:
                    if (option.Choices != null && !IsChoice(input, option.Choices))
                    {
                        error = InvalidChoice(display, input, option.Choices);
                        return false;
                    }
                    normalized = input;
                    return true;
                case ArgKind.IntegerBase10:
                {
                    if (!PythonInteger(input, 10, true, out long value))
                    {
                        error = $"argument {display}: invalid int value: '{input}'";
                        return false;
                    }
                    string decimalText = value.ToString(CultureInfo.InvariantCulture);
                    if (option.Choices != null && !IsChoice(decimalText, option.Choices))
                    {
                        error = InvalidChoiceInt(display, decimalText, option.Choices);
                        return false;
                    }
                    normalized = decimalText;
                    return true;
                }
                case ArgKind.IntegerAuto:
                {
                    if (!PythonInteger(input, 0, true, out long value))
                    {
                        error = $"argument {display}: invalid parse_int value: '{input}'";
                        return false;
                    }
                    normalized = value.ToString(CultureInfo.InvariantCulture);
                    return true;
                }
                case ArgKind.BarcodeType:
                {
                    if (!BarcodeTypeValue(input, out uint value, out string detail))
                    {
                        error = $"argument {display}: {detail}";
                        return false;
                    }
                    normalized = value.ToString(CultureInfo.InvariantCulture);
                    return true;
                }
                case ArgKind.BarcodeProgram:
                {
                    if (!BarcodeProgramValue(input, out uint value, out string detail))
                    {
                        error = $"argument {display}: {detail}";
                        return false;
                    }
                    normalized = value.ToString(CultureInfo.InvariantCulture);
                    return true;
                }
            }
            return false;
        }

        /// <summary>Store a parsed option in CliOptions or its value map.</summary>
        private static void ApplyOption(CliOptions options, string destination, string value)
        {
            switch (destination)
            {
                case "port":
                    options.Port = value;
                    break;
                case "baud":
                    options.Baudrate = int.Parse(value, CultureInfo.InvariantCulture);
                    break;
                case "encrypt":
                    options.Encrypt = true;
                    break;
                case "encrypt-key":
                    options.EncryptKey = value;
                    break;
                case "encrypt-iv":
                    options.EncryptIv = value;
                    break;
                case "debug":
                    options.Debug = true;
                    break;
                case "quiet":
                    options.Quiet = true;
                    break;
                case "yes":
                    options.AssumeYes = true;
                    break;
                default:
                    options.Values[destination] = value;
                    break;
            }
        }

        private static OptionSpec? ShortOption(CommandSpec spec, string name) =>
            spec.Options.FirstOrDefault(option => option.ShortName == name);

        /// <summary>Resolve a long option (exact or unique prefix).</summary>
        private static int LookupOption(CommandSpec spec, string name, string rawToken,
                                        out OptionSpec? option, out string error)
        {
            option = null;
            error = "";
            bool hasCommon = CommandHasCommon(spec.Name);
            if (name == "help")
            {
                option = HelpOption;
                return 1;
            }
            if (hasCommon)
            {
                foreach (var candidate in CommonOptions)
                {
                    if (OptionMatches(candidate, name))
                    {
                        option = candidate;
                        return 1;
                    }
                }
            }
            foreach (var candidate in spec.Options)
            {
                if (OptionMatches(candidate, name))
                {
                    option = candidate;
                    return 1;
                }
            }
            var prefixes = new List<string>();
            if ("help".StartsWith(name, StringComparison.Ordinal))
            {
                prefixes.Add("--help");
            }
            if (hasCommon)
            {
                foreach (var candidate in CommonOptions)
                {
                    if (("--" + candidate.Name).StartsWith("--" + name, StringComparison.Ordinal))
                    {
                        prefixes.Add("--" + candidate.Name);
                    }
                    if (candidate.AliasName != null &&
                        ("--" + candidate.AliasName).StartsWith("--" + name, StringComparison.Ordinal))
                    {
                        prefixes.Add("--" + candidate.AliasName);
                    }
                }
            }
            foreach (var candidate in spec.Options)
            {
                if (("--" + candidate.Name).StartsWith("--" + name, StringComparison.Ordinal))
                {
                    prefixes.Add("--" + candidate.Name);
                }
                if (candidate.AliasName != null &&
                    ("--" + candidate.AliasName).StartsWith("--" + name, StringComparison.Ordinal))
                {
                    prefixes.Add("--" + candidate.AliasName);
                }
            }
            if (prefixes.Count > 1)
            {
                error = "ambiguous option: " +
                        (rawToken.Length > 0 ? rawToken : "--" + name) +
                        " could match " + string.Join(", ", prefixes);
                return 0;
            }
            if (prefixes.Count == 1)
            {
                if (prefixes[0] == "--help")
                {
                    option = HelpOption;
                    return 1;
                }
                string matched = prefixes[0][2..];
                if (hasCommon)
                {
                    foreach (var candidate in CommonOptions)
                    {
                        if (OptionMatches(candidate, matched))
                        {
                            option = candidate;
                            return 1;
                        }
                    }
                }
                foreach (var candidate in spec.Options)
                {
                    if (OptionMatches(candidate, matched))
                    {
                        option = candidate;
                        return 1;
                    }
                }
            }
            return -1;
        }

        /// <summary>Parse and validate one subcommand with argparse-compatible semantics.</summary>
        private static int? ParseSubcommand(CommandSpec spec, IReadOnlyList<string> tokens,
                                            CliOptions options)
        {
            var extras = new List<string>();
            int positionalIndex = 0;
            bool afterDoubleDash = false;
            bool codeSeen = false;
            bool imageSeen = false;
            bool dataSeen = false;
            bool dataFileSeen = false;

            int? CheckI2cSource(OptionSpec option)
            {
                if (!spec.I2cDataSource)
                {
                    return null;
                }
                if (option.Name == "data")
                {
                    if (dataFileSeen)
                    {
                        return ArgumentError(spec.Name,
                            "argument --data: not allowed with argument -f/--data-file");
                    }
                    dataSeen = true;
                }
                else if (option.Name == "data-file")
                {
                    if (dataSeen)
                    {
                        return ArgumentError(spec.Name,
                            "argument -f/--data-file: not allowed with argument --data");
                    }
                    dataFileSeen = true;
                }
                return null;
            }

            for (int index = 0; index < tokens.Count; index++)
            {
                string token = tokens[index];
                if (!afterDoubleDash)
                {
                    if (token == "--")
                    {
                        if (spec.Positionals.Length == 0)
                        {
                            extras.Add(token);
                            afterDoubleDash = true;
                            continue;
                        }
                        if (index + 1 < tokens.Count || positionalIndex > 0)
                        {
                            if (extras.Count > 0)
                            {
                                extras.Add(token);
                            }
                            afterDoubleDash = true;
                            continue;
                        }
                        extras.Add(token);
                        continue;
                    }
                    if (token is "-h" or "--help")
                    {
                        Console.Write(HelpTexts.Commands.TryGetValue(spec.Name, out string? text)
                            ? text : "");
                        return 0;
                    }
                    if (token.Length >= 2 && token[0] == '-' && token[1] != '-')
                    {
                        int equals = token.IndexOf('=');
                        if (equals >= 0)
                        {
                            var splitOption = ShortOption(spec, token[..equals]);
                            if (splitOption != null)
                            {
                                string explicitValue = token[(equals + 1)..];
                                string display = OptionDisplay(splitOption);
                                if (splitOption.Kind == ArgKind.Flag)
                                {
                                    return ArgumentError(spec.Name,
                                        $"argument {display}: ignored explicit argument '{explicitValue}'");
                                }
                                if (!ValidateValue(splitOption, display, explicitValue,
                                                   out string normalized, out string error))
                                {
                                    return ArgumentError(spec.Name, error);
                                }
                                int? sourceConflict = CheckI2cSource(splitOption);
                                if (sourceConflict.HasValue)
                                {
                                    return sourceConflict.Value;
                                }
                                if (splitOption.Name == "code")
                                {
                                    if (imageSeen)
                                    {
                                        return ArgumentError(spec.Name,
                                            "argument --code: not allowed with argument --image");
                                    }
                                    codeSeen = true;
                                }
                                else if (splitOption.Name == "image")
                                {
                                    if (codeSeen)
                                    {
                                        return ArgumentError(spec.Name,
                                            "argument --image: not allowed with argument --code");
                                    }
                                    imageSeen = true;
                                }
                                ApplyOption(options, OptionDestination(splitOption), normalized);
                                continue;
                            }
                        }

                        string rest = token[1..];
                        bool first = true;
                        bool isPositional = false;
                        OptionSpec? previous = null;
                        while (rest.Length > 0)
                        {
                            string shortName = "-" + rest[0];
                            if (shortName == "-h")
                            {
                                Console.Write(HelpTexts.Commands.TryGetValue(spec.Name, out string? help)
                                    ? help : "");
                                return 0;
                            }
                            var option = ShortOption(spec, shortName);
                            if (option == null)
                            {
                                if (first)
                                {
                                    isPositional = IsNegativeNumber(token) &&
                                                   positionalIndex < spec.Positionals.Length;
                                    if (!isPositional)
                                    {
                                        extras.Add(token);
                                    }
                                    break;
                                }
                                return ArgumentError(spec.Name,
                                    $"argument {OptionDisplay(previous!)}: ignored explicit argument '{rest}'");
                            }
                            if (option.Kind == ArgKind.Flag)
                            {
                                ApplyOption(options, OptionDestination(option), "true");
                                if (option.Name == "code")
                                {
                                    if (imageSeen)
                                    {
                                        return ArgumentError(spec.Name,
                                            "argument --code: not allowed with argument --image");
                                    }
                                    codeSeen = true;
                                }
                                else if (option.Name == "image")
                                {
                                    if (codeSeen)
                                    {
                                        return ArgumentError(spec.Name,
                                            "argument --image: not allowed with argument --code");
                                    }
                                    imageSeen = true;
                                }
                                previous = option;
                                first = false;
                                rest = rest[1..];
                                continue;
                            }
                            string value;
                            if (rest.Length > 1)
                            {
                                value = rest[1..];
                            }
                            else if (index + 1 < tokens.Count && !OptionLike(tokens[index + 1]))
                            {
                                value = tokens[++index];
                            }
                            else
                            {
                                return ArgumentError(spec.Name,
                                    $"argument {OptionDisplay(option)}: expected one argument");
                            }
                            if (!ValidateValue(option, OptionDisplay(option), value,
                                               out string normalizedValue, out string errorText))
                            {
                                return ArgumentError(spec.Name, errorText);
                            }
                            int? sourceConflict = CheckI2cSource(option);
                            if (sourceConflict.HasValue)
                            {
                                return sourceConflict.Value;
                            }
                            if (option.Name == "code")
                            {
                                if (imageSeen)
                                {
                                    return ArgumentError(spec.Name,
                                        "argument --code: not allowed with argument --image");
                                }
                                codeSeen = true;
                            }
                            else if (option.Name == "image")
                            {
                                if (codeSeen)
                                {
                                    return ArgumentError(spec.Name,
                                        "argument --image: not allowed with argument --code");
                                }
                                imageSeen = true;
                            }
                            ApplyOption(options, OptionDestination(option), normalizedValue);
                            break;
                        }
                        if (!isPositional)
                        {
                            continue;
                        }
                    }
                    else if (token.Length > 2 && token[0] == '-' && token[1] == '-')
                    {
                        string name = token[2..];
                        string explicitValue = "";
                        bool hasExplicit = false;
                        int equals = name.IndexOf('=');
                        if (equals >= 0)
                        {
                            explicitValue = name[(equals + 1)..];
                            name = name[..equals];
                            hasExplicit = true;
                        }
                        int lookup = LookupOption(spec, name, token, out var option, out string error);
                        if (lookup == 0)
                        {
                            return ArgumentError(spec.Name, error);
                        }
                        if (lookup < 0)
                        {
                            extras.Add(token);
                            continue;
                        }
                        string display = OptionDisplay(option!);
                        if (option!.Name == "help")
                        {
                            if (hasExplicit)
                            {
                                return ArgumentError(spec.Name,
                                    $"argument {display}: ignored explicit argument '{explicitValue}'");
                            }
                            Console.Write(HelpTexts.Commands.TryGetValue(spec.Name, out string? help)
                                ? help : "");
                            return 0;
                        }
                        if (option!.Kind == ArgKind.Flag)
                        {
                            if (hasExplicit)
                            {
                                return ArgumentError(spec.Name,
                                    $"argument {display}: ignored explicit argument '{explicitValue}'");
                            }
                            ApplyOption(options, OptionDestination(option), "true");
                            continue;
                        }
                        string value;
                        if (hasExplicit)
                        {
                            value = explicitValue;
                        }
                        else if (index + 1 < tokens.Count && !OptionLike(tokens[index + 1]))
                        {
                            value = tokens[++index];
                        }
                        else
                        {
                            return ArgumentError(spec.Name,
                                $"argument {display}: expected one argument");
                        }
                        if (!ValidateValue(option, display, value, out string normalized,
                                           out string errorText))
                        {
                            return ArgumentError(spec.Name, errorText);
                        }
                        int? sourceConflict = CheckI2cSource(option);
                        if (sourceConflict.HasValue)
                        {
                            return sourceConflict.Value;
                        }
                        if (option.Name == "code")
                        {
                            if (imageSeen)
                            {
                                return ArgumentError(spec.Name,
                                    "argument --code: not allowed with argument --image");
                            }
                            codeSeen = true;
                        }
                        else if (option.Name == "image")
                        {
                            if (codeSeen)
                            {
                                return ArgumentError(spec.Name,
                                    "argument --image: not allowed with argument --code");
                            }
                            imageSeen = true;
                        }
                        ApplyOption(options, OptionDestination(option), normalized);
                        continue;
                    }
                }
                if (positionalIndex < spec.Positionals.Length)
                {
                    var positional = spec.Positionals[positionalIndex];
                    var pseudo = new OptionSpec(positional.Name, null, null, null, positional.Kind);
                    if (!ValidateValue(pseudo, positional.Name, token, out string normalized,
                                       out string error))
                    {
                        return ArgumentError(spec.Name, error);
                    }
                    options.Positional.Add(normalized);
                    positionalIndex++;
                }
                else
                {
                    extras.Add(token);
                }
            }

            var missing = new List<string>();
            for (int index = 0; index < spec.Positionals.Length; index++)
            {
                if (index >= positionalIndex)
                {
                    missing.Add(spec.Positionals[index].Name);
                }
            }
            foreach (var option in spec.Options)
            {
                if (option.Required && !options.Values.ContainsKey(OptionDestination(option)))
                {
                    missing.Add("--" + option.Name);
                }
            }
            if (missing.Count > 0)
            {
                return ArgumentError(spec.Name,
                    "the following arguments are required: " + string.Join(", ", missing));
            }
            if (spec.BarcodeSource && !codeSeen && !imageSeen)
            {
                return ArgumentError(spec.Name,
                    "one of the arguments --code --image is required");
            }
            if (extras.Count > 0)
            {
                return ArgumentError("", "unrecognized arguments: " + string.Join(" ", extras));
            }
            return null;
        }

        /// <summary>Whether the first token selects the flat C++-compatible CLI.</summary>
        private static bool FirstIsCpp(IReadOnlyList<string> tokens)
        {
            int index = 0;
            while (index < tokens.Count)
            {
                string token = tokens[index];
                if (token is "--port" or "--baud" or "--encrypt-key" or "--encrypt-iv")
                {
                    index += 2;
                    continue;
                }
                if (token.StartsWith("--port=", StringComparison.Ordinal) ||
                    token.StartsWith("--baud=", StringComparison.Ordinal) ||
                    token.StartsWith("--encrypt-key=", StringComparison.Ordinal) ||
                    token.StartsWith("--encrypt-iv=", StringComparison.Ordinal))
                {
                    index++;
                    continue;
                }
                if (token is "--encrypt" or "--debug" or "--quiet" or "-enable_debug")
                {
                    index++;
                    continue;
                }
                if (token is "-V" or "--version" or "--help")
                {
                    return false;
                }
                return token.Length > 0 && token[0] == '-';
            }
            return false;
        }

        private static bool CppGlobals(IReadOnlyList<string> tokens, CliOptions options,
                                       List<string> rest)
        {
            int index = 0;
            while (index < tokens.Count)
            {
                string token = tokens[index];
                if (token is "--port" or "--baud" or "--encrypt-key" or "--encrypt-iv")
                {
                    if (index + 1 >= tokens.Count)
                    {
                        Console.Error.WriteLine(token + " is missing a value");
                        return false;
                    }
                    string value = tokens[index + 1];
                    switch (token)
                    {
                        case "--port":
                            options.Port = value;
                            break;
                        case "--baud":
                            if (!PythonInteger(value, 10, true, out long baud))
                            {
                                Console.Error.WriteLine(
                                    $"invalid literal for int() with base 10: '{value}'");
                                return false;
                            }
                            options.Baudrate = (int)baud;
                            break;
                        case "--encrypt-key":
                            options.EncryptKey = value;
                            break;
                        default:
                            options.EncryptIv = value;
                            break;
                    }
                    index += 2;
                    continue;
                }
                if (token.StartsWith("--port=", StringComparison.Ordinal))
                {
                    options.Port = token[7..];
                    index++;
                    continue;
                }
                if (token.StartsWith("--baud=", StringComparison.Ordinal))
                {
                    if (!PythonInteger(token[7..], 10, true, out long baud))
                    {
                        Console.Error.WriteLine(
                            $"invalid literal for int() with base 10: '{token[7..]}'");
                        return false;
                    }
                    options.Baudrate = (int)baud;
                    index++;
                    continue;
                }
                if (token.StartsWith("--encrypt-key=", StringComparison.Ordinal))
                {
                    options.EncryptKey = token[14..];
                    index++;
                    continue;
                }
                if (token.StartsWith("--encrypt-iv=", StringComparison.Ordinal))
                {
                    options.EncryptIv = token[13..];
                    index++;
                    continue;
                }
                if (token == "--encrypt")
                {
                    options.Encrypt = true;
                    index++;
                    continue;
                }
                if (token is "--debug" or "-enable_debug")
                {
                    options.Debug = true;
                    index++;
                    continue;
                }
                if (token == "--quiet")
                {
                    options.Quiet = true;
                    index++;
                    continue;
                }
                rest.Add(token);
                index++;
            }
            return true;
        }

        private static readonly string[] CppValueParameters =
        {
            "-f", "-pwd", "-b", "-type", "-addr", "-s", "-t", "-data", "-dir",
            "-kf", "-wtrsp", "-fw-num", "-mode", "-code", "-image", "-barcode-type",
            "-program", "-align-to", "-padding", "-slave", "-access-address",
            "-access-address-length", "-register", "-reglen", "-len", "-clock", "-o",
            "-index",
        };

        private static bool IsCppValueParameter(string token) =>
            CppValueParameters.Contains(token);

        /// <summary>Parse flat C++-style parameters into option values.</summary>
        private static void CppParams(IReadOnlyList<string> tokens, CliOptions options)
        {
            for (int index = 0; index < tokens.Count; index++)
            {
                string token = tokens[index];
                if (token is "-y" or "--yes")
                {
                    options.AssumeYes = true;
                    continue;
                }
                // Presence flags must be matched before attached-value prefix
                // scans (for example -tenbit would otherwise match -t).
                if (token is "-tenbit" or "-no-rs")
                {
                    options.Values[token[1..]] = "true";
                    continue;
                }
                if (token.Length == 0 || token[0] != '-')
                {
                    continue;
                }
                string key = token;
                string value = "";
                bool hasValue = false;
                int equals = token.IndexOf('=');
                if (equals >= 0)
                {
                    key = token[..equals];
                    value = token[(equals + 1)..];
                    hasValue = true;
                }
                else if (IsCppValueParameter(token))
                {
                    if (index + 1 < tokens.Count)
                    {
                        string next = tokens[index + 1];
                        bool optionLike = next.Length > 1 && next[0] == '-' &&
                                          !char.IsAsciiDigit(next[1]);
                        if (!optionLike)
                        {
                            value = next;
                            index++;
                        }
                    }
                    hasValue = true;
                }
                else
                {
                    string? best = null;
                    foreach (string candidate in CppValueParameters)
                    {
                        if (token.StartsWith(candidate, StringComparison.Ordinal) &&
                            token.Length > candidate.Length &&
                            (best == null || candidate.Length > best.Length))
                        {
                            best = candidate;
                        }
                    }
                    if (best != null)
                    {
                        key = best;
                        value = token[best.Length..];
                        hasValue = true;
                    }
                }
                if (hasValue)
                {
                    value = value.Trim();
                    value = value.Trim('"');
                }
                if (key == "-register")
                {
                    key = "-access-address";
                }
                else if (key == "-reglen")
                {
                    key = "-access-address-length";
                }
                options.Values[key[1..]] = value;
            }
        }

        private static readonly HashSet<string> CppCommands = new()
        {
            "-info", "-cfg", "-setcfg", "-setbaud", "-connect", "-status", "-cid",
            "-read", "-erase", "-write", "-i2c-write", "-i2c-read",
            "-target-checksum", "-read-ob",
            "-write-vob", "-write-uob", "-reset", "-prj-info", "-prj-ld", "-prj-sw",
            "-prj-dis", "-start", "-barcode-start", "-offline-status",
            "-factory-sram-fw", "-factory-flash-fw", "-bcst", "-sleep", "-scan",
        };

        /// <summary>Parse the complete command line; null means dispatch.</summary>
        private static int? ParseArguments(string[] args, out CliOptions options)
        {
            options = new CliOptions();
            var tokens = new List<string>(args);
            if (FirstIsCpp(tokens))
            {
                var rest = new List<string>();
                if (!CppGlobals(tokens, options, rest))
                {
                    return 1;
                }
                if (rest.Count == 0 || rest[0] is "-h" or "-help" or "help")
                {
                    Console.Write(HelpTexts.CppHelp);
                    return 0;
                }
                string flag = rest[0];
                if (!CppCommands.Contains(flag))
                {
                    Console.Error.WriteLine("Unknown command: " + flag);
                    Console.Error.Write(HelpTexts.CppHelp);
                    return 2;
                }
                CppParams(rest.Skip(1).ToList(), options);
                options.CppStyle = true;
                options.Command = flag;
                return RunCpp(options);
            }

            int index = 0;
            while (index < tokens.Count)
            {
                string token = tokens[index];
                if (token.Length == 0 || token[0] != '-')
                {
                    break;
                }
                if (token == "--")
                {
                    index++;
                    break;
                }
                if (token == "--help")
                {
                    Console.Write(HelpTexts.Commands[""]);
                    return 0;
                }
                if (token is "-V" or "--version")
                {
                    Console.WriteLine(HelpTexts.Version);
                    return 0;
                }
                int? exitCode = ParseTopOption(tokens, ref index, options);
                if (exitCode.HasValue)
                {
                    return exitCode;
                }
            }
            if (index >= tokens.Count)
            {
                string usage = UsageText("");
                if (usage.Length > 0)
                {
                    Console.Error.WriteLine(usage);
                }
                Console.Error.WriteLine(
                    "powerwriter_at_commander: error: the following arguments are required: <command>");
                return 2;
            }
            string command = tokens[index++];
            if (command == "help")
            {
                Console.Write(HelpTexts.CppHelp);
                return 0;
            }
            if (command == "extension")
            {
                if (index >= tokens.Count)
                {
                    return ArgumentError("extension",
                        "the following arguments are required: <extension-command>");
                }
                string subcommand = tokens[index];
                if (subcommand is "-h" or "--help")
                {
                    Console.Write(HelpTexts.Commands["extension"]);
                    return 0;
                }
                if (!ExtensionCommands.Contains(subcommand))
                {
                    string choices = string.Join(", ",
                        ExtensionCommands.Select(choice => "'" + choice + "'"));
                    return ArgumentError("extension",
                        $"argument <extension-command>: invalid choice: '{subcommand}' (choose from {choices})");
                }
                command = subcommand;
                index++;
            }
            var spec = CommandSpecFor(command);
            if (spec == null)
            {
                string choices = string.Join(", ", CommandChoices.Select(choice => "'" + choice + "'"));
                return ArgumentError("",
                    $"argument <command>: invalid choice: '{command}' (choose from {choices})");
            }
            options.Command = spec.Name;
            return ParseSubcommand(spec, tokens.Skip(index).ToList(), options);
        }

        private static int? ParseTopOption(IReadOnlyList<string> tokens, ref int index,
                                           CliOptions options)
        {
            string token = tokens[index];
            OptionSpec? option = null;
            string explicitValue = "";
            bool hasExplicit = false;
            string name = token;
            if (token.StartsWith("--", StringComparison.Ordinal))
            {
                name = token[2..];
                int equals = name.IndexOf('=');
                if (equals >= 0)
                {
                    explicitValue = name[(equals + 1)..];
                    name = name[..equals];
                    hasExplicit = true;
                }
                option = CommonOptions.FirstOrDefault(candidate => candidate.Name == name);
                if (option == null)
                {
                    var prefixes = CommonOptions
                        .Where(candidate => ("--" + candidate.Name)
                            .StartsWith("--" + name, StringComparison.Ordinal))
                        .Select(candidate => "--" + candidate.Name)
                        .ToList();
                    if (prefixes.Count > 1)
                    {
                        return ArgumentError("", "ambiguous option: --" + name +
                            " could match " + string.Join(", ", prefixes));
                    }
                    if (prefixes.Count == 1)
                    {
                        option = CommonOptions.First(candidate =>
                            "--" + candidate.Name == prefixes[0]);
                    }
                }
            }
            if (option == null)
            {
                return ArgumentError("", "unrecognized arguments: " + token);
            }
            string display = OptionDisplay(option);
            if (option.Kind == ArgKind.Flag)
            {
                if (hasExplicit)
                {
                    return ArgumentError("",
                        $"argument {display}: ignored explicit argument '{explicitValue}'");
                }
                ApplyOption(options, OptionDestination(option), "true");
                index++;
                return null;
            }
            string value;
            if (hasExplicit)
            {
                value = explicitValue;
            }
            else if (index + 1 < tokens.Count && !OptionLike(tokens[index + 1]))
            {
                value = tokens[++index];
            }
            else
            {
                return ArgumentError("", $"argument {display}: expected one argument");
            }
            if (!ValidateValue(option, display, value, out string normalized, out string error))
            {
                return ArgumentError("", error);
            }
            ApplyOption(options, OptionDestination(option), normalized);
            index++;
            return null;
        }

        // ------------------------------------------------------------------
        // Dispatch
        // ------------------------------------------------------------------
        private static void Log(CliOptions options, string level, string message)
        {
            if (level == "debug" && !options.Debug)
            {
                return;
            }
            if (level == "info" && options.Quiet)
            {
                return;
            }
            string prefix = level switch
            {
                "debug" => "[Debug]",
                "info" => "[Info]",
                "warn" => "[Warning]",
                "error" => "[Error]",
                _ => "",
            };
            Console.Error.WriteLine(prefix + " " + message);
        }

        /// <summary>Run the argument/file/confirmation checks Python performs before opening.</summary>
        private static int PrecheckCommand(CliOptions options)
        {
            string command = options.Command;
            if (command == "i2c-write")
            {
                PrepareI2cWrite(options);
            }
            if (command == "i2c-read")
            {
                PrepareI2cRead(options);
            }
            if (command == "target-checksum")
            {
                PrepareTargetChecksum(options);
            }
            if (command is "power-on-reset" or "enter-test-mode" or "bus-recover")
            {
                PrepareTargetAction(command, options);
            }
            if (command == "read")
            {
                long size = 0;
                if (options.Positional.Count >= 2)
                {
                    _ = long.TryParse(options.Positional[1], NumberStyles.AllowLeadingSign,
                                      CultureInfo.InvariantCulture, out size);
                }
                if (size <= 0)
                {
                    throw new CliException("Read length must be greater than 0");
                }
            }
            if (command == "write" && options.Positional.Count >= 2)
            {
                string path = options.Positional[1];
                if (!File.Exists(path))
                {
                    throw new CliException("File not found: " + path);
                }
                long size = new FileInfo(path).Length;
                if (size == 0)
                {
                    throw new CliException("File is empty: " + path);
                }
                Confirm(options,
                    $"This will write {size} bytes to address {options.Positional[0]} and modify target chip data. Continue?");
            }
            if (command == "erase")
            {
                Confirm(options,
                    "This will perform a full-chip erase of the target chip. Continue?");
            }
            if (command == "erase-sector")
            {
                uint address = 0;
                uint size = 0;
                if (options.Positional.Count >= 2)
                {
                    _ = uint.TryParse(options.Positional[0], out address);
                    _ = uint.TryParse(options.Positional[1], out size);
                }
                Confirm(options,
                    $"This will erase the sector(s) covering 0x{size:X} bytes starting at target address 0x{address:X8}. Continue?");
            }
            if (command == "ob-write-vendor")
            {
                Confirm(options, "This will write the vendor default OptionByte. Continue?");
            }
            if (command == "ob-write-user")
            {
                Confirm(options, "This will write the user OptionByte. Continue?");
            }
            if (command == "reset")
            {
                string text = Value(options, "type", "hw-core-reset");
                if (!ParseResetType(text, out int _))
                {
                    throw new CliException("Invalid reset type: " + text);
                }
            }
            if (command == "project-load" && options.Positional.Count > 0)
            {
                string path = options.Positional[0];
                if (!File.Exists(path))
                {
                    throw new CliException("File not found: " + path);
                }
                string name = Value(options, "name");
                if (name.Length == 0)
                {
                    name = Basename(path);
                }
                Confirm(options,
                    $"This will load project {name} ({new FileInfo(path).Length} bytes) into the writer. Continue?");
            }
            if (command == "project-disable")
            {
                Confirm(options,
                    "This will disable the offline project in the writer. Continue?");
            }
            if (command == "offline-start")
            {
                Confirm(options,
                    "This will start offline programming (erasing/writing the target chip). Continue?");
            }
            if (command == "setcfg")
            {
                string path = Value(options, "file");
                if (path.Length == 0)
                {
                    throw new CliException("-setcfg requires -f config file");
                }
                if (!File.Exists(path))
                {
                    throw new CliException("Config file not found: " + path);
                }
                int jsonStatus = JsonDocumentStatus(File.ReadAllText(path));
                if (jsonStatus == 1)
                {
                    throw new CliException(
                        "Failed to read config JSON: invalid JSON document");
                }
                if (jsonStatus == 2)
                {
                    throw new CliException(
                        "Failed to read config JSON: top-level value must be an object");
                }
            }
            if (command == "offline-start-with-barcode")
            {
                if (options.Values.ContainsKey("image"))
                {
                    throw new CliException(
                        "Failed to decode barcode image: --image is only supported by the Python CLI");
                }
                string code = Value(options, "code");
                if (code.Length == 0)
                {
                    throw new CliException("Barcode value is empty");
                }
                uint address = 0;
                _ = uint.TryParse(Value(options, "address"), out address);
                if (address >= 0x08000000 && address < 0x08000100)
                {
                    Console.Error.WriteLine(
                        $"[Warning] Barcode address 0x{address:X8} is inside the interrupt vector table; writing there will corrupt the firmware.");
                }
                string display = code.Length <= 64 ? code : code[..61] + "...";
                Confirm(options,
                    $"This will start offline programming with barcode '{display}' at 0x{address:X8} (erasing/writing the target chip). Continue?");
            }
            if (command == "broadcast" && ValueBool(options, "hex", false) &&
                options.Positional.Count > 0)
            {
                if (!TryHexPayload(options.Positional[0], out _, out string error))
                {
                    throw new CliException("Invalid hexadecimal data format: " + error);
                }
            }
            if (command == "benchmark" && ValueBool(options, "destructive", false))
            {
                Confirm(options,
                    "This will run the full workflow: erase and write target Flash, write OptionByte, and load the offline project. Target chip data will be lost. Continue?");
            }
            return -1;
        }

        /// <summary>Automatic port selection with the Python choose_port() messages.</summary>
        private static int ChoosePort(CliOptions options, out string port)
        {
            port = options.Port;
            if (port.Length > 0)
            {
                return -1;
            }
            var ports = TransportFactory.ListPorts();
            if (ports.Count == 0)
            {
                throw new CliException(
                    "No serial port available; connect a device and specify one with --port");
            }
            var matched = ports.Where(item => item.IsPowerWriter).ToList();
            if (matched.Count == 1)
            {
                port = matched[0].Device;
                return -1;
            }
            if (matched.Count == 0 && ports.Count == 1)
            {
                port = ports[0].Device;
                return -1;
            }
            Console.Error.WriteLine(matched.Count > 1
                ? "Multiple PowerWriter devices found; specify one with --port:"
                : "No PowerWriter detected automatically; specify one with --port:");
            foreach (var item in ports)
            {
                Console.Error.WriteLine("  " + item);
            }
            return 2;
        }

        /// <summary>Validate AES key/IV presence, pairing and encoding before connecting.</summary>
        private static int ValidateEncryption(CliOptions options)
        {
            if (options.EncryptKey.Length == 0 && options.EncryptIv.Length == 0)
            {
                return -1;
            }
            if (!options.Encrypt)
            {
                throw new CliException(
                    "AES key/IV require encrypted communication to be enabled");
            }
            if (options.EncryptKey.Length == 0 || options.EncryptIv.Length == 0)
            {
                throw new CliException("AES key and IV must be provided together");
            }
            if (!IsHexMaterial(options.EncryptKey))
            {
                throw new CliException(
                    "AES key must contain exactly 32 hexadecimal digits (16 bytes)");
            }
            if (!IsHexMaterial(options.EncryptIv))
            {
                throw new CliException(
                    "AES IV must contain exactly 32 hexadecimal digits (16 bytes)");
            }
            return -1;
        }

        /// <summary>Whether a string is valid hexadecimal material for keys and IVs.</summary>
        private static bool IsHexMaterial(string text)
        {
            var cleaned = new StringBuilder();
            for (int index = 0; index < text.Length;)
            {
                if (index + 1 < text.Length && text[index] == '0' &&
                    (text[index + 1] == 'x' || text[index + 1] == 'X'))
                {
                    index += 2;
                    continue;
                }
                char value = text[index];
                if (value is ' ' or ':' or ',' or '-')
                {
                    index++;
                    continue;
                }
                if (!Uri.IsHexDigit(value))
                {
                    return false;
                }
                cleaned.Append(value);
                index++;
            }
            return cleaned.Length == 32;
        }

        private static int Dispatch(CliOptions options)
        {
            string command = options.Command;
            if (command == "list") return CommandList(options);
            if (command == "about") { Console.WriteLine(Texts.Introduction); return 0; }
            if (command == "guide") { Console.WriteLine(Texts.Guide); return 0; }
            if (command == "doctor") return CommandDoctor();

            int precheck = PrecheckCommand(options);
            if (precheck >= 0)
            {
                return precheck;
            }
            int chosen = ChoosePort(options, out string port);
            if (chosen >= 0)
            {
                return chosen;
            }
            options.Port = port;
            int encryption = ValidateEncryption(options);
            if (encryption >= 0)
            {
                return encryption;
            }

            using var device = new AtDevice();
            device.Open(options);
            string opened = options.Port.StartsWith("tcp://", StringComparison.Ordinal)
                ? "tcp " + options.Port[6..]
                : $"serial port {options.Port} @ {options.Baudrate}";
            Log(options, "info", $"Opened {opened} (C library: built-in)");
            if (command is "factory-sram" or "factory-flash")
            {
                options.Values["which"] = command == "factory-sram" ? "sram" : "flash";
            }
            return command switch
            {
                "info" => CommandInfo(options, device),
                "config-get" => CommandConfigGet(options, device),
                "config-set" => CommandConfigSet(options, device),
                "setcfg" => CommandSetcfg(options, device),
                "set-baud" => CommandSetBaud(options, device),
                "connect" => CommandConnect(options, device),
                "status" => CommandStatus(device),
                "id" => CommandId(options, device),
                "read" => CommandRead(options, device),
                "write" => CommandWrite(options, device),
                "i2c-write" => CommandI2cWrite(options, device),
                "i2c-read" => CommandI2cRead(options, device),
                "target-checksum" => CommandTargetChecksum(options, device),
                "power-on-reset" => CommandPowerOnReset(options, device),
                "enter-test-mode" => CommandEnterTestMode(options, device),
                "bus-recover" => CommandBusRecover(options, device),
                "write-prepare" => CommandWritePrepare(options, device),
                "erase" => CommandErase(options, device),
                "erase-sector" => CommandEraseSector(options, device),
                "ob-read" => CommandObRead(options, device),
                "ob-write-vendor" => CommandObWriteVendor(options, device),
                "ob-write-user" => CommandObWriteUser(options, device),
                "reset" => CommandReset(options, device),
                "project-info" => CommandProjectInfo(options, device),
                "project-load" => CommandProjectLoad(options, device),
                "project-disable" => CommandProjectDisable(options, device),
                "offline-start" => CommandOfflineStart(options, device),
                "offline-start-with-barcode" => CommandOfflineStartWithBarcode(options, device),
                "offline-status" => CommandOfflineStatus(device),
                "project-switch" => CommandProjectSwitch(options, device),
                "broadcast" => CommandBroadcast(options, device),
                "factory-sram" or "factory-flash" => CommandFactory(options, device),
                "benchmark" => CommandBenchmark(options, device),
                _ => throw new CliException("Unknown command: " + command),
            };
        }

        private static int CommandList(CliOptions options)
        {
            var ports = TransportFactory.ListPorts();
            bool onlyPowerWriter = ValueBool(options, "powerwriter", false);
            var filtered = ports.Where(item => !onlyPowerWriter || item.IsPowerWriter).ToList();
            if (filtered.Count == 0)
            {
                Console.WriteLine(onlyPowerWriter
                    ? "No PowerWriter device found (identified by VID/PID or description)"
                    : "No serial port found");
                return 0;
            }
            foreach (var item in filtered)
            {
                Console.WriteLine($"{item.Device,-12} {(item.Description.Length > 0 ? item.Description : "-")}");
                var details = new List<string>();
                if (item.VidPid.Length > 0)
                {
                    details.Add("VID:PID=" + item.VidPid);
                }
                if (item.IsPowerWriter)
                {
                    details.Add("PowerWriter");
                }
                if (item.Hwid.Length > 0)
                {
                    details.Add(item.Hwid);
                }
                if (details.Count > 0)
                {
                    Console.WriteLine("  " + string.Join("  ", details));
                }
            }
            var detected = filtered.Where(item => item.IsPowerWriter)
                                   .Select(item => item.Device).ToList();
            if (detected.Count > 0)
            {
                Console.WriteLine();
                Console.WriteLine("Detected PowerWriter: " + string.Join(", ", detected));
            }
            return 0;
        }

        private static int CommandDoctor()
        {
            Console.WriteLine("PowerWriter AT C# CLI diagnostics");
            Console.WriteLine("  System      : " + RuntimeInformation.OSDescription);
            Console.WriteLine("  Platform    : " + RuntimeInformation.ProcessArchitecture);
            var ports = TransportFactory.ListPorts();
            Console.WriteLine("  Serial ports: " + ports.Count);
            foreach (var item in ports)
            {
                Console.WriteLine($"    {item.Device} - {item.Description}");
            }
            Console.WriteLine($"  Bridge ABI  : 0x{Bridge.powerwriter_at_bridge_version():X8}");
            Console.WriteLine("  Run mode    : .NET CLI");
            return 0;
        }

        private static byte[] EncodeProjectName(string name, string encoding)
        {
            if (encoding.Length == 0 || encoding == "auto" || encoding == "utf-8")
            {
                return Encoding.UTF8.GetBytes(name + "\0");
            }
            try
            {
                byte[] bytes = Encoding.GetEncoding(54936).GetBytes(name);
                var result = new byte[bytes.Length + 1];
                bytes.CopyTo(result, 0);
                return result;
            }
            catch (Exception)
            {
                return Encoding.UTF8.GetBytes(name + "\0");
            }
        }

        private static byte[] Utf8Z(string text) => Encoding.UTF8.GetBytes(text + "\0");

        /// <summary>Parse hexadecimal broadcast text with bytes.fromhex() semantics.</summary>
        private static bool TryHexPayload(string source, out byte[] data, out string error)
        {
            data = Array.Empty<byte>();
            error = "";
            string text = source.Replace(',', ' ');
            var cleaned = new StringBuilder();
            for (int index = 0; index < text.Length;)
            {
                if (index + 1 < text.Length && text[index] == '0' && text[index + 1] == 'x')
                {
                    index += 2;
                    continue;
                }
                cleaned.Append(text[index++]);
            }
            var result = new List<byte>();
            int position = 0;
            while (position < cleaned.Length)
            {
                while (position < cleaned.Length && char.IsWhiteSpace(cleaned[position]))
                {
                    position++;
                }
                int start = position;
                while (position < cleaned.Length && !char.IsWhiteSpace(cleaned[position]))
                {
                    position++;
                }
                for (int index = start; index < position; index++)
                {
                    if (!Uri.IsHexDigit(cleaned[index]))
                    {
                        error = "non-hexadecimal number found in fromhex() arg at position " +
                                index.ToString(CultureInfo.InvariantCulture);
                        return false;
                    }
                }
                if ((position - start) % 2 != 0)
                {
                    error = "non-hexadecimal number found in fromhex() arg at position " +
                            position.ToString(CultureInfo.InvariantCulture);
                    return false;
                }
                for (int index = start; index + 1 < position; index += 2)
                {
                    result.Add(Convert.ToByte(cleaned.ToString(index, 2), 16));
                }
            }
            data = result.ToArray();
            return true;
        }

        /// <summary>Parse hexadecimal byte text with the Python reference rules.</summary>
        private static bool TryParseHexBytes(string text, out byte[] data, out string error)
        {
            data = Array.Empty<byte>();
            error = "";
            var cleaned = new StringBuilder();
            for (int index = 0; index < text.Length;)
            {
                if (index + 1 < text.Length && text[index] == '0' &&
                    (text[index + 1] == 'x' || text[index + 1] == 'X'))
                {
                    index += 2;
                    continue;
                }
                char ch = text[index++];
                if (ch is ',' or ':' or '-' || char.IsWhiteSpace(ch))
                {
                    continue;
                }
                cleaned.Append(ch);
            }
            if (cleaned.Length % 2 != 0)
            {
                error = "hexadecimal data has an odd number of digits";
                return false;
            }
            for (int index = 0; index < cleaned.Length; index++)
            {
                if (!Uri.IsHexDigit(cleaned[index]))
                {
                    error = "hexadecimal data contains invalid characters";
                    return false;
                }
            }
            var result = new byte[cleaned.Length / 2];
            for (int index = 0; index < result.Length; index++)
            {
                result[index] = Convert.ToByte(cleaned.ToString(index * 2, 2), 16);
            }
            data = result;
            return true;
        }

        /// <summary>Validate a JSON document; 0 valid object, 1 syntax error, 2 not an object.</summary>
        private static int JsonDocumentStatus(string text)
        {
            try
            {
                using JsonDocument document = JsonDocument.Parse(text);
                return document.RootElement.ValueKind == JsonValueKind.Object ? 0 : 2;
            }
            catch (JsonException)
            {
                return 1;
            }
        }

    }
}
