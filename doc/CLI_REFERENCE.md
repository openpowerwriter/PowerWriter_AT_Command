# CLI 参考

四种实现（Python、Windows/Linux/macOS C++、C#）的命令、参数、输出与退出码保持一致。
本文列出四端共用的命令契约；四端均基于 `powerwriter_at_core` 协议核心实现，
发布包按语言提供 `powerwriter_at_cli`（C++）、`powerwriter_at_cli_csharp`（C#）、`powerwriter_at_cli_python`（Python）与 `powerwriter_at_gui_python`（GUI）；以下示例统一用 `powerwriter_at_cli_python` 表示任选一个 CLI，命令参数一致。

> [!IMPORTANT]
> PowerWriter AT 功能默认关闭。使用本工具前，请先打开 PowerWriter 客户端软件，进入 **设置 → 设备首选项** 开启 AT 功能。未开启时，电脑可能无法发现设备，或无法建立 AT 串口连接。

## 通用约定

```text
powerwriter_at_cli_python [全局选项] <command> [参数...]
powerwriter_at_cli_python [全局选项] extension <extension-command> [参数...]
```

- 扩展命令统一放在 `extension` 命令集下；旧的顶层扩展命令写法与 C++ 扁平参数作为兼容别名继续保留，但新脚本和文档统一使用 `extension ...`。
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
I2C 透传、目标校验值与目标动作命令的取值校验失败、设备返回的非 OK 扩展状态（包括 NACK、超时、总线错误、
不支持、忙、参数非法、动作失败等）以及设备未实现扩展等情况同样属于执行失败，返回 1。

协议错误在终端、GUI 消息框与 Web 消息通知中统一按 `[XXXX] ： 错误描述` 输出，
其中 `XXXX` 为至少 4 位大写十六进制错误码，`错误描述` 与 `powerwriter_at_error_text()` 一致；
原有错误码、API 返回值与退出码保持不变。例如 I2C 地址 NACK：

```text
[Error] [0BBD] ： I2C slave address was not acknowledged (NACK) (i2c write failed)
```

### 测试传输

`--port tcp://127.0.0.1:19000` 连接设备模拟器。该传输只改变字节搬运方式，
帧处理仍由协议核心完成，用于无硬件测试与四端对拍。模拟器默认启用 I2C 扩展并内置 0x49 瑞萨从机，
可用场景 JSON 添加标准寄存器从机（见 [测试指南](TESTING.md)）。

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
| `project-info` | — | 查询工程状态、大小与 CRC32；新固件额外显示工程名、回读状态、选项字节校验值、固件数量、总校验值及每条固件信息 |
| `project-load` | `FILE`；`--name`、`--password`、`--name-encoding auto\|gbk\|utf-8`、`-y` | 加载离线工程 |
| `project-disable` | `-y` | 禁用工程 |
| `offline-start` | `-y` | 启动离线烧录 |
| `offline-status` | — | 查询一次离线状态 |
| `project-switch` | `NAME`；`--password`、`--reload`、`--name-encoding` | 切换工程 |

> 条码启动已归类到扩展命令集，使用 `extension offline-start-with-barcode`（别名 `extension barcode-start`），详见下文“扩展命令集”。原有顶层写法仍兼容。

## 广播与工厂测试

| 命令 | 参数 | 说明 |
| --- | --- | --- |
| `broadcast` | `DATA`；`--hex`、`--dir cdc2uart\|uart2cdc`、`--keep-frame`、`--wait-rsp`、`--timeout MS` | 发送广播 |
| `factory-sram` | `--timeout MS` | 运行工厂 SRAM 固件 |
| `factory-flash` | `--timeout MS` | 运行工厂 Flash 固件 |
| `benchmark` | `--destructive`、`-y`、`--project FILE`、`--project-name NAME` | 示例工作流 |

`benchmark` 默认运行安全步骤（信息、连接、芯片 ID、内存读取）；`--destructive`
执行完整流程（擦除、写入、OptionByte、离线工程）。

## 扩展命令集（extension）

