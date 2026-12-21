# PowerWriter AT Commander（C#）

跨平台 C# CLI（Windows / Linux / macOS）。通过 P/Invoke 调用由
`powerwriter_at_core` 编译的 bridge 动态库，协议层不重复实现，
命令、参数、输出与退出码遵循统一命令契约。

> [!IMPORTANT]
> PowerWriter AT 功能默认关闭。使用本工具前，请先打开 PowerWriter 客户端软件，进入 **设置 → 设备首选项** 开启 AT 功能。未开启时，电脑可能无法发现设备，或无法建立 AT 串口连接。

> [!WARNING]
> I2C 透传为扩展命令，仅特定定制固件与特定定制芯片可用，不保证所有芯片/设备都支持，使用前请与技术支持确认。
>
> 目标校验值读取为扩展命令，仅特定定制固件与特定定制芯片可用，不保证所有芯片/设备都支持，使用前请与技术支持确认。
>
> 目标动作（PowerOnReset / EnterTestMode / BusRecover）为扩展命令，仅特定定制固件与特定定制芯片可用，不保证所有芯片/设备都支持，使用前请与技术支持确认。

## 能力

- 完整标准命令集：信息与配置、在线读写擦除、OptionByte、复位、离线工程、
  广播、工厂测试、`benchmark`、`about`/`guide`/`doctor`/`list`。
- 扩展命令统一位于 `extension` 命令集：`extension i2c-write`、`extension i2c-read`、
  `extension target-checksum`、`extension power-on-reset`、`extension enter-test-mode`、
  `extension bus-recover`、`extension offline-start-with-barcode`（别名
  `extension barcode-start`）；`extension --help` 单独列出扩展命令与警告。旧的顶层写法
  （`i2c-write`、`i2c-read`、`target-checksum`、`power-on-reset`、`enter-test-mode`、
  `bus-recover`、`offline-start-with-barcode`、`barcode-start`）
  与 C++ 扁平参数 `-i2c-write` / `-i2c-read` / `-target-checksum` / `-barcode-start`
  继续作为兼容别名保留。
- I2C 透传扩展（仅特定芯片/设备固件支持）支持设备侧辅助索引 `--index` / `-index`
  （0..0xFFFFFFFF，默认 0；仅传给 PowerWriter 固件，不发送到 I2C 从机）。
- 目标校验值读取扩展（仅特定芯片/设备固件支持）支持 `--timeout` / `-t`
  （默认 3000 ms，最大 120000 ms，填 0 使用设备默认值）与设备侧辅助/通道索引
  `--index` / `-index`（0..0xFFFFFFFF，默认 0；仅传给 PowerWriter 固件，不发送到目标芯片）。
- 目标动作扩展（仅特定芯片/设备固件支持）：`extension power-on-reset`、
  `extension enter-test-mode`（`--mode`）、`extension bus-recover`（`--bus`、`--scl-pulses` 默认 9），
  均支持 `--timeout`（默认 3000 ms，最大 120000 ms，填 0 使用设备默认值）与设备侧辅助索引
  `--index`（0..0xFFFFFFFF，默认 0；仅传给 PowerWriter 固件，不发送到目标芯片）。
- 支持带条码启动离线烧录：`extension offline-start-with-barcode`（或旧写法 `barcode-start`）。
- 支持 C++ 扁平参数风格、帮助文本与版本输出。
- 支持 `--encrypt` 加密会话与 `tcp://host:port` 测试传输。
- 支持 `--name-encoding auto|gbk|utf-8`，包含 GBK 工程名转换。

## 环境要求

- .NET SDK 7.0（默认目标框架 `net7.0`；可升级到 `net8.0`）
- 已构建的 Python bridge 动态库（见下）

## 构建

```bash
cd source/powerwriter_at_commander_python
./build_linux.sh          # Windows: build_windows.bat；macOS: build_macos.sh

cd ../powerwriter_at_commander_csharp/powerwriter_at_cli
dotnet build -c Release
```

产物：`bin/Release/net7.0/powerwriter_at_cli_csharp`（Windows 为 `.exe`）。
构建过程会把对应平台的 bridge 库复制到输出目录。

发布包使用自包含单文件发布，目标机不需要安装 .NET：

```bash
dotnet publish -c Release -r <RID> --self-contained true \
  -p:PublishSingleFile=true -p:IncludeNativeLibrariesForSelfExtract=true
```

RID 示例：`win-x64`、`linux-x64`、`osx-x64`、`osx-arm64`。

## 运行

```bash
bin/Release/net7.0/powerwriter_at_cli_csharp --port COM23 info --config
bin/Release/net7.0/powerwriter_at_cli_csharp --port /dev/ttyACM0 read 0x08000000 64
bin/Release/net7.0/powerwriter_at_cli_csharp --port COM23 -read -addr 0x08000000 -s 16
```

## 测试

```bash
cd source/powerwriter_at_commander_python
python tools/compare_cli.py \
  --candidate ../powerwriter_at_commander_csharp/powerwriter_at_cli/bin/Release/net7.0/powerwriter_at_cli_csharp
```

## 目录结构

```text
powerwriter_at_cli/
  powerwriter_at_cli.csproj  项目与原生库复制规则
  Program.cs                 入口、参数解析、帮助与校验辅助
  Commands.cs                命令实现与参数校验
  Benchmark.cs               示例工作流
  Bridge.cs                  bridge ABI 的 P/Invoke 声明
  Transport.cs               串口（System.IO.Ports）与 TCP 传输
  ErrorTable.cs              由统一契约生成的错误表
  HelpTexts.cs               由 Python argparse 生成的帮助文本
  Texts.cs                   about / guide 文本
  bin/ obj/                  构建产物（已忽略）
```

## 相关文档

- [CLI 参考](../../doc/CLI_REFERENCE.md)
- [I2C 透传扩展设备端开发指南](../../doc/I2C_PASSTHROUGH_DEVICE.md)
- [目标校验值读取扩展设备端开发指南](../../doc/TARGET_CHECKSUM_DEVICE.md)
- [目标动作扩展设备端开发指南](../../doc/TARGET_ACTION_DEVICE.md)
- [构建指南](../../doc/BUILDING.md)
- [测试指南](../../doc/TESTING.md)
