# CLI 参考

四种实现（Python、Windows/Linux/macOS C++、C#）的命令、参数、输出与退出码保持一致。
本文列出四端共用的命令契约；四端均基于 `powerwriter_at_core` 协议核心实现，
发布包按语言提供 `powerwriter_at_cli`（C++）、`powerwriter_at_cli_csharp`（C#）、`powerwriter_at_cli_python`（Python）与 `powerwriter_at_gui_python`（GUI）；以下示例统一用 `powerwriter_at_cli_python` 表示任选一个 CLI，命令参数一致。

> [!IMPORTANT]
> PowerWriter AT 功能默认关闭。使用本工具前，请先打开 PowerWriter 客户端软件，进入 **设置 → 设备首选项** 开启 AT 功能。未开启时，电脑可能无法发现设备，或无法建立 AT 串口连接。

## 通用约定

```text
powerwriter_at_cli_python [全局选项] <command> [参数...]
```

- `-V` / `--version` 只能出现在子命令之前；连接类全局选项可放在子命令之前或之后。
- `list`、`doctor`、`about`、`guide` 不接受连接类全局选项。
- 参数契约按 argparse 语义定义：未知子命令、未知选项、多余位置参数、缺少选项值、
  对布尔选项显式赋值（如 `--verify=true`）都会作为参数错误拒绝，退出码 2。
- 破坏性命令需要 `-y` / `--yes`；非交互环境下缺少该选项将直接拒绝执行。
- 无 `--port` 时自动选择检测到的 PowerWriter 设备。

### 全局选项

| 选项 | 说明 |
| --- | --- |
| `-V`, `--version` | 输出版本并退出 |
| `--port PORT` | 串口名（`COM23`、`/dev/ttyACM0`、`/dev/cu.usbmodem*`）或 `tcp://host:port` |
| `--baud BAUD` | AT 波特率，默认 9600（USB-CDC 忽略该值） |
| `--encrypt` | 启用 AES128-CBC 加密会话 |
| `--encrypt-key HEX` | 16 字节密钥，32 位十六进制；需启用 `--encrypt` 并与 `--encrypt-iv` 同时提供 |
| `--encrypt-iv HEX` | 16 字节 IV，32 位十六进制；需启用 `--encrypt` 并与 `--encrypt-key` 同时提供 |
| `--debug` | 输出调试日志 |
| `--quiet` | 抑制 `[Info]` 日志 |

### 退出码

| 退出码 | 含义 |
| --- | --- |
| 0 | 成功 |
| 1 | 设备错误、执行失败、用户取消、本地文件错误 |
| 2 | 参数解析错误（缺少必填参数、未知选项或子命令、多余位置参数、自动选择歧义、argparse 拒绝的非法 choice 或显式布尔值） |
| 130 | 用户中断（Ctrl+C） |

运行期参数语义校验（例如非法复位类型、读取长度为 0 或负数）和写入后校验失败属于执行失败，返回 1。

### 测试传输

`--port tcp://127.0.0.1:19000` 连接设备模拟器。该传输只改变字节搬运方式，
帧处理仍由协议核心完成，用于无硬件测试与四端对拍。

## 系统与配置

| 命令 | 参数 | 说明 |
| --- | --- | --- |
| `list` | `--powerwriter` 仅列出 PowerWriter | 列出串口 |
| `doctor` | — | 检查动态库与串口环境 |
| `about` | — | 输出接口介绍 |
| `guide` | — | 输出调用顺序与依赖说明 |
| `info` | `--config` 同时读取配置 | 读取烧录器信息 |
| `config-get` | — | 读取配置 |
| `config-set` | 见下 | 修改配置 |
| `set-baud` | `BAUDRATE`（位置参数） | 设置设备 AT 波特率 |

`config-set` 选项：