特定芯片/定制固件和扩展场景的命令统一收在 `extension` 命令集中，与标准命令分开管理和查看：

```bash
powerwriter_at_cli_python --port COM23 extension <extension-command> [参数...]
```

| 扩展子命令 | 说明 |
| --- | --- |
| `extension i2c-write` | I2C 透传写（扩展命令 501/502；仅特定芯片/设备固件支持） |
| `extension i2c-read` | I2C 透传读（扩展命令 501/502；仅特定芯片/设备固件支持） |
| `extension target-checksum` | 读取目标芯片 4 字节校验值（扩展命令 503/504；仅特定芯片/设备固件支持） |
| `extension power-on-reset` | 执行板级 PowerOnReset 动作（扩展命令 505/506；仅特定芯片/设备固件支持） |
| `extension enter-test-mode` | 让目标进入测试模式（扩展命令 507/508；仅特定芯片/设备固件支持） |
| `extension bus-recover` | 恢复目标总线，默认 I2C（扩展命令 509/510；仅特定芯片/设备固件支持） |
| `extension offline-start-with-barcode`（别名 `extension barcode-start`） | 带条码启动离线烧录（条码扩展场景） |

- `powerwriter_at_cli_python extension --help` 显示扩展命令列表及 I2C/目标校验值/目标动作扩展警告。
- 各子命令的参数与原来的顶层命令完全一致；可运行 `extension <extension-command> --help` 查看详细帮助，下文也分别列出。
- 全局连接选项（`--port`、`--baud`、`--encrypt*`、`--debug`、`--quiet`）可放在 `extension` 之前或扩展子命令之后，例如：
  `powerwriter_at_cli_python --port COM23 extension target-checksum`。

**兼容性**：

- 旧的顶层写法 `i2c-write`、`i2c-read`、`target-checksum`、`power-on-reset`、`enter-test-mode`、`bus-recover`、`offline-start-with-barcode`、`barcode-start` 继续被接受，便于已有脚本平滑迁移；顶层 `--help` 只在单独的“Extension commands”分组中显示扩展命令。
- C++ 扁平风格参数 `-i2c-write`、`-i2c-read`、`-target-checksum`、`-barcode-start` 继续被接受；`-help` 中同样将其归类为扩展命令兼容扁平别名。目标动作三条命令无历史扁平别名，统一使用 `extension ...` 或对应子命令写法。
- 推荐新脚本统一使用 `extension ...` 形式。

### 条码启动参数

`extension offline-start-with-barcode`（别名 `extension barcode-start`；旧顶层写法 `offline-start-with-barcode` / `barcode-start`）参数：

- `--code` 或 `--image`（二选一，必填）：条码文本内容，或从二维码/条码图片解码（`--image` 仅 Python 版支持，依赖 OpenCV 解码；其余实现会明确提示该限制）。
- `--type`：`string-little`、`string-big`、`bcd8421-compressed-little`、
  `bcd8421-compressed-big`、`bcd8421-uncompressed-little`、
  `bcd8421-uncompressed-big`、`decimal-little`、`decimal-big`、
  `hexadecimal-little`、`hexadecimal-big`、`four-char-big`，或数值 0–10。
- `--program`：`program-only`（0）或 `with-offline`（1，默认）。
- `--address` 为必填；不得写入中断向量表地址（`0x08000000` 起 256 字节）。
- `--align`、`--align-to BYTES`（默认 4）、`--padding BYTE`（默认 0xFF）、`-y`。

```bash
# 带条码启动离线烧录（使用地址前请确认目标存储布局）
powerwriter_at_cli_python --port COM23 extension offline-start-with-barcode --code 1234567890 --address 0x08001000 -y

# 别名与图片解码（图片解码仅 Python 版）
powerwriter_at_cli_python --port COM23 extension barcode-start --code 1234567890 --address 0x08001000 -y
powerwriter_at_cli_python --port COM23 extension offline-start-with-barcode --image qr.png --address 0x08001000 -y
```

