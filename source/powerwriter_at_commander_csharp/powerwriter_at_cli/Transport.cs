/// <summary>
/// Serial and TCP transports for the C# CLI.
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
using System.IO.Ports;
using System.Linq;
using System.Net.Sockets;
using System.Runtime.InteropServices;
using System.Text;
using System.Threading;

namespace PowerWriterAT.Cli
{
    internal abstract class Transport : IDisposable
    {
        public abstract bool Write(byte[] data, int count);
        public abstract bool SetBaudrate(int baudrate);
        public abstract bool IsOpen { get; }
        public abstract void Close();
        public abstract void Dispose();
    }

    internal sealed class SerialTransport : Transport
    {
        private readonly SerialPort _port;
        private readonly Thread _reader;
        private volatile bool _running = true;

        public SerialTransport(string name, int baudrate, Action<byte[]> receiver)
        {
            _port = new SerialPort(name, baudrate, Parity.None, 8, StopBits.One)
            {
                ReadTimeout = 50,
                WriteTimeout = 5000,
                Handshake = Handshake.None,
                DtrEnable = true,
                RtsEnable = true,
            };
            _port.Open();
            _reader = new Thread(() => ReaderLoop(receiver))
            {
                IsBackground = true,
                Name = "powerwriter_at-serial-reader",
            };
            _reader.Start();
        }

        private void ReaderLoop(Action<byte[]> receiver)
        {
            var buffer = new byte[4096];
            while (_running)
            {
                try
                {
                    int received = _port.BaseStream.Read(buffer, 0, buffer.Length);
                    if (received > 0)
                    {
                        var data = new byte[received];
                        Array.Copy(buffer, data, received);
                        receiver(data);
                    }
                }
                catch (TimeoutException)
                {
                }
                catch (Exception)
                {
                    break;
                }
            }
        }

        public override bool Write(byte[] data, int count)
        {
            try
            {
                _port.Write(data, 0, count);
                return true;
            }
            catch (Exception)
            {
                return false;
            }
        }

        public override bool SetBaudrate(int baudrate)
        {
            try
            {
                _port.BaudRate = baudrate;
                return true;
            }
            catch (Exception)
            {
                return false;
            }
        }

        public override bool IsOpen => _port.IsOpen;

        public override void Close()
        {
            if (!_running)
            {
                return;
            }
            _running = false;
            try
            {
                _port.Close();
            }
            catch (Exception)
            {
            }
            if (_reader.IsAlive && Thread.CurrentThread != _reader)
            {
                _reader.Join(1000);
            }
        }

        public override void Dispose() => Close();
    }

    internal sealed class TcpTransport : Transport
    {
        private readonly TcpClient _client;
        private readonly NetworkStream _stream;
        private readonly Thread _reader;
        private readonly object _writeLock = new();
        private volatile bool _running = true;

        public TcpTransport(string endpoint, Action<byte[]> receiver)
        {
            int colon = endpoint.LastIndexOf(':');
            string host = colon < 0 ? endpoint : endpoint[..colon];
            int port = colon < 0 ? 19000 : int.Parse(endpoint[(colon + 1)..]);
            _client = new TcpClient();
            _client.Connect(host, port);
            _stream = _client.GetStream();
            _reader = new Thread(() => ReaderLoop(receiver))
            {
                IsBackground = true,
                Name = "powerwriter_at-tcp-reader",
            };
            _reader.Start();
        }

        private void ReaderLoop(Action<byte[]> receiver)
        {
            var buffer = new byte[65536];
            while (_running)
            {
                try
                {
                    int received = _stream.Read(buffer, 0, buffer.Length);
                    if (received <= 0)
                    {
                        break;
                    }
                    var data = new byte[received];
                    Array.Copy(buffer, data, received);
                    receiver(data);
                }
                catch (Exception)
                {
                    break;
                }
            }
            _running = false;
        }

        public override bool Write(byte[] data, int count)
        {
            lock (_writeLock)
            {
                try
                {
                    _stream.Write(data, 0, count);
                    return true;
                }
                catch (Exception)
                {
                    return false;
                }
            }
        }

        public override bool SetBaudrate(int baudrate) => true;

        public override bool IsOpen => _running;

        public override void Close()
        {
            if (!_running)
            {
                return;
            }
            _running = false;
            try
            {
                _client.Close();
            }
            catch (Exception)
            {
            }
            if (_reader.IsAlive && Thread.CurrentThread != _reader)
            {
                _reader.Join(1000);
            }
        }

        public override void Dispose() => Close();
    }