| 选项 | 取值 |
| --- | --- |
| `--erase-type` | `chip`、`none`、`sector` |
| `--vext` | `1.8`、`3.3`、`5.0`、`external` |
| `--clock` | `1`、`2`、`5`、`10`、`20`（MHz） |
| `--buzzer` | `0`、`1`、`off`、`on` |
| `--ob-update` | `0`、`1`、`2`、`3` |
| `--auto` | `0`、`1`、`off`、`on` |
| `--in-debounce` / `--out-debounce` | 毫秒 |
| `--disable-power-ap` / `--run-ap` | `0`、`1`、`off`、`on` |
| `--power-on-debounce` / `--power-off-debounce` | 毫秒 |
| `--reset-pin` | `0`–`7` |

## 在线操作

| 命令 | 参数 | 说明 |
| --- | --- | --- |
| `connect` | — | 连接目标芯片 |
| `status` | — | 查询连接状态（最多轮询 5 秒） |
| `id` | — | 读取目标芯片 ID |
| `read` | `ADDRESS SIZE`；`-o/--output FILE` | 按 256 字节分块读取 |
| `write` | `ADDRESS FILE`；`--verify`、`--no-prepare`、`-y` | 分块写入，可回读校验 |
| `write-prepare` | `TOTAL` | 发送写入准备命令 |
| `erase` | `--timeout MS`、`-y` | 全片擦除 |
| `erase-sector` | `ADDRESS SIZE`；`--timeout MS`、`-y` | 扇区擦除 |
| `ob-read` | `-o/--output FILE` | 读取 OptionByte |
| `ob-write-vendor` | `--timeout MS`、`-y` | 写入厂商默认 OptionByte |
| `ob-write-user` | `--timeout MS`、`-y` | 写入用户 OptionByte |
| `reset` | `--type TYPE`（默认 `hw-core-reset`） | 复位目标芯片 |

`--type` 可选：`hw-keep-low`、`hw-none-reset`、`hw-reset`、`hw-core-reset`、
`core-reset`、`vector-reset`、`por-only`、`por-and-release`，或数值 0–7。

## 离线工程

| 命令 | 参数 | 说明 |
| --- | --- | --- |
| `project-info` | — | 查询工程状态、大小与 CRC32 |
| `project-load` | `FILE`；`--name`、`--password`、`--name-encoding auto\|gbk\|utf-8`、`-y` | 加载离线工程 |
| `project-disable` | `-y` | 禁用工程 |
| `offline-start` | `-y` | 启动离线烧录 |
| `offline-start-with-barcode`（别名 `barcode-start`） | `--code` 或 `--image`（二选一）；`--type`、`--program`、`--address`（必填）、`--align`、`--align-to`、`--padding`、`-y` | 带条码启动离线烧录 |
| `offline-status` | — | 查询一次离线状态 |
| `project-switch` | `NAME`；`--password`、`--reload`、`--name-encoding` | 切换工程 |

条码参数：

- `--type`：`string-little`、`string-big`、`bcd8421-compressed-little`、
  `bcd8421-compressed-big`、`bcd8421-uncompressed-little`、
  `bcd8421-uncompressed-big`、`decimal-little`、`decimal-big`、
  `hexadecimal-little`、`hexadecimal-big`、`four-char-big`，或数值 0–10。
- `--program`：`program-only`（0）或 `with-offline`（1，默认）。
- `--address` 为必填；不得写入中断向量表地址（`0x08000000` 起 256 字节）。
- `--image` 仅 Python 版支持（依赖 OpenCV 解码）；其余实现会明确提示该限制。

## 广播与工厂测试

| 命令 | 参数 | 说明 |
| --- | --- | --- |
| `broadcast` | `DATA`；`--hex`、`--dir cdc2uart\|uart2cdc`、`--keep-frame`、`--wait-rsp`、`--timeout MS` | 发送广播 |
| `factory-sram` | `--timeout MS` | 运行工厂 SRAM 固件 |
| `factory-flash` | `--timeout MS` | 运行工厂 Flash 固件 |
| `benchmark` | `--destructive`、`-y`、`--project FILE`、`--project-name NAME` | 示例工作流 |