## 扩展命令：I2C 透传（extension i2c-write / extension i2c-read）

> [!WARNING]
> I2C 透传为扩展命令，仅特定定制固件与特定定制芯片可用，不保证所有芯片/设备都支持，使用前请与技术支持确认。

I2C 子命令的帮助/执行提示包含以下英文扩展警告：

```text
Extension command for specific chips only. I2C pass-through is available only on PowerWriter devices with specific custom firmware for specific custom chips; confirm support with technical support before use. It is not guaranteed on all devices.
```

| 命令 | 参数 | 说明 |
| --- | --- | --- |
| `i2c-write` | 见下表 | 向 I2C 从机发起一次写事务（扩展命令 501/502） |
| `i2c-read` | 见下表 | 向 I2C 从机发起一次读事务（扩展命令 501/502） |

> 访问地址前缀是紧跟从机地址之后发送的可选 0..4 字节前缀，可表示寄存器地址、命令码或存储器地址等，读事务与写事务均适用。
> 兼容别名：`--register` 等价于 `--access-address`，`--register-length` 等价于 `--access-address-length`；C++ 扁平参数 `-register`、`-reglen` 分别等价于 `-access-address`、`-access-address-length`。

`i2c-write` 选项：

| 选项 | 默认值 | 说明 |
| --- | --- | --- |
| `--slave ADDRESS` | 必填 | 从机地址（未左移）；7 位 `0x00`..`0x7F`，10 位 `0x000`..`0x3FF`（配 `--ten-bit`） |
| `--access-address ADDRESS` | `0` | 访问地址前缀值；`--access-address-length 0` 时忽略 |
| `--access-address-length N` | `1` | 访问地址前缀字节数 `0`..`4`；前缀按大端（MSB 在前）发送；`0` 不发送前缀 |
| `--ten-bit` | 关 | 使用 10 位从机地址 |
| `--data HEX` | 无 | 内联十六进制写数据（如 `DEADBEEF`） |
| `-f`, `--data-file FILE` | 无 | 从二进制文件读取写数据；与 `--data` 互斥 |
| `--length N` | 全部输入 | 实际写入字节数 `0`..`256`，默认写入全部输入，且不得大于输入长度 |
| `--clock KHZ` | `100` | 请求 SCL 频率（kHz）；默认 100，最大 3400；填 `0` 使用设备默认值 |
| `--timeout MS` | `1000` | 设备总线超时（ms）；默认 1000，最大 60000；填 `0` 使用设备默认值 |
| `--index N` | `0` | 设备侧辅助索引，取值 `0`..`0xFFFFFFFF`；仅传给 PowerWriter 设备固件（例如一对多烧录器的通道号），**不发送到 I2C 从机**；其它固件可自用或忽略 |

- `--data` 与 `-f/--data-file` 均未提供时：写数据为空。配合默认 `--access-address-length 1` 是**仅写访问地址前缀**；
  配合 `--access-address-length 0` 是**地址探测**（只检查从机是否应答地址）。
- `i2c-write` 不需要 `-y` 确认（写操作直接作用于 I2C 总线并立即生效，无额外提示）。
- `--index` 是设备侧不透明参数（默认 0），不会出现在 I2C 总线数据中，也不影响耗时/错误计数；具体设备固件可把它
  用作通道索引或其它用途，也可忽略；若固件按其策略拒绝该 index 取值，会返回 `InvalidParameter` 或 `NotSupported`。
- 成功输出（`clock`、`timeout` 为生效值：0 会替换为默认值 100/1000；`access-address-length 0` 时 `access-address=0x0`）：

```text
I2C write complete: slave=0x%X, access-address=0x%X, access-address-length=%d, data=%d byte(s), clock=%u kHz, timeout=%u ms, index=%u
```

`i2c-read` 选项：

