/// <summary>
/// Sample workflow implementation.
/// </summary>
/// <remarks>
/// Author: cshsoft (csh@icworkshop.com)
/// License: MIT (commercial use permitted)
/// SPDX-License-Identifier: MIT
/// </remarks>
using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Threading;

namespace PowerWriterAT.Cli
{
    internal static unsafe partial class Program
    {
        private sealed class SampleSettings
        {
            public double ConnectTimeoutSeconds = 10.0;
            public double ReconnectTimeoutSeconds = 10.0;
            public readonly (uint Address, uint Size, string Label)[] ReadRanges =
            {
                (0x20001000, 2, "2-byte SRAM"),
                (0x08001000, 32, "32-byte Flash"),
                (0x20001020, 32, "32-byte SRAM"),
            };
            public bool ResetEnabled = true;
            public int ResetType = 3;
            public int ResetDelayMs = 200;
            public bool WriteVendorObEnabled = true;
            public int WriteVendorObTimeoutMs = 5000;
            public bool FullEraseEnabled = true;
            public int FullEraseTimeoutMs = 10000;
            public bool SectorEraseEnabled = true;
            public uint SectorEraseAddress = 0x080015FF;
            public uint SectorEraseSize = 0x1002;
            public int SectorEraseTimeoutMs = 10000;
            public bool WriteEnabled = true;
            public uint WriteAddress = 0x08000000;
            public uint WriteSize = 0x20000;
            public bool ReadObEnabled = true;
            public bool WriteUserObEnabled = true;
            public int WriteUserObTimeoutMs = 5000;
            public bool BroadcastEnabled = true;
            public string BroadcastData = "Hello powerwriter AT\r\n";
            public int BroadcastDirection;
            public bool BroadcastKeepFrame;
            public bool BroadcastWaitRsp;
            public int BroadcastTimeoutMs = 5000;
            public bool FactorySramEnabled = true;
            public bool FactoryFlashEnabled = true;
            public int FactoryTimeoutMs = 5000;
            public bool LoadProjectEnabled = true;
            public bool OfflineStartEnabled = true;
            public int OfflineTimeoutSeconds = 120;
            public bool SwitchProjectEnabled = true;
            public bool SwitchReload = true;
        }

        private static void Emit(string level, string message)
        {
            if (level == "warn")
            {
                Console.Error.WriteLine("[Warning] " + message);
            }
            else if (level == "error")
            {
                Console.Error.WriteLine("[Error] " + message);
            }
            else
            {
                Console.WriteLine(message);
                Console.Out.Flush();
            }
        }