`benchmark` 默认运行安全步骤（信息、连接、芯片 ID、内存读取）；`--destructive`
执行完整流程（擦除、写入、OptionByte、离线工程）。

## C++ 扁平风格参数

为兼容旧版 C++ CLI，提供一套扁平参数：

| 命令 | 说明 |
| --- | --- |
| `-info`、`-cfg`、`-setcfg -f FILE`、`-setbaud -b BAUD` | 信息与配置 |
| `-connect`、`-status`、`-cid` | 目标连接与 ID |
| `-read -addr A -s N`、`-write -addr A -f FILE` | 读写 |
| `-erase -t MS [-addr A -s N]` | 擦除（带地址为扇区擦除） |
| `-read-ob`、`-write-vob -t MS`、`-write-uob -t MS`、`-reset -type N` | OptionByte 与复位 |
| `-prj-info`、`-prj-ld -f FILE [-pwd PWD]`、`-prj-sw -mode 0\|1 -f FILE [-pwd PWD]`、`-prj-dis` | 离线工程 |
| `-start`、`-barcode-start -code CODE \| -image FILE -addr ADDR ...`、`-offline-status` | 离线烧录 |
| `-factory-sram-fw -t MS`、`-factory-flash-fw -t MS` | 工厂测试 |
| `-bcst -data TEXT \| -f FILE -dir usbtouart\|uarttousb [-kf B] [-wtrsp B] [-t MS]` | 广播 |
| `-sleep -t MS` | 主机等待 |
| `-scan` | 仅扫描 PowerWriter |
| `-help`、`-h` | 扁平参数帮助 |

值参数：`-f`、`-pwd`、`-b`、`-type`、`-addr`、`-s`、`-t`、`-data`、`-dir`、
`-kf`、`-wtrsp`、`-fw-num`、`-mode`、`-code`、`-image`、`-barcode-type`、
`-program`、`-align-to`、`-padding`；开关参数：`-align`、`-y`/`--yes`。

示例：

```bash
powerwriter_at_cli_python --port COM23 -read -addr 0x08000000 -s 16
powerwriter_at_cli_python --port COM23 -barcode-start -code 1234567890 -addr 0x08001000
```

## 典型流程

```bash
# 1. 确认设备与工程
powerwriter_at_cli_python --port COM23 info --config
powerwriter_at_cli_python --port COM23 project-info

# 2. 在线读写
powerwriter_at_cli_python --port COM23 connect
powerwriter_at_cli_python --port COM23 status
powerwriter_at_cli_python --port COM23 id
powerwriter_at_cli_python --port COM23 read 0x08000000 256
powerwriter_at_cli_python --port COM23 erase-sector 0x08001000 4096 -y
powerwriter_at_cli_python --port COM23 write 0x08001000 app.bin --verify -y

# 3. 离线烧录
powerwriter_at_cli_python --port COM23 project-load project.pkg -y
powerwriter_at_cli_python --port COM23 offline-start -y
powerwriter_at_cli_python --port COM23 offline-status
```

## 平台差异

- 串口命名：Windows `COMx`；Linux `/dev/ttyACM*`、`/dev/ttyUSB*`；
  macOS `/dev/cu.usbmodem*`、`/dev/tty.usbmodem*`。
- `list` 与 `doctor` 的输出包含平台相关信息，因此不要求跨实现逐字节一致。
- `--image` 条码解码仅 Python 版提供。
- `[Info] Opened ...` 行的 `(C library: ...)` 后缀：Python 版显示实际加载的 bridge 动态库路径，原生实现静态链接协议核心并显示 `built-in`。
- 连接失败时的底层原因文本：Python 版使用固定的英文 AT 错误描述，C++ 版使用系统本地化文本，C# 版使用 .NET 异常文本；`Failed to connect to <port>:` 前缀与退出码 1 保持一致。