| 选项 | 默认值 | 说明 |
| --- | --- | --- |
| `--slave ADDRESS` | 必填 | 从机地址（未左移）；7 位 `0x00`..`0x7F`，10 位 `0x000`..`0x3FF`（配 `--ten-bit`） |
| `--access-address ADDRESS` | `0` | 访问地址前缀值；`--access-address-length 0` 时忽略 |
| `--access-address-length N` | `1` | 访问地址前缀字节数 `0`..`4`；前缀按大端发送；`0` 不发送前缀（直接读） |
| `--ten-bit` | 关 | 使用 10 位从机地址 |
| `--length N` | 必填 | 读取字节数 `1`..`256` |
| `--no-repeated-start` | 关 | 读阶段使用 STOP + START；默认在写阶段（如访问地址前缀）后使用 Repeated START |
| `--clock KHZ` | `100` | 请求 SCL 频率（kHz）；默认 100，最大 3400；填 `0` 使用设备默认值 |
| `--timeout MS` | `1000` | 设备总线超时（ms）；默认 1000，最大 60000；填 `0` 使用设备默认值 |
| `--index N` | `0` | 设备侧辅助索引 `0`..`0xFFFFFFFF`；仅传给 PowerWriter 设备固件（例如通道号），**不发送到 I2C 从机**；其它固件可自用或忽略 |
| `-o`, `--output FILE` | 无 | 将读数据保存为二进制文件；未指定时在标准输出打印十六进制转储（基址 0） |

- 默认使用 Repeated START；`--no-repeated-start` 改为 STOP + 新 START（访问地址前缀已写入后切换读方向时）。
  当 `--access-address-length 0` 为直接读时没有写阶段，Repeated START 标志不产生作用。
- `--index` 语义与 `i2c-write` 相同：设备侧辅助参数，不进入 I2C 总线字节流。
- 指定 `-o/--output FILE` 时成功输出：`Saved %d bytes to %s`；否则输出以 0 为基址的 `hexdump(data)`。
- 写/读数据单次上限均为 256 字节（写阶段总线最多 4 字节前缀 + 256 字节数据）；**不自动分包**，
  超过 256 字节的连续传输请在应用中拆成多次调用。

参数校验与错误：

- 参数解析错误（缺少 `--slave` / `--length`、`--data` 与 `-f` 同时给出、未知选项、缺少选项值、非法数值等）
  返回退出码 2；运行期取值校验（地址越界、`access-address-length` 不在 0..4、访问地址值超出前缀长度、
  `length` 越界、`clock` > 3400、`timeout` > 60000、`index` 不在 `0..0xFFFFFFFF`、读/写数据文件错误）
  与设备/I2C 状态错误返回退出码 1。`--index` 越界时的错误消息为 `I2C index must be 0..0xFFFFFFFF`。
- 设备返回的错误状态（地址 NACK、访问地址 NACK、数据 NACK、超时、总线错误、仲裁丢失、不支持、忙、
  参数非法）与主机侧错误（设备未实现扩展 501、响应畸形、传输错误等）都会输出错误信息并以退出码 1 结束。
- 仅特定设备/固件支持本扩展；未实现扩展的设备通常回复 `ATCmdStatusError(43)`，CLI 报告不支持。

常用示例：