        private static int CommandBenchmark(CliOptions options, AtDevice device)
        {
            bool destructive = ValueBool(options, "destructive", false);
            var settings = new SampleSettings();
            string projectPath = options.Values.TryGetValue("project", out string? configuredProject)
                ? configuredProject
                : Path.Combine(AppContext.BaseDirectory, "assets",
                               "powerwriter_at_demo_project.pkg");
            string projectName = Value(options, "project-name");
            if (projectName.Length == 0)
            {
                projectName = "PowerWriter_test_project.pkg";
            }
            var progress = new ProgressPrinter { Step = 1 };

            Emit("info", "=== 1. Read writer information ===");
            if (Bridge.powerwriter_at_bridge_get_writer_info(device.Handle, out var info) == 0)
            {
                return Fail(device, "read writer info");
            }
            Emit("info", WriterInfoText(info));

            Emit("info", "=== 2. Read writer configuration ===");
            if (Bridge.powerwriter_at_bridge_get_writer_config(device.Handle, out var config) != 0)
            {
                Emit("info", DescribeConfig(config));
            }
            else
            {
                Emit("warn", "Failed to read configuration: " +
                             ErrorText(device, "read writer configuration"));
            }

            Emit("info", "=== 3. Connect target chip ===");
            if (Bridge.powerwriter_at_bridge_target_connect(device.Handle) == 0)
            {
                return Fail(device, "connect target chip");
            }
            if (!WaitConnected(device, TimeSpan.FromSeconds(settings.ConnectTimeoutSeconds)))
            {
                Console.Error.WriteLine("[Error] " + FormatError(ErrorCodeTargetConnect) + " (Timed out connecting to target chip)");
                return 1;
            }
            Emit("info", "Target chip connected");

            Emit("info", "=== 4. Read target chip ID ===");
            if (Bridge.powerwriter_at_bridge_target_get_id(device.Handle, out var chip) == 0)
            {
                return Fail(device, "read target chip ID");
            }
            int chipSize = Math.Min((int)chip.Size, 16);
            var chipData = new byte[chipSize];
            for (int index = 0; index < chipSize; index++) chipData[index] = chip.Data[index];
            Emit("info", "Chip ID: " + string.Join(" ", chipData.Select(value => value.ToString("X2"))));

            Emit("info", "=== 5. Target memory read example ===");
            foreach (var (address, size, label) in settings.ReadRanges)
            {
                if (size == 0) continue;
                if (Bridge.powerwriter_at_bridge_target_read(device.Handle, address, size, out var block) == 0)
                {
                    Emit("warn", $"Failed to read 0x{address:X8}: " +
                                 ErrorText(device, "read target memory"));
                    continue;
                }
                int received = (int)Math.Min(block.Size, (uint)PackageSize);
                var data = new byte[received];
                for (int index = 0; index < received; index++) data[index] = block.Data[index];
                Emit("info", $"{label} @ 0x{address:X8}: " +
                             string.Join(" ", data.Select(value => value.ToString("X2"))));
            }

            if (!destructive)
            {
                Emit("info", "Safe workflow complete (target chip not modified).");
                return 0;
            }

            if (settings.ResetEnabled)
            {
                Emit("info", "=== 6. Reset target chip and reconnect ===");
                if (Bridge.powerwriter_at_bridge_target_reset(device.Handle, (uint)settings.ResetType) == 0)
                {
                    return Fail(device, "reset target chip");
                }
                Thread.Sleep(settings.ResetDelayMs);
                if (Bridge.powerwriter_at_bridge_target_connect(device.Handle) == 0)
                {
                    return Fail(device, "connect target chip");
                }
                if (!WaitConnected(device, TimeSpan.FromSeconds(settings.ReconnectTimeoutSeconds)))
                {
                    Console.Error.WriteLine("[Error] " + FormatError(ErrorCodeTargetConnect) + " (Failed to reconnect to target chip after reset)");
                    return 1;
                }
                Emit("info", "Target chip reconnected");
            }

            if (settings.WriteVendorObEnabled)
            {
                Emit("info", "=== 7. Write vendor default OptionByte ===");
                if (Bridge.powerwriter_at_bridge_target_write_vendor_ob(device.Handle, settings.WriteVendorObTimeoutMs) == 0)
                {
                    return Fail(device, "write vendor default OptionByte");
                }
            }
            if (settings.FullEraseEnabled)
            {
                Emit("info", "=== 8. Full-chip erase ===");
                if (Bridge.powerwriter_at_bridge_target_erase(device.Handle, settings.FullEraseTimeoutMs) == 0)
                {
                    return Fail(device, "erase target chip");
                }
            }
            if (settings.SectorEraseEnabled)
            {
                Emit("info", "=== 9. Sector erase ===");
                if (Bridge.powerwriter_at_bridge_target_erase_sector(device.Handle, settings.SectorEraseAddress,
                                                    settings.SectorEraseSize,
                                                    settings.SectorEraseTimeoutMs) == 0)
                {
                    return Fail(device, "erase target sector");
                }
            }
            if (settings.WriteEnabled)
            {
                Emit("info", "=== 10. Write test data (write prepare + chunked write) ===");
                var blob = new byte[Math.Max(1, settings.WriteSize)];
                new Random().NextBytes(blob);
                if (Bridge.powerwriter_at_bridge_target_write_prepare(device.Handle, (uint)blob.Length) == 0)
                {
                    return Fail(device, "prepare to write target memory");
                }
                int offset = 0;
                while (offset < blob.Length)
                {
                    int chunk = Math.Min(PackageSize, blob.Length - offset);
                    var part = new byte[chunk];
                    Array.Copy(blob, offset, part, 0, chunk);
                    if (Bridge.powerwriter_at_bridge_target_write(device.Handle, settings.WriteAddress + (uint)offset,
                                                 part, (uint)chunk) == 0)
                    {
                        return Fail(device, "write target memory");
                    }
                    offset += chunk;
                    progress.Update("Write", (uint)offset, (uint)blob.Length);
                }
                progress.Finish();
            }
            if (settings.ReadObEnabled)
            {
                Emit("info", "=== 11. Read target OptionByte ===");
                if (Bridge.powerwriter_at_bridge_target_read_ob(device.Handle, out var optionByte) == 0)
                {
                    return Fail(device, "read target OptionByte");
                }
                uint size = (uint)Math.Min((int)optionByte.Size, 1024);
                var data = new byte[size];
                for (int index = 0; index < size; index++) data[index] = optionByte.Data[index];
                Emit("info", $"OptionByte ({size} bytes): " +
                             string.Join(" ", data.Select(value => value.ToString("X2"))));
            }
            if (settings.WriteUserObEnabled)
            {
                Emit("info", "=== 12. Write user OptionByte ===");
                if (Bridge.powerwriter_at_bridge_target_write_user_ob(device.Handle, settings.WriteUserObTimeoutMs) == 0)
                {
                    return Fail(device, "write user OptionByte");
                }
            }
            if (settings.BroadcastEnabled)
            {
                Emit("info", "=== 13. Broadcast ===");
                byte[] broadcastData = System.Text.Encoding.UTF8.GetBytes(settings.BroadcastData);
                if (Bridge.powerwriter_at_bridge_broadcast(device.Handle, broadcastData, (uint)broadcastData.Length,
                                          settings.BroadcastDirection,
                                          settings.BroadcastKeepFrame ? 1 : 0, 0,
                                          settings.BroadcastTimeoutMs, out _) == 0)
                {
                    return Fail(device, "send broadcast");
                }
                Emit("info", "Broadcast sent");
            }
            if (settings.FactorySramEnabled)
            {
                Emit("info", "=== 14. Run factory SRAM firmware ===");
                if (Bridge.powerwriter_at_bridge_factory_run_sram_fw(device.Handle, settings.FactoryTimeoutMs) == 0)
                {
                    return Fail(device, "run factory SRAM firmware");
                }
            }
            if (settings.FactoryFlashEnabled)
            {
                Emit("info", "=== 14. Run factory Flash firmware ===");
                if (Bridge.powerwriter_at_bridge_factory_run_flash_fw(device.Handle, settings.FactoryTimeoutMs) == 0)
                {
                    return Fail(device, "run factory Flash firmware");
                }
            }

            if (settings.LoadProjectEnabled)
            {
                Emit("info", "=== 15. Load offline project ===");
                if (!File.Exists(projectPath))
                {
                    Console.Error.WriteLine("Offline project file not found: " + projectPath);
                    return 1;
                }
                byte[] data = File.ReadAllBytes(projectPath);
                Bridge.ProgressCallback callback = (user, total, processed) =>
                    progress.Update("Load project", processed, total);
                string projectEncoding = FixedString(info.Oem, 8)
                    .ToUpperInvariant().StartsWith("PWX1", StringComparison.Ordinal)
                    ? "utf-8" : "gbk";
                int loaded = Bridge.powerwriter_at_bridge_project_load(device.Handle,
                                                      EncodeProjectName(projectName, projectEncoding),
                                                      Utf8Z(""), data,
                                                      (uint)data.Length, callback, IntPtr.Zero);
                progress.Finish();
                GC.KeepAlive(callback);
                if (loaded == 0)
                {
                    return Fail(device, "load offline project");
                }
            }
            if (settings.LoadProjectEnabled || settings.OfflineStartEnabled ||
                settings.SwitchProjectEnabled)
            {
                if (Bridge.powerwriter_at_bridge_project_info(device.Handle, out var project) == 0)
                {
                    return Fail(device, "read offline project info");
                }
                Emit("info", $"Project status: {(project.Activate != 0 ? "valid" : "invalid")}, " +
                             $"{project.Size} bytes, CRC32=0x{project.Crc32:X8}");
            }

            if (settings.OfflineStartEnabled)
            {
                Emit("info", "=== 16. Start offline programming and poll status ===");
                if (Bridge.powerwriter_at_bridge_offline_start(device.Handle) == 0)
                {
                    return Fail(device, "start offline write");
                }
                var deadline = DateTime.UtcNow + TimeSpan.FromSeconds(Math.Max(1, settings.OfflineTimeoutSeconds));
                bool finished = false;
                while (DateTime.UtcNow < deadline)
                {
                    if (Bridge.powerwriter_at_bridge_offline_status(device.Handle, out var status) == 0)
                    {
                        int code = device.LastError;
                        if (code == 0) code = 43;
                        Console.Error.WriteLine("[Error] " + FormatError(code) + " (Failed to query offline write status)");
                        return 1;
                    }
                    if (status.Status == Bridge.StatusOk)
                    {
                        Emit("info", "Offline programming complete");
                        finished = true;
                        break;
                    }
                    if (status.Status == Bridge.StatusError)
                    {
                        int code = device.LastError;
                        Console.Error.WriteLine("[Error] " + FormatError(code) + " (Offline programming failed)");
                        return 1;
                    }
                    if (status.Status == Bridge.StatusProgress)
                    {
                        if (status.Processed > status.Total)
                        {
                            Emit("info", "Preparing offline programming...");
                        }
                        else
                        {
                            progress.Update("Offline programming", status.Processed, status.Total);
                        }
                    }
                    Thread.Sleep(300);
                }
                progress.Finish();
                if (!finished)
                {
                    Console.Error.WriteLine("Timed out waiting for offline programming status");
                    return 1;
                }
            }

            if (settings.SwitchProjectEnabled)
            {
                Emit("info", "=== 17. Switch offline project ===");
                string oem = FixedString(info.Oem, 8).ToUpperInvariant();
                string encoding = oem.StartsWith("PWX1", StringComparison.Ordinal) ? "utf-8" : "gbk";
                if (Bridge.powerwriter_at_bridge_project_switch(device.Handle,
                                               settings.SwitchReload ? 1 : 0,
                                               EncodeProjectName(projectName, encoding),
                                               Utf8Z("")) == 0)
                {
                    return Fail(device, "switch offline project");
                }
            }
            Emit("info", "Full sample workflow complete.");
            return 0;
        }
    }
}
