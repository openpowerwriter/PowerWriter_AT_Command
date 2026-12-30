/// <summary>
/// P/Invoke declarations for the bridge ABI.
/// </summary>
/// <remarks>
/// Author: cshsoft (csh@icworkshop.com)
/// License: MIT (commercial use permitted)
/// SPDX-License-Identifier: MIT
/// </remarks>
using System;
using System.Runtime.InteropServices;

namespace PowerWriterAT.Cli
{
    internal static unsafe class Bridge
    {
        public const string Library = "powerwriter_at";

        public const int StatusUnknown = -1;
        public const int StatusOk = 0;
        public const int StatusProgress = 1;
        public const int StatusError = 2;

        [StructLayout(LayoutKind.Sequential, Pack = 1)]
        /// <summary>Writer information returned by <c>powerwriter_at_bridge_get_writer_info</c>.</summary>
        internal struct WriterInfo
        {
            public fixed byte Oem[8];
            public fixed byte Sn[32];
            public fixed byte HardwareVersion[8];
            public fixed byte BootloaderVersion[8];
            public fixed byte InterfaceVersion[8];
        }

        [StructLayout(LayoutKind.Sequential, Pack = 1)]
        /// <summary>Writer configuration exchanged with <c>powerwriter_at_get/set_writer_config</c>.</summary>
        internal struct WriterConfig
        {
            public fixed byte TargetVendor[16];
            public fixed byte TargetSeries[16];
            public fixed byte TargetModel[16];
            public byte EraseType;
            public byte OutputVextType;
            public byte ClockType;
            public byte BuzzerEnable;
            public byte ObUpdateType;
            public byte LimitNumberEnable;
            public uint LimitNumber;
            public byte TargetAutoEnable;
            public ushort TargetAutoInDebounce;
            public ushort TargetAutoOutDebounce;
            public byte DisablePowerAp;
            public byte RunAp;
            public ushort PowerOnDebounce;
            public ushort PowerOffDebounce;
            public byte ResetType;
        }

        [StructLayout(LayoutKind.Sequential, Pack = 1)]
        /// <summary>Target chip ID returned by <c>powerwriter_at_bridge_target_get_id</c>.</summary>
        internal struct ChipId
        {
            public byte Size;
            public fixed byte Data[16];
        }

        [StructLayout(LayoutKind.Sequential, Pack = 1)]
        /// <summary>One target memory block returned by <c>powerwriter_at_bridge_target_read</c>.</summary>
        internal struct MemBlock
        {
            public uint Address;
            public uint Size;
            public fixed byte Data[256];
        }

        [StructLayout(LayoutKind.Sequential, Pack = 1)]
        /// <summary>Target OptionByte data returned by <c>powerwriter_at_bridge_target_read_ob</c>.</summary>
        internal struct OptionByte
        {
            public uint Size;
            public fixed byte Data[1024];
        }

        [StructLayout(LayoutKind.Sequential, Pack = 1)]
        /// <summary>Legacy offline project status returned by <c>powerwriter_at_bridge_project_info</c>.</summary>
        internal struct ProjectInfo
        {
            public byte Activate;
            public uint Size;
            public uint Crc32;
        }

        [StructLayout(LayoutKind.Sequential, Pack = 1)]
        /// <summary>Extended offline project information header returned by <c>powerwriter_at_bridge_project_info_extended</c>.</summary>
        internal struct ProjectInfoExtended
        {
            public byte Activate;
            public byte DisableReadable;
            public ushort ProjectNameLength;
            public uint Size;
            public uint Crc32;
            public uint OptionByteChecksum;
            public uint FirmwaresCount;
            public ulong TotalChecksum;
        }

        [StructLayout(LayoutKind.Sequential, Pack = 1)]
        /// <summary>One firmware entry scalar header returned by <c>powerwriter_at_bridge_project_firmware_info</c>.</summary>
        internal struct ProjectFirmwareInfo
        {
            public uint FlashAddr;
            public uint FlashSize;
            public uint OriginDataCrc32;
            public ulong OriginDataChecksum;
            public uint NameLength;
        }

        [StructLayout(LayoutKind.Sequential, Pack = 1)]
        /// <summary>Offline programming status returned by <c>powerwriter_at_bridge_offline_status</c>.</summary>
        internal struct OfflineStatus
        {
            public int Status;
            public uint Total;
            public uint Processed;
            public uint Error;
        }

        [StructLayout(LayoutKind.Sequential, Pack = 1)]
        /// <summary>Broadcast response returned by <c>powerwriter_at_bridge_broadcast</c>.</summary>
        internal struct BroadcastResponse
        {
            public byte KeepFrame;
            public int Direction;
            public uint Size;
            public fixed byte Data[256];
        }