```bash
# 单次访问地址写（写 1 字节数据）
powerwriter_at_cli_python --port COM23 extension i2c-write --slave 0x50 --access-address 0x10 --data A5

# 连续写（2 字节访问地址前缀 0x1234 按 0x12、0x34 发送）
powerwriter_at_cli_python --port COM23 extension i2c-write --slave 0x50 \
  --access-address 0x1234 --access-address-length 2 --data DEADBEEF

# 访问地址读 / 连续读（默认 Repeated START）
powerwriter_at_cli_python --port COM23 extension i2c-read --slave 0x50 --access-address 0x10 --length 4

# 仅写访问地址前缀（无写数据），随后直接读复用指针
powerwriter_at_cli_python --port COM23 extension i2c-write --slave 0x50 --access-address 0x10
powerwriter_at_cli_python --port COM23 extension i2c-read --slave 0x50 --access-address-length 0 --length 4

# 地址探测（不写访问地址也不写数据）
powerwriter_at_cli_python --port COM23 extension i2c-write --slave 0x50 --access-address-length 0

# 直接原始写 / 直接读（无访问地址前缀）
powerwriter_at_cli_python --port COM23 extension i2c-write --slave 0x50 --access-address-length 0 --data 0102
powerwriter_at_cli_python --port COM23 extension i2c-read --slave 0x50 --access-address-length 0 --length 8

# Repeated START 与 STOP + START 对比
powerwriter_at_cli_python --port COM23 extension i2c-read --slave 0x50 --access-address 0x10 --length 4
powerwriter_at_cli_python --port COM23 extension i2c-read --slave 0x50 --access-address 0x10 --length 4 --no-repeated-start

# 10 位从机地址
powerwriter_at_cli_python --port COM23 extension i2c-write --slave 0x2A5 --ten-bit --data 01
powerwriter_at_cli_python --port COM23 extension i2c-read --slave 0x2A5 --ten-bit --access-address 0x00 --length 2

# 写数据来自二进制文件，只写入前 16 字节；并指定时钟与超时
powerwriter_at_cli_python --port COM23 extension i2c-write --slave 0x50 --access-address 0x20 \
  -f payload.bin --length 16 --clock 400 --timeout 2000

# 读数据保存到二进制文件（不加 -o 时在终端打印十六进制转储）
powerwriter_at_cli_python --port COM23 extension i2c-read --slave 0x50 --access-address 0x20 --length 16 -o readback.bin

# 设备侧辅助索引（例如一对多烧录器的通道 2）；仅传给设备，不发送到 I2C 从机
powerwriter_at_cli_python --port COM23 extension i2c-write --slave 0x50 --access-address 0x10 --data A5 --index 2
powerwriter_at_cli_python --port COM23 extension i2c-read --slave 0x50 --access-address 0x10 --length 4 --index 2
powerwriter_at_cli_python --port COM23 extension i2c-write --slave 0x50 --access-address 0x10 --data A5 --index 0xFFFFFFFF
```

瑞萨（RRW30100）寄存器/OTP 流程示例（仅作协议用法示意，从机地址 0x49；实际电压/时序由板级流程保证）：

```bash
# 解锁 OTP：0x31=0x3E，0x32=0x59
powerwriter_at_cli_python --port COM23 extension i2c-write --slave 0x49 --access-address 0x31 --data 3E
powerwriter_at_cli_python --port COM23 extension i2c-write --slave 0x49 --access-address 0x32 --data 59

# 字节模式写入单个 OTP 字节：0x46=0x10；地址写 0x44(低)/0x45(高)；数据写 0x40；状态 0x33，FIFO 0x37
powerwriter_at_cli_python --port COM23 extension i2c-write --slave 0x49 --access-address 0x46 --data 10
powerwriter_at_cli_python --port COM23 extension i2c-write --slave 0x49 --access-address 0x44 --data 0000
powerwriter_at_cli_python --port COM23 extension i2c-write --slave 0x49 --access-address 0x40 --data 5A
powerwriter_at_cli_python --port COM23 extension i2c-read  --slave 0x49 --access-address 0x33 --length 1
powerwriter_at_cli_python --port COM23 extension i2c-read  --slave 0x49 --access-address 0x37 --length 1

# OTP 读字：向 0x44..0x46 写字地址低/高与 0x20，再从 0x40 读 4 字节
powerwriter_at_cli_python --port COM23 extension i2c-write --slave 0x49 --access-address 0x44 --data 000020
powerwriter_at_cli_python --port COM23 extension i2c-read  --slave 0x49 --access-address 0x40 --length 4

# RAM 模式：长度-1 写 0x36(高)/0x37(低)，0x46=0xE0，4 字节字写 0x40..0x43；状态 0x48（bit7 分块/bit6 完成）
powerwriter_at_cli_python --port COM23 extension i2c-write --slave 0x49 --access-address 0x36 --data 00
powerwriter_at_cli_python --port COM23 extension i2c-write --slave 0x49 --access-address 0x37 --data 0F
powerwriter_at_cli_python --port COM23 extension i2c-write --slave 0x49 --access-address 0x46 --data E0
powerwriter_at_cli_python --port COM23 extension i2c-write --slave 0x49 --access-address 0x40 --data 10203040
powerwriter_at_cli_python --port COM23 extension i2c-read  --slave 0x49 --access-address 0x48 --length 1

# CRC 校验：0x46=0xA0 后轮询 0x46（0xA6 成功 / 0xA4 失败），CRC 寄存器 0x52..0x55
powerwriter_at_cli_python --port COM23 extension i2c-write --slave 0x49 --access-address 0x46 --data A0
powerwriter_at_cli_python --port COM23 extension i2c-read  --slave 0x49 --access-address 0x46 --length 1
powerwriter_at_cli_python --port COM23 extension i2c-read  --slave 0x49 --access-address 0x52 --length 4
```