    internal readonly record struct PortItem(
        string Device,
        string Description,
        bool IsPowerWriter,
        string VidPid = "",
        string Hwid = "")
    {
        public override string ToString()
        {
            var parts = new List<string> { Device };
            if (Description.Length > 0)
            {
                parts.Add(Description);
            }
            if (VidPid.Length > 0)
            {
                parts.Add("VID:PID=" + VidPid);
            }
            if (IsPowerWriter)
            {
                parts.Add("[PowerWriter]");
            }
            return string.Join(" - ", parts);
        }
    }

    internal static class TransportFactory
    {
        public static Transport Open(string port, int baudrate, Action<byte[]> receiver)
        {
            if (port.StartsWith("tcp://", StringComparison.OrdinalIgnoreCase))
            {
                return new TcpTransport(port[6..], receiver);
            }
            return new SerialTransport(port, baudrate, receiver);
        }

        public static List<PortItem> ListPorts()
        {
            if (OperatingSystem.IsWindows())
            {
                return WindowsPorts();
            }
            return PosixPorts();
        }

        // ------------------------------------------------------------------
        // POSIX enumeration (same sysfs data as the Python backend)
        // ------------------------------------------------------------------
        /// <summary>Enumerate serial ports through /dev and sysfs on POSIX systems.</summary>
        private static List<PortItem> PosixPorts()
        {
            var items = new List<PortItem>();
            var seen = new HashSet<string>(StringComparer.Ordinal);
            var candidates = new List<string>();
            if (OperatingSystem.IsMacOS())
            {
                candidates.AddRange(SortedEntries("/dev", "cu.*"));
                candidates.AddRange(SortedEntries("/dev", "tty.*"));
            }
            else
            {
                if (Directory.Exists("/dev/serial/by-id"))
                {
                    candidates.AddRange(Directory.GetFiles("/dev/serial/by-id")
                        .OrderBy(path => path, StringComparer.Ordinal));
                }
                foreach (string pattern in new[] { "ttyUSB*", "ttyACM*", "ttyAMA*", "ttyS*" })
                {
                    candidates.AddRange(SortedEntries("/dev", pattern));
                }
            }
            foreach (string path in candidates)
            {
                string real = ResolvePath(path);
                if (!seen.Add(real))
                {
                    continue;
                }
                string description = "serial port";
                string vidPid = LinuxUsbInfo(path, ref description);
                string text = (description + " " + real).ToLowerInvariant();
                bool isPowerWriter = vidPid == "0D28:0204" ||
                                     text.Contains("powerwriter", StringComparison.Ordinal) ||
                                     text.Contains("icworkshop", StringComparison.Ordinal);
                items.Add(new PortItem(path, description, isPowerWriter, vidPid, real));
            }
            return items;
        }

        private static IEnumerable<string> SortedEntries(string directory, string pattern)
        {
            if (!Directory.Exists(directory))
            {
                return Array.Empty<string>();
            }
            return Directory.GetFileSystemEntries(directory, pattern)
                .OrderBy(path => path, StringComparer.Ordinal);
        }

        private static string ResolvePath(string path)
        {
            try
            {
                FileSystemInfo info = Directory.Exists(path)
                    ? new DirectoryInfo(path)
                    : new FileInfo(path);
                FileSystemInfo? target = info.ResolveLinkTarget(true);
                return target?.FullName ?? info.FullName;
            }
            catch (Exception)
            {
                return Path.GetFullPath(path);
            }
        }

        private static string LinuxUsbInfo(string device, ref string description)
        {
            if (!OperatingSystem.IsLinux())
            {
                return "";
            }
            string real = ResolvePath(device);
            string current = "/sys/class/tty/" + Path.GetFileName(real) + "/device";
            current = ResolvePath(current);
            if (!Directory.Exists(current))
            {
                current = Path.GetDirectoryName(real) ?? "/";
            }
            for (int depth = 0; depth < 6; depth++)
            {
                string vendorPath = Path.Combine(current, "idVendor");
                string productPath = Path.Combine(current, "idProduct");
                if (File.Exists(vendorPath) && File.Exists(productPath))
                {
                    try
                    {
                        int vid = Convert.ToInt32(File.ReadAllText(vendorPath).Trim(), 16);
                        int pid = Convert.ToInt32(File.ReadAllText(productPath).Trim(), 16);
                        string name = "";
                        foreach (string candidate in new[] { "product", "manufacturer" })
                        {
                            string valuePath = Path.Combine(current, candidate);
                            if (File.Exists(valuePath))
                            {
                                name = File.ReadAllText(valuePath).Trim();
                            }
                            if (name.Length > 0)
                            {
                                break;
                            }
                        }
                        if (name.Length > 0)
                        {
                            description = name;
                        }
                        return $"{vid:X4}:{pid:X4}";
                    }
                    catch (Exception)
                    {
                        return "";
                    }
                }
                string? parent = Path.GetDirectoryName(current);
                if (parent == null || parent.Length == 0 || parent == current)
                {
                    break;
                }
                current = parent;
            }
            return "";
        }