        [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
        /// <summary>Send a complete AT frame to the transport. Returns non-zero on success.</summary>
        internal delegate int WriteCallback(IntPtr user, IntPtr frame, uint size, int timeoutMs);

        [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
        /// <summary>Receives AT core events (command received or error).</summary>
        internal delegate void EventCallback(IntPtr user, int eventId);

        [UnmanagedFunctionPointer(CallingConvention.Cdecl)]
        /// <summary>Receives project-load progress in bytes.</summary>
        internal delegate void ProgressCallback(IntPtr user, uint total, uint processed);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern uint powerwriter_at_bridge_version();

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern IntPtr powerwriter_at_bridge_create(int encrypt, WriteCallback write,
                                                  EventCallback eventCallback, IntPtr user);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int powerwriter_at_bridge_set_encrypt_key_iv(IntPtr handle, byte[] key, byte[] iv);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern void powerwriter_at_bridge_destroy(IntPtr handle);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int powerwriter_at_bridge_feed(IntPtr handle, byte[] data, uint size);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern uint powerwriter_at_bridge_last_error(IntPtr handle);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int powerwriter_at_bridge_get_writer_info(IntPtr handle, out WriterInfo info);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int powerwriter_at_bridge_get_writer_config(IntPtr handle, out WriterConfig config);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int powerwriter_at_bridge_set_writer_config(IntPtr handle, ref WriterConfig config);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int powerwriter_at_bridge_set_baudrate(IntPtr handle, uint baudrate);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int powerwriter_at_bridge_target_connect(IntPtr handle);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int powerwriter_at_bridge_target_status(IntPtr handle);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int powerwriter_at_bridge_target_get_id(IntPtr handle, out ChipId chip);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int powerwriter_at_bridge_target_read(IntPtr handle, uint address, uint size,
                                                    out MemBlock block);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int powerwriter_at_bridge_target_erase(IntPtr handle, int timeoutMs);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int powerwriter_at_bridge_target_erase_sector(IntPtr handle, uint address,
                                                            uint size, int timeoutMs);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int powerwriter_at_bridge_target_write_prepare(IntPtr handle, uint total);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int powerwriter_at_bridge_target_write(IntPtr handle, uint address, byte[] data,
                                                     uint size);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int powerwriter_at_bridge_target_read_ob(IntPtr handle, out OptionByte optionByte);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int powerwriter_at_bridge_target_write_vendor_ob(IntPtr handle, int timeoutMs);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int powerwriter_at_bridge_target_write_user_ob(IntPtr handle, int timeoutMs);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int powerwriter_at_bridge_target_reset(IntPtr handle, uint resetType);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int powerwriter_at_bridge_project_info(IntPtr handle, out ProjectInfo info);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int powerwriter_at_bridge_project_info_extended(IntPtr handle, out ProjectInfoExtended info);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern IntPtr powerwriter_at_bridge_project_name(IntPtr handle, out uint length);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int powerwriter_at_bridge_project_firmware_info(
            IntPtr handle, uint index, out ProjectFirmwareInfo info);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern IntPtr powerwriter_at_bridge_project_firmware_name(
            IntPtr handle, uint index, out uint length);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int powerwriter_at_bridge_project_disable(IntPtr handle);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int powerwriter_at_bridge_project_load(IntPtr handle, byte[] name, byte[] password,
                                                     byte[] data, uint size,
                                                     ProgressCallback? progress, IntPtr user);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int powerwriter_at_bridge_offline_start(IntPtr handle);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int powerwriter_at_bridge_offline_start_with_barcode(
            IntPtr handle, [MarshalAs(UnmanagedType.LPUTF8Str)] string barcode,
            uint valueType, uint programmingType, uint writeAddress, int alignEnable,
            ushort alignToBytes, byte alignPadding);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int powerwriter_at_bridge_offline_status(IntPtr handle, out OfflineStatus status);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int powerwriter_at_bridge_project_switch(IntPtr handle, int reloadType,
                                                       byte[] name, byte[] password);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int powerwriter_at_bridge_broadcast(IntPtr handle, byte[] data, uint size,
                                                  int direction, int keepFrame, int waitResponse,
                                                  int timeoutMs, out BroadcastResponse response);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int powerwriter_at_bridge_factory_run_sram_fw(IntPtr handle, int timeoutMs);

        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int powerwriter_at_bridge_factory_run_flash_fw(IntPtr handle, int timeoutMs);

        /// <summary>Write bytes to an I2C slave through the pass-through extension command.</summary>
        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int powerwriter_at_bridge_i2c_write(
            IntPtr handle, uint flags, uint slaveAddress, uint accessAddress,
            uint accessAddressLength, byte[]? data, uint dataLength, uint clockKhz,
            uint timeoutMs, uint index, out uint status);

        /// <summary>Read bytes from an I2C slave through the pass-through extension command.</summary>
        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int powerwriter_at_bridge_i2c_read(
            IntPtr handle, uint flags, uint slaveAddress, uint accessAddress,
            uint accessAddressLength, byte[] buffer, uint bufferSize, uint requestedLength,
            out uint actualLength, uint clockKhz, uint timeoutMs, uint index,
            out uint status);

        /// <summary>Read the target chip 4-byte checksum through the extension command.</summary>
        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int powerwriter_at_bridge_target_read_checksum(
            IntPtr handle, uint timeoutMs, uint index, out uint checksum, out uint status);

        /// <summary>Execute a board-level PowerOnReset action through the extension command.</summary>
        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int powerwriter_at_bridge_target_power_on_reset(
            IntPtr handle, uint timeoutMs, uint index, out uint status);

        /// <summary>Enter the target test mode through the extension command.</summary>
        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int powerwriter_at_bridge_target_enter_test_mode(
            IntPtr handle, uint timeoutMs, uint index, uint mode, out uint status);

        /// <summary>Recover the target bus through the extension command.</summary>
        [DllImport(Library, CallingConvention = CallingConvention.Cdecl)]
        internal static extern int powerwriter_at_bridge_bus_recover(
            IntPtr handle, uint timeoutMs, uint index, uint bus, uint sclPulses,
            out uint status);

        internal static string FixedString(byte* data, int size)
        {
            int length = 0;
            while (length < size && data[length] != 0)
            {
                length++;
            }
            return System.Text.Encoding.ASCII.GetString(data, length);
        }

        internal static string HexBytes(byte* data, int size, bool spaced)
        {
            var builder = new System.Text.StringBuilder(size * 3);
            for (int index = 0; index < size; index++)
            {
                if (spaced && builder.Length > 0)
                {
                    builder.Append(' ');
                }
                builder.Append(data[index].ToString("X2"));
            }
            return builder.ToString();
        }
    }
}