说明：RAM 模式每次最多 2048 字节分块；OTP 总长 16324 字节（含 CRC32），其后为 19 字节 FUSE 区
（地址 16324）。示例中的命令只表达寄存器读写顺序，实际工程需要按芯片手册轮询状态并配合板级高压/时序控制。

## 扩展命令：目标校验值读取（extension target-checksum）

> [!WARNING]
> 目标校验值读取为扩展命令，仅特定定制固件与特定定制芯片可用，不保证所有芯片/设备都支持，使用前请与技术支持确认。

`extension target-checksum`（兼容旧写法 `target-checksum`）通过设备扩展命令 `ATCmdReadTargetChecksum`（503）/`ATCmdRspTargetChecksum`（504）
读取目标芯片的 **4 字节校验值**。校验值算法/来源由设备固件与目标芯片约定（例如 CRC32 或厂商自定义校验和）。

| 选项 | 默认值 | 说明 |
| --- | --- | --- |
| `--timeout MS` | `3000` | 设备侧操作超时（ms），范围 `0`..`120000`；默认 3000 ms，填 `0` 使用设备默认值（3000 ms）；最大 120000 ms（2 分钟），可调 |
| `--index N` | `0` | 设备侧辅助/通道索引，取值 `0`..`0xFFFFFFFF`；仅传给 PowerWriter 设备固件（例如一对多烧录器的通道号），**不发送到目标芯片**；其它固件可自用或忽略 |

- 有效超时 = `--timeout` 非 0 时为其值，否则为 3000 ms；主机等待响应时间为 `5000 + 有效超时` ms
  （默认 8000 ms，最大 125000 ms）。
- 成功输出（`timeout` 为生效值）：

```text
Target checksum complete: 0x%08X, timeout=%u ms, index=%u
```

- 校验值按 4 字节无符号整数显示为 8 位大写十六进制（例如 `0xA1B2C3D4`）；协议承载为小端 uint32，
  响应不包含 index。
- `--index` 越界提示 `Target checksum index must be 0..0xFFFFFFFF`；`--timeout` 越界提示
  `Target checksum timeout must be 0..120000 ms`，均不发送命令并以退出码 1 结束。
- 设备返回的失败状态（`InvalidParameter`、`Timeout`、`Busy`、`NotSupported`、`Failed`）与主机侧错误
  （旧固件未实现 503、响应畸形、传输错误等）会输出错误信息并以退出码 1 结束。
- 仅特定设备/固件支持本扩展；未实现扩展的设备通常回复 `ATCmdStatusError(43)`，CLI 报告不支持。

示例：

```bash
# 使用默认超时 3000 ms、默认 index 0
powerwriter_at_cli_python --port COM23 extension target-checksum

# 指定设备侧超时 4500 ms 与通道索引 42
powerwriter_at_cli_python --port COM23 extension target-checksum --timeout 4500 --index 0x2A

# 使用设备默认超时（0）与最大 index
powerwriter_at_cli_python --port COM23 extension target-checksum --timeout 0 --index 0xFFFFFFFF

# C++ 扁平参数等价写法
powerwriter_at_cli_python --port COM23 -target-checksum -t 5000 -index 7
```