        // ------------------------------------------------------------------
        // Windows registry enumeration (same data as the Python backend)
        // ------------------------------------------------------------------
        private const int HkeyLocalMachine = unchecked((int)0x80000002);
        private const int KeyRead = 0x20019;
        private const int RegSz = 1;
        private const int RegExpandSz = 2;

        [DllImport("advapi32.dll", CharSet = CharSet.Ansi, SetLastError = true)]
        private static extern int RegOpenKeyExA(IntPtr key, string subKey, int options,
                                                int desired, out IntPtr result);

        [DllImport("advapi32.dll", CharSet = CharSet.Ansi, SetLastError = true)]
        private static extern int RegEnumKeyExA(IntPtr key, int index, StringBuilder name,
                                                ref int nameSize, IntPtr reserved,
                                                IntPtr className, IntPtr classSize,
                                                IntPtr fileTime);

        [DllImport("advapi32.dll", CharSet = CharSet.Ansi, SetLastError = true)]
        private static extern int RegEnumValueA(IntPtr key, int index, StringBuilder name,
                                                ref int nameSize, IntPtr reserved,
                                                out int type, byte[] data, ref int dataSize);

        [DllImport("advapi32.dll", CharSet = CharSet.Ansi, SetLastError = true)]
        private static extern int RegQueryValueExA(IntPtr key, string valueName,
                                                   IntPtr reserved, out int type,
                                                   byte[]? data, ref int dataSize);

        [DllImport("advapi32.dll")]
        private static extern int RegCloseKey(IntPtr key);

        /// <summary>Read one string value from a registry key.</summary>
        private static string RegistryString(IntPtr key, string name)
        {
            int type = 0;
            int size = 0;
            if (RegQueryValueExA(key, name, IntPtr.Zero, out type, null, ref size) != 0)
            {
                return "";
            }
            if (type != RegSz && type != RegExpandSz)
            {
                return "";
            }
            var buffer = new byte[size];
            if (RegQueryValueExA(key, name, IntPtr.Zero, out type, buffer, ref size) != 0)
            {
                return "";
            }
            int length = size;
            while (length > 0 && buffer[length - 1] == 0)
            {
                length--;
            }
            return Encoding.ASCII.GetString(buffer, 0, length);
        }

        private static string CleanDescription(string value)
        {
            int semicolon = value.LastIndexOf(';');
            return (semicolon >= 0 ? value[(semicolon + 1)..] : value).Trim();
        }

        private static bool ParseVidPid(string name, out int vid, out int pid)
        {
            vid = 0;
            pid = 0;
            if (!name.StartsWith("VID_", StringComparison.Ordinal) || name.Length < 17 ||
                name[8] != '&' || !name.AsSpan(9).StartsWith("PID_"))
            {
                return false;
            }
            return int.TryParse(name.AsSpan(4, 4), NumberStyles.HexNumber,
                                CultureInfo.InvariantCulture, out vid) &&
                   int.TryParse(name.AsSpan(13, 4), NumberStyles.HexNumber,
                                CultureInfo.InvariantCulture, out pid);
        }

        private static bool IsPowerWriterPort(string description, string hwid, int vid,
                                              int pid)
        {
            if ((vid == 0x0D28 && pid == 0x0204))
            {
                return true;
            }
            string text = (description + " " + hwid).ToLowerInvariant();
            return text.Contains("powerwriter", StringComparison.Ordinal) ||
                   text.Contains("icworkshop", StringComparison.Ordinal);
        }

