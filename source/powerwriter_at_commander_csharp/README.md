# PowerWriter AT Commander - C# native DLL

This folder contains the C# sample and the native `powerwriter_at_core.dll` used
by C# applications through P/Invoke. The DLL is built from the same C core as
the Python and C++ editions.

## Deliverable

- `powerwriter_at_app/build/bin/Release/powerwriter_at_core.dll` - Windows x64
  native DLL, Authenticode-signed by ICWORKSHOP Technology (Shenzhen) Co., Ltd.
- `powerwriter_at_sample/` - C# sample project showing the P/Invoke declarations
  and the offline/barcode call flow.

The DLL must be placed next to the C# application executable (or loaded from an
absolute path). The sample uses `./powerwriter_at_core.dll`.

## Barcode offline-start API

The DLL exports:

```c
bool PwAtOffLineStartWithBarcode(
    const char *barcode_string,
    E_BarcodeValueType value_type,
    E_BarcodeProgramType programming_type,
    uint32_t write_address,
    bool align_enable,
    uint16_t align_to_bytes,
    uint8_t align_padding_value);
```

C# P/Invoke declaration (see `powerwriter_at_sample/powerwriter_at_app.cs`):

```csharp
[DllImport("./powerwriter_at_core.dll", CallingConvention = CallingConvention.Cdecl)]
[return: MarshalAs(UnmanagedType.I1)]
public static extern bool PwAtOffLineStartWithBarcode(
    [MarshalAs(UnmanagedType.LPStr)] string barcode_string,
    E_BarcodeValueType value_type,
    E_BarcodeProgramType programming_type,
    UInt32 write_address,
    [MarshalAs(UnmanagedType.I1)] bool align_enable,
    UInt16 align_to_bytes,
    UInt8 align_padding_value);
```

Example:

```csharp
if (!PW_At_App.PwAtOffLineStartWithBarcode(
        "1234567890",
        E_BarcodeValueType.BarcodeStringLittle,
        E_BarcodeProgramType.BarcodeProgramWithOffline,
        0x08001000, false, 0, 0xFF))
{
    Console.WriteLine("Barcode offline start failed: {0}",
        PW_At_App.PwAtLastError());
}
```

The barcode command is `ATCmdStartOfflineWithBarcode = 208`. It behaves like
`ATCmdStartOffline`: an accepted command returns `ATCmdStatusOK`; progress is
queried with `PwAtOffLineStatus`. The device must parse the barcode property by
`m_cmdSize`; see `doc/Barcode.md` in the repository root for the packed layout,
maximum string length and dynamic property length.

`E_BarcodeValueType`, `E_BarcodeProgramType` and `S_BarcodeAlignType` are defined
in `powerwriter_at_sample/powerwriter_at_type.cs`.

`BarcodeProgramOnly` writes the barcode data only. `BarcodeProgramWithOffline`
performs offline programming and writes the barcode data during that process;
it is not a separate "write first, then start" sequence.

`write_address` is a required parameter. `0x08001000` is only an example;
choose an address that is outside the firmware image, the interrupt vector
table and any area used by the project. `0x08000000` is normally the interrupt
vector table; writing there will corrupt the firmware.

> The firmware side of command 208 must be implemented before the barcode
> feature can be used on hardware. Without firmware support the call returns a
> device error or times out.

## Build

```bat
cd powerwriter_at_app
cmake -S . -B build -A x64
cmake --build build --config Release
```

The CMake configure step copies the current core sources from
`../../powerwriter_at_core/` before building. The signed DLL is produced at
`powerwriter_at_app/build/bin/Release/powerwriter_at_core.dll`.

C# sample:

```bat
cd powerwriter_at_sample
dotnet build powerwriter_at_sample.csproj -c Release -p:Platform=x64
```