## 扩展命令：目标动作（extension power-on-reset / extension enter-test-mode / extension bus-recover）

> [!WARNING]
> 目标动作为扩展命令，仅特定定制固件与特定定制芯片可用，不保证所有芯片/设备都支持，使用前请与技术支持确认。

目标动作提供通用、板级的基础动作，配合 `extension i2c-write` / `extension i2c-read` 与
`extension target-checksum` 可经 AT 接口完成定制适配芯片的上电复位、测试模式、总线恢复、数据读写与校验。
命令不包含芯片相关寄存器序列。

| 命令 | 动作 | 协议命令 |
| --- | --- | --- |
| `extension power-on-reset` | 执行板级 PowerOnReset 时序 | 505/506 |
| `extension enter-test-mode` | 进入测试模式 | 507/508 |
| `extension bus-recover` | 恢复总线（默认 I2C） | 509/510 |

通用选项（三条命令均支持）：

| 选项 | 默认值 | 说明 |
| --- | --- | --- |
| `--timeout MS` | `3000` | 设备侧动作超时（ms），范围 `0`..`120000`；默认 3000 ms，填 `0` 使用设备默认值（3000 ms） |
| `--index N` | `0` | 设备侧辅助/通道索引，取值 `0`..`0xFFFFFFFF`；仅传给 PowerWriter 设备固件，**不发送到目标芯片**，响应不回显 |

动作专属选项：

| 命令 | 选项 | 默认值 | 说明 |
| --- | --- | --- | --- |
| `enter-test-mode` | `--mode N` | `0` | 设备定义测试模式，`0`..`0xFFFFFFFF`；`0` 表示固件默认测试模式 |
| `bus-recover` | `--bus N` | `0` | 设备定义总线，`0`..`0xFFFFFFFF`；`0` 表示默认 I2C 总线 |
| `bus-recover` | `--scl-pulses N` | `9` | SCL 脉冲数 `0`..`255`；`0` 使用设备默认值（9） |

- 有效超时 = `--timeout` 非 0 时为其值，否则为 3000 ms；主机等待响应时间为 `5000 + 有效超时` ms
  （默认 8000 ms，最大 125000 ms）。
- 成功输出（`timeout`、`scl-pulses` 为生效值）：

```text
PowerOnReset complete: timeout=%u ms, index=%u
Enter test mode complete: mode=%u, timeout=%u ms, index=%u
Bus recover complete: bus=%u, scl-pulses=%u, timeout=%u ms, index=%u
```

- 本地校验失败提示（均不发送命令，退出码 1）：
  - `PowerOnReset timeout must be 0..120000 ms` / `PowerOnReset index must be 0..0xFFFFFFFF`
  - `Enter test mode timeout must be 0..120000 ms` / `Enter test mode index must be 0..0xFFFFFFFF` / `Enter test mode mode must be 0..0xFFFFFFFF`
  - `Bus recover timeout must be 0..120000 ms` / `Bus recover index must be 0..0xFFFFFFFF` / `Bus recover bus must be 0..0xFFFFFFFF` / `Bus recover SCL pulses must be 0..255`
- 设备返回的失败状态（`InvalidParameter`、`Timeout`、`Busy`、`NotSupported`、`Failed`）与主机侧错误
  （旧固件未实现、响应畸形、传输错误等）输出错误信息并以退出码 1 结束；失败详情通过 `action_status` 暴露给 API 调用方。

示例：

```bash
# PowerOnReset（默认超时 3000 ms，index 0）
powerwriter_at_cli_python --port COM23 extension power-on-reset

# 指定超时、index、测试模式与总线恢复参数
powerwriter_at_cli_python --port COM23 extension power-on-reset --timeout 4500 --index 0x2A
powerwriter_at_cli_python --port COM23 extension enter-test-mode --timeout 3000 --index 0 --mode 5
powerwriter_at_cli_python --port COM23 extension bus-recover --timeout 3000 --index 0 --bus 0 --scl-pulses 9

# 也可直接使用子命令写法（兼容旧脚本）
powerwriter_at_cli_python --port COM23 power-on-reset --timeout 3000
```