        /// <summary>Enumerate serial ports through the Windows registry.</summary>
        private static List<PortItem> WindowsPorts()
        {
            var usbMap = new Dictionary<string, List<PortItem>>(StringComparer.OrdinalIgnoreCase);
            if (RegOpenKeyExA((IntPtr)HkeyLocalMachine,
                              "SYSTEM\\CurrentControlSet\\Enum\\USB", 0, KeyRead,
                              out IntPtr usb) == 0)
            {
                try
                {
                    for (int index = 0;; index++)
                    {
                        var interfaceName = new StringBuilder(256);
                        int interfaceSize = interfaceName.Capacity;
                        if (RegEnumKeyExA(usb, index, interfaceName, ref interfaceSize,
                                          IntPtr.Zero, IntPtr.Zero, IntPtr.Zero,
                                          IntPtr.Zero) != 0)
                        {
                            break;
                        }
                        string interfaceText = interfaceName.ToString();
                        if (!ParseVidPid(interfaceText, out int vid, out int pid))
                        {
                            continue;
                        }
                        if (RegOpenKeyExA(usb, interfaceText, 0, KeyRead,
                                          out IntPtr interfaceKey) != 0)
                        {
                            continue;
                        }
                        try
                        {
                            for (int sub = 0;; sub++)
                            {
                                var instanceName = new StringBuilder(256);
                                int instanceSize = instanceName.Capacity;
                                if (RegEnumKeyExA(interfaceKey, sub, instanceName,
                                                  ref instanceSize, IntPtr.Zero, IntPtr.Zero,
                                                  IntPtr.Zero, IntPtr.Zero) != 0)
                                {
                                    break;
                                }
                                string instanceText = instanceName.ToString();
                                if (RegOpenKeyExA(interfaceKey, instanceText, 0, KeyRead,
                                                  out IntPtr instanceKey) != 0)
                                {
                                    continue;
                                }
                                try
                                {
                                    string friendly = RegistryString(instanceKey,
                                                                     "FriendlyName");
                                    string description = friendly.Length > 0
                                        ? friendly
                                        : RegistryString(instanceKey, "DeviceDesc");
                                    string port = RegistryString(instanceKey, "PortName");
                                    if (port.Length == 0 &&
                                        RegOpenKeyExA(instanceKey, "Device Parameters", 0,
                                                      KeyRead, out IntPtr parameters) == 0)
                                    {
                                        try
                                        {
                                            port = RegistryString(parameters, "PortName");
                                        }
                                        finally
                                        {
                                            RegCloseKey(parameters);
                                        }
                                    }
                                    if (port.Length == 0)
                                    {
                                        continue;
                                    }
                                    string vidPid = $"{vid:X4}:{pid:X4}";
                                    string hwid = "USB\\" + interfaceText + "\\" +
                                                  instanceText;
                                    var item = new PortItem(
                                        port,
                                        CleanDescription(description),
                                        IsPowerWriterPort(description, hwid, vid, pid),
                                        vidPid,
                                        hwid);
                                    if (!usbMap.TryGetValue(port, out var candidates))
                                    {
                                        candidates = new List<PortItem>();
                                        usbMap[port] = candidates;
                                    }
                                    candidates.Add(item);
                                }
                                finally
                                {
                                    RegCloseKey(instanceKey);
                                }
                            }
                        }
                        finally
                        {
                            RegCloseKey(interfaceKey);
                        }
                    }
                }
                finally
                {
                    RegCloseKey(usb);
                }
            }

            var active = new List<(string Device, string SystemName)>();
            var seen = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
            if (RegOpenKeyExA((IntPtr)HkeyLocalMachine,
                              "HARDWARE\\DEVICEMAP\\SERIALCOMM", 0, KeyRead,
                              out IntPtr serial) == 0)
            {
                try
                {
                    for (int index = 0;; index++)
                    {
                        var valueName = new StringBuilder(256);
                        var valueData = new byte[256];
                        int nameSize = valueName.Capacity;
                        int dataSize = valueData.Length;
                        if (RegEnumValueA(serial, index, valueName, ref nameSize,
                                          IntPtr.Zero, out int type, valueData,
                                          ref dataSize) != 0)
                        {
                            break;
                        }
                        if (type != RegSz)
                        {
                            continue;
                        }
                        int length = dataSize;
                        while (length > 0 && valueData[length - 1] == 0)
                        {
                            length--;
                        }
                        string device = Encoding.ASCII.GetString(valueData, 0, length);
                        if (seen.Add(device))
                        {
                            active.Add((device, valueName.ToString()));
                        }
                    }
                }
                finally
                {
                    RegCloseKey(serial);
                }
            }

            var items = new List<PortItem>();
            foreach (var entry in active)
            {
                if (usbMap.TryGetValue(entry.Device, out var candidates) &&
                    candidates.Count > 0)
                {
                    var chosen = candidates.FirstOrDefault(item => item.IsPowerWriter);
                    items.Add(chosen.Device == null ? candidates[0] : chosen);
                }
                else
                {
                    items.Add(new PortItem(entry.Device, entry.SystemName, false));
                }
            }
            return items
                .OrderBy(item => item.Device.All(char.IsAsciiDigit) ? 0 : 1)
                .ThenBy(item =>
                {
                    string digits = new string(item.Device.Where(char.IsAsciiDigit).ToArray());
                    return digits.Length > 0 ? int.Parse(digits, CultureInfo.InvariantCulture) : 0;
                })
                .ThenBy(item => item.Device, StringComparer.Ordinal)
                .ToList();
        }
    }
}
