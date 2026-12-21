# PowerWriter AT Commander（Windows）

Windows 原生 C++ CLI。协议层复用 `powerwriter_at_core`，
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
- 支持 `-info`、`-read -addr ... -s ...` 等 C++ 扁平参数风格。
- 支持 `--encrypt` / `--encrypt-key` / `--encrypt-iv` 加密会话。
- 支持 `tcp://host:port` 测试传输（设备模拟器）。

## 环境要求

- CMake 3.15+
- Visual Studio 2019/2022 Build Tools（MSVC）
- Windows 10 及以上

## 构建

```bat
cd source\powerwriter_at_commander_windows
cmake -S . -B build -A x64
cmake --build build --config Release
```

产物：`build\Release\powerwriter_at_cli.exe`

## 运行

```bat
build\Release\powerwriter_at_cli.exe list
build\Release\powerwriter_at_cli.exe --port COM23 info --config
build\Release\powerwriter_at_cli.exe --port COM23 read 0x08000000 64
build\Release\powerwriter_at_cli.exe --port COM23 -read -addr 0x08000000 -s 16
```

## 测试

```bash
cd source/powerwriter_at_commander_python
python tools/compare_cli.py --candidate ../powerwriter_at_commander_windows/build/Release/powerwriter_at_cli.exe
```

对拍比较退出码、规范化输出、模拟器命令序列与 `-o` 输出文件。

## 目录结构

```text
powerwriter_at_commander_windows/
  CMakeLists.txt     构建入口
  main.cpp           平台入口（调用共享 CLI）
  build/             构建产物（已忽略）
```

共享实现位于 `source/powerwriter_at_commander_common`。

## 相关文档

- [CLI 参考](../../doc/CLI_REFERENCE.md)
- [I2C 透传扩展设备端开发指南](../../doc/I2C_PASSTHROUGH_DEVICE.md)
- [目标校验值读取扩展设备端开发指南](../../doc/TARGET_CHECKSUM_DEVICE.md)
- [目标动作扩展设备端开发指南](../../doc/TARGET_ACTION_DEVICE.md)
- [构建指南](../../doc/BUILDING.md)
- [测试指南](../../doc/TESTING.md)