典型组合（主机按流程依次调用，具体寄存器序列按芯片手册编写）：

```bash
powerwriter_at_cli_python --port COM23 extension power-on-reset --index 0
powerwriter_at_cli_python --port COM23 extension bus-recover --index 0 --scl-pulses 9
powerwriter_at_cli_python --port COM23 extension i2c-write --slave 0x49 --access-address 0x31 --data 3E
powerwriter_at_cli_python --port COM23 extension i2c-read  --slave 0x49 --access-address 0x33 --length 1
powerwriter_at_cli_python --port COM23 extension target-checksum --timeout 3000 --index 0
powerwriter_at_cli_python --port COM23 extension enter-test-mode --mode 0 --index 0
```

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
| `-start`、`-offline-status` | 离线烧录 |
| `-factory-sram-fw -t MS`、`-factory-flash-fw -t MS` | 工厂测试 |
| `-bcst -data TEXT \| -f FILE -dir usbtouart\|uarttousb [-kf B] [-wtrsp B] [-t MS]` | 广播 |
| `-i2c-write -slave N [-access-address N] [-access-address-length N] [-tenbit] [-data HEX \| -f FILE] [-len N] [-clock KHZ] [-t MS] [-index N]` | I2C 写（扩展命令兼容扁平别名；新写法 `extension i2c-write`） |
| `-i2c-read -slave N -s LENGTH [-access-address N] [-access-address-length N] [-tenbit] [-no-rs] [-clock KHZ] [-t MS] [-index N] [-o FILE]` | I2C 读（扩展命令兼容扁平别名；新写法 `extension i2c-read`） |
| `-target-checksum [-t MS] [-index N]` | 读取目标芯片 4 字节校验值（扩展命令兼容扁平别名；新写法 `extension target-checksum`；`-t` 默认 3000，最大 120000，填 0 使用设备默认值） |
| `-barcode-start -code CODE \| -image FILE -addr ADDR ...` | 带条码启动离线烧录（扩展命令兼容扁平别名；新写法 `extension offline-start-with-barcode`） |
| `-sleep -t MS` | 主机等待 |
| `-scan` | 仅扫描 PowerWriter |
| `-help`、`-h` | 扁平参数帮助 |

值参数：`-f`、`-pwd`、`-b`、`-type`、`-addr`、`-s`、`-t`、`-data`、`-dir`、
`-kf`、`-wtrsp`、`-fw-num`、`-mode`、`-code`、`-image`、`-barcode-type`、
`-program`、`-align-to`、`-padding`、`-slave`、`-access-address`、`-access-address-length`、`-len`、`-clock`、`-o`、`-index`（兼容别名：`-register`、`-reglen`）；
开关参数：`-align`、`-y`/`--yes`、`-tenbit`、`-no-rs`。

扁平风格中的扩展参数与 `extension ...` 子命令等价（`-access-address` 对应 `--access-address`，`-access-address-length` 对应 `--access-address-length`，兼容别名 `-register`、`-reglen`；`-len` 对应 `--length`，`-t` 对应 `--timeout`（默认 1000，填 0 使用设备默认值），`-clock` 默认 100，
`-no-rs` 对应 `--no-repeated-start`，`-index` 对应 `--index`），同样受扩展命令限制与警告约束：

```bash
powerwriter_at_cli_python --port COM23 -i2c-write -slave 0x50 -access-address 0x10 -data A5
powerwriter_at_cli_python --port COM23 -i2c-read -slave 0x50 -access-address 0x10 -s 4 -o readback.bin
powerwriter_at_cli_python --port COM23 -i2c-write -slave 0x50 -access-address 0x10 -data A5 -index 2
powerwriter_at_cli_python --port COM23 -i2c-read -slave 0x50 -access-address 0x10 -s 4 -index 2
powerwriter_at_cli_python --port COM23 -target-checksum -t 5000 -index 2
```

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
