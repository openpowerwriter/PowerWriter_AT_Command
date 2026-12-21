# PowerWriter AT Commander（共享 C++ CLI）

Windows / Linux / macOS 原生 CLI 的共享实现。三个平台目录只保留 CMake 入口与
`main.cpp`，命令解析、输出格式、串口与 TCP 传输均在此目录。

> [!IMPORTANT]
> PowerWriter AT 功能默认关闭。使用本工具前，请先打开 PowerWriter 客户端软件，进入 **设置 → 设备首选项** 开启 AT 功能。未开启时，电脑可能无法发现设备，或无法建立 AT 串口连接。

> [!WARNING]
> I2C 透传为扩展命令，仅特定定制固件与特定定制芯片可用，不保证所有芯片/设备都支持，使用前请与技术支持确认。
>
> 目标校验值读取为扩展命令，仅特定定制固件与特定定制芯片可用，不保证所有芯片/设备都支持，使用前请与技术支持确认。
>
> 目标动作（PowerOnReset / EnterTestMode / BusRecover）为扩展命令，仅特定定制固件与特定定制芯片可用，不保证所有芯片/设备都支持，使用前请与技术支持确认。

## 源码结构

```text
powerwriter_at_commander_common/
  CMakeLists.txt            构建静态库 powerwriter_at_cli_common
  src/cli_common.h          公共类型、Transport 接口、辅助声明
  src/cli_commands.cpp      参数解析、命令分发、全部命令实现、benchmark
  src/cli_output.cpp        错误表、hexdump、配置描述、文件读写
  src/cli_transport_posix.cpp  Linux / macOS termios 串口与端口枚举
  src/cli_transport_win.cpp    Windows Win32 串口与注册表枚举
  src/cli_transport_tcp.cpp    TCP 测试传输
  src/powerwriter_at_crypto.c         运行时 AES128-CBC 密钥封装
  src/powerwriter_at_port.c           单调时钟与休眠（跨平台移植层）
  src/cli_error_table.inc   由统一契约生成的错误名称/描述
  src/cli_texts.inc         about / guide 文本
  src/cli_help_texts.inc    由 Python argparse 生成的完整帮助文本
```

## 设计

- 直接链接 `powerwriter_at_core` 的协议源文件，不重复实现帧、CRC 或超时逻辑。
- `Transport` 抽象统一串口与 TCP；核心的发送回调写入字节流，接收线程调用
  `powerwriter_at_datain`。
- 错误名称、描述、帮助文本与版本均由统一契约生成，保证跨平台、跨语言实现一致。
- 启用 `POWERWRITER_AT_ENCRYPT_ENABLE`，与 bridge 动态库的加密能力一致。
- 提供统一的 `extension` 扩展命令集：`extension i2c-write`、`extension i2c-read`、
  `extension target-checksum`、`extension power-on-reset`、`extension enter-test-mode`、
  `extension bus-recover`、`extension offline-start-with-barcode`（别名
  `extension barcode-start`）；旧的顶层写法与 C++ 扁平参数 `-i2c-write` / `-i2c-read` /
  `-target-checksum` / `-barcode-start` 继续作为兼容别名保留。
- I2C 透传扩展命令（仅特定芯片/设备固件支持，使用前请与技术支持确认）支持设备侧辅助索引
  `--index` / `-index`（0..0xFFFFFFFF，默认 0；仅传给 PowerWriter 固件，不发送到 I2C 从机）。
- 目标校验值读取扩展命令（仅特定芯片/设备固件支持）支持 `--timeout` / `-t`
  （默认 3000 ms，最大 120000 ms）与 `--index` / `-index`（0..0xFFFFFFFF，默认 0；
  仅传给 PowerWriter 固件，不发送到目标芯片）。
- 目标动作扩展命令（仅特定芯片/设备固件支持）：`extension power-on-reset`、
  `extension enter-test-mode`（`--mode`）、`extension bus-recover`（`--bus`、`--scl-pulses` 默认 9），
  均支持 `--timeout`（默认 3000 ms，最大 120000 ms）与 `--index`（0..0xFFFFFFFF，默认 0）。

## 新增或修改命令

1. 以统一命令契约为准；参考实现见 `powerwriter_at_cli.py` 的 `build_parser` 与 `cmd_*`。
2. 在 `cli_commands.cpp` 中实现或调整对应的 `command_*` 函数。
3. 如帮助文本变化，重新生成 `cli_help_texts.inc` 与 C# 的 `HelpTexts.cs`。
4. 运行三端对拍验证：

```bash
cd source/powerwriter_at_commander_python
python tools/compare_cli.py --candidate <平台可执行文件>
```

## 目录约定

- 本目录不存放构建产物；各平台在自身目录下生成 `build/`。
- 平台差异仅限串口访问与构建入口，不在共享层引入 `#ifdef` 逻辑分支以外的行为差异。

## 相关文档

- [CLI 参考](../../doc/CLI_REFERENCE.md)
- [I2C 透传扩展设备端开发指南](../../doc/I2C_PASSTHROUGH_DEVICE.md)
- [目标校验值读取扩展设备端开发指南](../../doc/TARGET_CHECKSUM_DEVICE.md)
- [目标动作扩展设备端开发指南](../../doc/TARGET_ACTION_DEVICE.md)
- [构建指南](../../doc/BUILDING.md)
- [测试指南](../../doc/TESTING.md)
