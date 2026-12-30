# PowerWriter AT Commander（Python 版）用户手册

> [!IMPORTANT]
> PowerWriter AT 功能默认关闭。使用本工具前，请先打开 PowerWriter 客户端软件，进入 **设置 → 设备首选项** 开启 AT 功能。未开启时，电脑可能无法发现设备，或无法建立 AT 串口连接。

> [!WARNING]
> I2C 透传为扩展命令，仅特定定制固件与特定定制芯片可用，不保证所有芯片/设备都支持，使用前请与技术支持确认。
>
> 目标校验值读取为扩展命令，仅特定定制固件与特定定制芯片可用，不保证所有芯片/设备都支持，使用前请与技术支持确认。
>
> 目标动作（PowerOnReset / EnterTestMode / BusRecover）为扩展命令，仅特定定制固件与特定定制芯片可用，不保证所有芯片/设备都支持，使用前请与技术支持确认。

> 适用版本 1.0.0。Windows / Linux / macOS 原生 C++ CLI 与 C# CLI 的命令行为与本手册一致；
> 平台差异与构建方式见各目录 README 与 [CLI 参考](../../../doc/CLI_REFERENCE.md)。

## 1. 功能概览

- **命令行**：子命令风格与 C++ 扁平参数风格，覆盖信息查询、配置、在线读写擦除、
  OptionByte、复位、离线工程、广播、工厂测试与示例流程；扩展命令统一归入 `extension` 命令集。
- **图形界面**：设备信息、设备配置、在线操作、脱机编程、**扩展 / Extensions**（子页：I2C 透传、目标校验值、扩展动作、条码启动）、广播、示例流程与日志。
- **I2C 透传（扩展命令）**：命令行 `extension i2c-write` / `extension i2c-read`（兼容旧写法 `i2c-write` / `i2c-read`）与 GUI **扩展 → I2C 透传** 页支持标准 I2C 读写透传；
  仅特定芯片/设备固件可用，使用前请与技术支持确认。
- **目标校验值读取（扩展命令）**：命令行 `extension target-checksum`（兼容旧写法 `target-checksum` / `-target-checksum`）与 GUI **扩展 → 目标校验值** 页
  读取目标芯片 4 字节校验值，支持可调超时（默认 3000 ms，最大 120000 ms）与设备侧 Index；仅特定芯片/设备固件可用。
- **目标动作（扩展命令）**：命令行 `extension power-on-reset`、`extension enter-test-mode`、`extension bus-recover` 与 GUI **扩展 → 扩展动作** 页
  提供板级 PowerOnReset、进入测试模式与总线恢复；可与 I2C 透传、目标校验值命令组合完成定制适配芯片的在线烧录、数据读取与校验；仅特定芯片/设备固件可用。
- **条码启动（扩展场景）**：命令行 `extension offline-start-with-barcode`（别名 `extension barcode-start`；旧写法仍兼容）与 GUI **扩展 → 条码启动** 子页带条码启动离线烧录。
- **协议核心**：统一由 C 核心实现帧、CRC32、AES128-CBC、超时与响应校验。
- **加密会话**：支持 `--encrypt` 与自定义密钥/IV。
- **测试传输**：`--port tcp://host:port` 可连接设备模拟器，无需硬件。

## 2. 文件与产物

| 路径 | 说明 |
| --- | --- |
| `powerwriter_at_cli.py` | 命令行入口 |
| `powerwriter_at_gui.py` | 图形界面入口 |
| `powerwriter_at/` | Python 包：客户端、ffi、串口、模型、i18n |
| `csrc/` | bridge 源码（经 CMake 编译为动态库） |
| `tools/` | 模拟器、golden 采集/校验、对拍与批量测试 |
| `tests/` | 单元测试 |
| `docs/` | 本手册与图片资源 |
| `i18n/` | GUI 语言资源 |
| `assets/` | 演示工程 |
| `lib/<platform>/<arch>/` | bridge 动态库（构建产物） |
| `build/`、`dist/` | 构建与打包产物 |

## 3. 使用前准备

1. 在设备首选项中开启 AT 模式。
2. 使用 USB 连接 PowerWriter；Linux 下串口通常为 `/dev/ttyACM*` 或 `/dev/ttyUSB*`，
   macOS 下为 `/dev/cu.usbmodem*`，Windows 下为 `COMx`。
3. Linux 用户需具备串口读写权限（通常加入 `dialout` 组）。
4. 在线操作与离线编程前，设备中应已存在与目标芯片匹配的有效离线工程；
   `project-info` 显示 `valid` 后再执行。
5. 工程名编码：PWX1 使用 UTF-8，PW200/PW300 使用 GB2312/GBK；命令行默认 `auto`，
   也可用 `--name-encoding` 显式指定。

## 4. 命令行版本

### 4.1 帮助和版本

```bash
python powerwriter_at_cli.py --help            # 子命令帮助
python powerwriter_at_cli.py info --help       # 单个命令帮助
python powerwriter_at_cli.py -help             # C++ 扁平参数帮助
python powerwriter_at_cli.py -V                # 版本
```

### 4.2 全局选项

| 选项 | 说明 |
| --- | --- |
| `--port PORT` | 串口名或 `tcp://host:port` |
| `--baud BAUD` | AT 波特率，默认 9600 |
| `--encrypt` | 启用 AES128-CBC |
| `--encrypt-key HEX` | 16 字节密钥（32 位十六进制） |
| `--encrypt-iv HEX` | 16 字节 IV |
| `--debug` / `--quiet` | 调试日志 / 抑制 `[Info]` |
| `-V`, `--version` | 显示版本 |
| `-h`, `--help` | 显示帮助 |

`-y` / `--yes` 不是全局选项，只属于 write、erase、erase-sector、ob-write-*、project-load、project-disable、offline-start、offline-start-with-barcode 和 benchmark 等破坏性命令，需写在对应子命令之后，例如 `write 0x08000000 app.bin -y`。

加密会话示例：

```bash
python powerwriter_at_cli.py --encrypt \
  --encrypt-key 00112233445566778899AABBCCDDEEFF \
  --encrypt-iv 0102030405060708090A0B0C0D0E0F10 \
  --port COM23 info
```

### 4.3 查找设备

```bash
python powerwriter_at_cli.py list
python powerwriter_at_cli.py list --powerwriter
```

未指定 `--port` 时，若仅检测到一个 PowerWriter 设备则自动使用；存在多个设备时会
提示并退出（退出码 2）。

### 4.4 子命令

| 分组 | 命令 |
| --- | --- |
| 系统 | `list`、`doctor`、`about`、`guide`、`info`、`config-get`、`config-set`、`set-baud` |
| 在线 | `connect`、`status`、`id`、`read`、`write`、`write-prepare`、`erase`、`erase-sector`、`ob-read`、`ob-write-vendor`、`ob-write-user`、`reset` |
| 离线 | `project-info`、`project-load`、`project-disable`、`offline-start`、`offline-status`、`project-switch` |
| 其它 | `broadcast`、`factory-sram`、`factory-flash`、`benchmark` |
| 扩展命令集 | `extension i2c-write`、`extension i2c-read`（见 4.9 节）、`extension target-checksum`（见 4.10 节）、`extension power-on-reset` / `extension enter-test-mode` / `extension bus-recover`（见 4.11 节）、`extension offline-start-with-barcode`（别名 `extension barcode-start`）；仅特定芯片/设备或扩展场景使用 |

完整参数、默认值与取值见 [CLI 参考](../../../doc/CLI_REFERENCE.md)。旧顶层写法 `i2c-write`、`i2c-read`、`target-checksum`、`power-on-reset`、`enter-test-mode`、`bus-recover`、`offline-start-with-barcode`、`barcode-start` 与 C++ 扁平参数继续作为兼容别名保留；`extension --help` 单独列出扩展命令组及警告。

常用示例：

```bash
python powerwriter_at_cli.py --port COM23 info --config
python powerwriter_at_cli.py --port COM23 connect
python powerwriter_at_cli.py --port COM23 status
python powerwriter_at_cli.py --port COM23 id
python powerwriter_at_cli.py --port COM23 read 0x08000000 256
python powerwriter_at_cli.py --port COM23 read 0x08000000 4096 -o readback.bin
python powerwriter_at_cli.py --port COM23 erase-sector 0x08001000 4096 -y
python powerwriter_at_cli.py --port COM23 write 0x08001000 app.bin --verify -y
python powerwriter_at_cli.py --port COM23 ob-read
python powerwriter_at_cli.py --port COM23 reset --type hw-core-reset
```

离线工程：

```bash
python powerwriter_at_cli.py --port COM23 project-load project.pkg -y
python powerwriter_at_cli.py --port COM23 project-info
python powerwriter_at_cli.py --port COM23 offline-start -y
python powerwriter_at_cli.py --port COM23 offline-status
python powerwriter_at_cli.py --port COM23 extension offline-start-with-barcode \
  --code 1234567890 --address 0x08001000 -y
```

`project-info` 在旧固件下输出工程状态、大小与 CRC32；新固件会额外输出工程名、回读状态、
选项字节校验值、固件数量、总校验值以及每条固件的名称、地址、大小、CRC32 和 checksum。

Python GUI 的工程信息区按每项一行显示上述元数据和每条固件；内容超过 7 行时固定显示高度并提供竖向滚动条，固件数量多或名称较长时不会撑开界面。旧固件仅显示状态、大小和 CRC32。

### 4.5 C++ 扁平参数

与子命令等价的旧式参数，适合已有脚本迁移；其中扩展命令的扁平参数（`-i2c-write`、`-i2c-read`、`-target-checksum`、`-barcode-start`）继续兼容，新脚本建议使用 `extension ...`：

```bash
python powerwriter_at_cli.py --port COM23 -info
python powerwriter_at_cli.py --port COM23 -read -addr 0x08000000 -s 16
python powerwriter_at_cli.py --port COM23 -write -addr 0x08001000 -f app.bin
python powerwriter_at_cli.py --port COM23 -prj-ld -f project.pkg
python powerwriter_at_cli.py --port COM23 -start
python powerwriter_at_cli.py --port COM23 -bcst -data hello -dir usbtouart
python powerwriter_at_cli.py --port COM23 -i2c-write -slave 0x50 -access-address 0x10 -data A5
python powerwriter_at_cli.py --port COM23 -i2c-read -slave 0x50 -access-address 0x10 -s 4
```

### 4.6 推荐流程

1. `info --config` 确认设备与目标配置。
2. `project-info` 确认离线工程有效。
3. `connect` → `status` → `id` 确认目标芯片。
4. `read` / `erase-sector` / `write --verify` 执行在线操作。
5. `project-load` → `offline-start` → `offline-status` 执行离线烧录。

### 4.7 `-setcfg` JSON 示例

```json
{
  "names": {"vendor": "STM32", "series": "STM32F0 Series", "model": "STM32F071xB"},
  "base config": {"erase": 1, "vext": 1, "clock": 1, "buzzer": true, "option byte type": 3},
  "offline config": {"limit enable": false, "limit number": 1, "auto": false,
                     "in debounce(ms)": 250, "out debounce(ms)": 250},
  "output config": {"disable power after programming": false,
                    "run target after programming": false,
                    "power on debounce(ms)": 100, "power off debounce(ms)": 100,
                    "reset pin ctrl": 3}
}
```

```bash
python powerwriter_at_cli.py --port COM23 -setcfg -f config.json
```

### 4.8 行为说明

- 退出码：0 成功；1 设备/执行/文件错误或取消；2 参数解析错误；130 中断。运行期参数语义校验（非法复位类型、读取长度不大于 0）与写入后校验失败返回 1。
- 破坏性命令在非交互环境必须提供 `-y`，否则拒绝执行。
- 进度信息输出到 stderr，结果输出到 stdout。
- `--port tcp://...` 仅用于测试与模拟器，生产环境请使用真实串口。

### 4.9 I2C 透传（扩展命令）

> [!WARNING]
> I2C 透传为扩展命令，仅特定定制固件与特定定制芯片可用，不保证所有芯片/设备都支持，使用前请与技术支持确认。

扩展命令统一位于 `extension` 命令集下：`extension i2c-write`、`extension i2c-read`、`extension target-checksum`、`extension offline-start-with-barcode`（别名 `extension barcode-start`）；运行 `extension --help` 查看扩展开关列表。旧的顶层写法与 C++ 扁平参数继续作为兼容别名保留。

`extension i2c-write` 与 `extension i2c-read`（兼容旧写法 `i2c-write` / `i2c-read`）通过设备的扩展命令 `ATCmdI2cTransfer`（501）发起一次标准 I2C 事务
（7/10 位地址、0..4 字节访问地址前缀、最多 256 字节写/读、Repeated START 或 STOP+START）。
设备固件未实现该扩展时会报告不支持（NotSupported）。完整参数契约见 [CLI 参考](../../../doc/CLI_REFERENCE.md)，
设备端实现见 [I2C 透传扩展设备端开发指南](../../../doc/I2C_PASSTHROUGH_DEVICE.md)。

**常用选项：**

| 命令 | 选项 | 说明 |
| --- | --- | --- |
| `i2c-write` | `--slave ADDR`（必填） | 从机地址（未左移）；10 位地址需加 `--ten-bit` |
| | `--access-address ADDR` / `--access-address-length N` | 访问地址前缀值（默认 0）与前缀字节数（默认 1，范围 0..4，大端发送；兼容别名 `--register` / `--register-length`） |
| | `--data HEX` 或 `-f FILE` | 内联十六进制数据或二进制文件，二选一；都不给则无数据 |
| | `--length N` | 可选，实际写入字节数（0..256，默认全部输入） |
| | `--clock KHZ` / `--timeout MS` | 默认 100 kHz / 1000 ms（填 0 使用设备默认值）；最大 3400 kHz / 60000 ms |
| | `--index N` | 设备侧辅助索引，0..0xFFFFFFFF，默认 0；仅传给 PowerWriter 设备固件，不发送到 I2C 从机 |
| `i2c-read` | `--slave ADDR`（必填） | 从机地址；10 位地址加 `--ten-bit` |
| | `--access-address ADDR` / `--access-address-length N` | 同写命令（兼容别名 `--register` / `--register-length`） |
| | `--length N`（必填） | 读取字节数 1..256 |
| | `--no-repeated-start` | 读阶段改为 STOP + START（默认 Repeated START） |
| | `-o FILE` | 保存读数据为二进制文件；不加时在终端打印十六进制转储 |
| | `--clock KHZ` / `--timeout MS` | 同写命令 |
| | `--index N` | 同写命令；设备侧辅助索引（例如一对多烧录器的通道号） |

`--index`（扁平参数 `-index`）只传给 PowerWriter 设备固件，可表示多通道烧录器的通道号或其它设备自定义用途，
不会出现在 I2C 总线数据中，也不会改变事务；设备固件不使用时可忽略（若固件策略不接受该值，可能返回参数无效/不支持）。
取值超出 0..0xFFFFFFFF 时会报错 `I2C index must be 0..0xFFFFFFFF` 并拒绝发送。

**示例：**

```bash
# 单字节写、连续写、单字节/连续读
python powerwriter_at_cli.py --port COM23 extension i2c-write --slave 0x50 --access-address 0x10 --data A5
python powerwriter_at_cli.py --port COM23 extension i2c-write --slave 0x50 \
  --access-address 0x1234 --access-address-length 2 --data DEADBEEF
python powerwriter_at_cli.py --port COM23 extension i2c-read --slave 0x50 --access-address 0x10 --length 4

# 仅写访问地址前缀（无写数据），随后直接读复用指针；地址探测
python powerwriter_at_cli.py --port COM23 extension i2c-write --slave 0x50 --access-address 0x10
python powerwriter_at_cli.py --port COM23 extension i2c-read --slave 0x50 --access-address-length 0 --length 4
python powerwriter_at_cli.py --port COM23 extension i2c-write --slave 0x50 --access-address-length 0

# 直接原始读写（无访问地址前缀）
python powerwriter_at_cli.py --port COM23 extension i2c-write --slave 0x50 --access-address-length 0 --data 0102
python powerwriter_at_cli.py --port COM23 extension i2c-read --slave 0x50 --access-address-length 0 --length 8

# Repeated START 与 STOP + START
python powerwriter_at_cli.py --port COM23 extension i2c-read --slave 0x50 --access-address 0x10 --length 4
python powerwriter_at_cli.py --port COM23 extension i2c-read --slave 0x50 --access-address 0x10 --length 4 --no-repeated-start

# 10 位地址
python powerwriter_at_cli.py --port COM23 extension i2c-write --slave 0x2A5 --ten-bit --data 01

# 二进制文件写入前 16 字节；读数据保存到文件
python powerwriter_at_cli.py --port COM23 extension i2c-write --slave 0x50 --access-address 0x20 \
  -f payload.bin --length 16 --clock 400 --timeout 2000
python powerwriter_at_cli.py --port COM23 extension i2c-read --slave 0x50 --access-address 0x20 --length 16 -o readback.bin

# 设备侧辅助索引（例如一对多烧录器的通道 2；仅传给设备，不发送到 I2C 从机）
python powerwriter_at_cli.py --port COM23 extension i2c-write --slave 0x50 --access-address 0x10 --data A5 --index 2
python powerwriter_at_cli.py --port COM23 extension i2c-read --slave 0x50 --access-address 0x10 --length 4 --index 2
python powerwriter_at_cli.py --port COM23 extension i2c-write --slave 0x50 --access-address 0x10 --data A5 -index 0xFFFFFFFF
```

**输出与限制：**

- 写成功输出：`I2C write complete: slave=0x%X, access-address=0x%X, access-address-length=%d, data=%d byte(s), clock=%u kHz, timeout=%u ms, index=%u`
  （`clock`/`timeout` 为生效值，`access-address-length` 为 0 时 `access-address=0x0`；`index` 为本次使用的设备侧索引）；
- 读取/日志同样会记录本次使用的 index；`--index` 越界时输出 `I2C index must be 0..0xFFFFFFFF`；
- 读成功：指定 `-o` 输出 `Saved %d bytes to %s`，否则打印基址为 0 的十六进制转储；
- 单次读/写最多 256 字节（写阶段含最多 4 字节前缀共 260 字节），**不自动分包**，更长的传输请在应用中拆分；
- I2C 写操作直接作用于总线并立即生效，无额外确认提示；
- 失败（参数越界、`index` 不在 0..0xFFFFFFFF、设备返回 NACK/超时/总线错误/不支持等）输出错误信息并以退出码 1 结束；
  参数解析错误（缺少必填选项、`--data` 与 `-f` 同时给出等）退出码 2。

**瑞萨 RRW30100 用法示意**（从机 0x49，仅示意寄存器顺序，实际需配合板级电压/时序）：

```bash
# 解锁：0x31=0x3E，0x32=0x59
python powerwriter_at_cli.py --port COM23 extension i2c-write --slave 0x49 --access-address 0x31 --data 3E
python powerwriter_at_cli.py --port COM23 extension i2c-write --slave 0x49 --access-address 0x32 --data 59
# 字节模式 OTP 写：0x46=0x10；地址 0x44/0x45；数据 0x40；状态 0x33，FIFO 0x37
python powerwriter_at_cli.py --port COM23 extension i2c-write --slave 0x49 --access-address 0x46 --data 10
python powerwriter_at_cli.py --port COM23 extension i2c-write --slave 0x49 --access-address 0x44 --data 0000
python powerwriter_at_cli.py --port COM23 extension i2c-write --slave 0x49 --access-address 0x40 --data 5A
python powerwriter_at_cli.py --port COM23 extension i2c-read  --slave 0x49 --access-address 0x33 --length 1
# OTP 读字：0x44..0x46 写地址低/高 + 0x20，再读 0x40 共 4 字节
python powerwriter_at_cli.py --port COM23 extension i2c-write --slave 0x49 --access-address 0x44 --data 000020
python powerwriter_at_cli.py --port COM23 extension i2c-read  --slave 0x49 --access-address 0x40 --length 4
# RAM 模式：长度-1 写 0x36/0x37，0x46=0xE0，4 字节字写 0x40..0x43，状态 0x48
python powerwriter_at_cli.py --port COM23 extension i2c-write --slave 0x49 --access-address 0x36 --data 00
python powerwriter_at_cli.py --port COM23 extension i2c-write --slave 0x49 --access-address 0x37 --data 0F
python powerwriter_at_cli.py --port COM23 extension i2c-write --slave 0x49 --access-address 0x46 --data E0
python powerwriter_at_cli.py --port COM23 extension i2c-write --slave 0x49 --access-address 0x40 --data 10203040
python powerwriter_at_cli.py --port COM23 extension i2c-read  --slave 0x49 --access-address 0x48 --length 1
# CRC 校验：0x46=0xA0，轮询 0x46 得 0xA6/0xA4，CRC 寄存器 0x52..0x55
python powerwriter_at_cli.py --port COM23 extension i2c-write --slave 0x49 --access-address 0x46 --data A0
python powerwriter_at_cli.py --port COM23 extension i2c-read  --slave 0x49 --access-address 0x46 --length 1
python powerwriter_at_cli.py --port COM23 extension i2c-read  --slave 0x49 --access-address 0x52 --length 4
```

### 4.10 目标校验值读取（扩展命令）

> [!WARNING]
> 目标校验值读取为扩展命令，仅特定定制固件与特定定制芯片可用，不保证所有芯片/设备都支持，使用前请与技术支持确认。

`extension target-checksum`（兼容旧写法 `target-checksum` / `-target-checksum`）通过设备扩展命令 `ATCmdReadTargetChecksum`（503）/`ATCmdRspTargetChecksum`（504）读取目标芯片的
**4 字节校验值**，可指定设备侧操作超时与设备侧 Index。校验值算法/来源由设备固件与目标芯片约定（例如 CRC32 或厂商自定义校验和）。
设备固件未实现该扩展时会报告不支持（NotSupported）。完整参数契约见 [CLI 参考](../../../doc/CLI_REFERENCE.md)，
设备端实现见 [目标校验值读取扩展设备端开发指南](../../../doc/TARGET_CHECKSUM_DEVICE.md)。

| 选项 | 默认值 | 说明 |
| --- | --- | --- |
| `--timeout MS` | `3000` | 设备侧操作超时（ms），范围 `0`..`120000`；默认 3000 ms，填 `0` 使用设备默认值（3000 ms）；最大 120000 ms（2 分钟），可调 |
| `--index N` | `0` | 设备侧辅助/通道索引，`0`..`0xFFFFFFFF`；仅传给 PowerWriter 设备固件（例如一对多烧录器的通道号），**不发送到目标芯片**；其它固件可自用或忽略 |

- 有效超时 = `--timeout` 非 0 时为其值，否则为 3000 ms；主机等待响应时间为 `5000 + 有效超时` ms（默认 8000 ms，最大 125000 ms）。
- 成功输出：`Target checksum complete: 0x%08X, timeout=%u ms, index=%u`（`timeout` 为生效值，`index` 为本次使用的设备侧索引）。
- 校验值以 8 位大写十六进制显示（例如 `0xA1B2C3D4`）；协议承载为小端 uint32，响应不包含 index。
- `--index` 越界输出 `Target checksum index must be 0..0xFFFFFFFF`；`--timeout` 越界输出
  `Target checksum timeout must be 0..120000 ms`；均不发送命令并以退出码 1 结束。
- 设备返回失败状态（参数无效、超时、忙、不支持、失败）或主机侧错误（旧固件未实现 503、响应畸形、传输错误等）输出错误信息并以退出码 1 结束；
  参数解析错误退出码 2。
- 旧写法：顶层 `target-checksum` 与扁平 `-target-checksum [-t MS] [-index N]` 继续兼容（`-t` 对应 `--timeout`，默认 3000，最大 120000，填 0 使用设备默认值）。

常用示例：

```bash
# 默认超时 3000 ms、默认 index 0
python powerwriter_at_cli.py --port COM23 extension target-checksum

# 指定设备侧超时 4500 ms 与通道索引 42
python powerwriter_at_cli.py --port COM23 extension target-checksum --timeout 4500 --index 0x2A

# 使用设备默认超时（0）与最大 index
python powerwriter_at_cli.py --port COM23 extension target-checksum --timeout 0 --index 0xFFFFFFFF

# C++ 扁平参数写法
python powerwriter_at_cli.py --port COM23 -target-checksum -t 5000 -index 7
```

### 4.11 目标动作（扩展命令）

> [!WARNING]
> 目标动作为扩展命令，仅特定定制固件与特定定制芯片可用，不保证所有芯片/设备都支持，使用前请与技术支持确认。

目标动作提供通用、板级的基础动作，配合 `extension i2c-write` / `extension i2c-read` 与 `extension target-checksum`
可经 AT 接口完成定制适配芯片的上电复位、进入测试模式、总线恢复、数据读写与校验；不包含任何芯片相关寄存器序列。
设备端实现见 [目标动作扩展设备端开发指南](../../../doc/TARGET_ACTION_DEVICE.md)。

| 命令 | 动作 | 协议命令 |
| --- | --- | --- |
| `extension power-on-reset` | 执行板级 PowerOnReset 时序 | 505/506 |
| `extension enter-test-mode` | 进入测试模式 | 507/508 |
| `extension bus-recover` | 恢复总线（默认 I2C） | 509/510 |

| 选项 | 默认值 | 说明 |
| --- | --- | --- |
| `--timeout MS` | `3000` | 设备侧动作超时（ms），`0`..`120000`；默认 3000 ms，填 `0` 使用设备默认值（3000 ms） |
| `--index N` | `0` | 设备侧辅助/通道索引，`0`..`0xFFFFFFFF`；仅传给 PowerWriter 设备固件，**不发送到目标芯片**，响应不回显 |
| `--mode N`（仅 `enter-test-mode`） | `0` | 设备定义测试模式，`0`..`0xFFFFFFFF`；`0` 表示固件默认测试模式 |
| `--bus N`（仅 `bus-recover`） | `0` | 设备定义总线，`0`..`0xFFFFFFFF`；`0` 表示默认 I2C 总线 |
| `--scl-pulses N`（仅 `bus-recover`） | `9` | SCL 脉冲数，`0`..`255`；`0` 使用设备默认值（9） |

- 有效超时 = `--timeout` 非 0 时为其值，否则为 3000 ms；主机等待响应时间为 `5000 + 有效超时` ms（默认 8000 ms，最大 125000 ms）。
- 成功输出（`timeout`、`scl-pulses` 为生效值）：
  - `PowerOnReset complete: timeout=%u ms, index=%u`
  - `Enter test mode complete: mode=%u, timeout=%u ms, index=%u`
  - `Bus recover complete: bus=%u, scl-pulses=%u, timeout=%u ms, index=%u`
- 本地校验失败提示（不发送命令、退出码 1）：
  - `PowerOnReset timeout must be 0..120000 ms` / `PowerOnReset index must be 0..0xFFFFFFFF`
  - `Enter test mode timeout must be 0..120000 ms` / `Enter test mode index must be 0..0xFFFFFFFF` / `Enter test mode mode must be 0..0xFFFFFFFF`
  - `Bus recover timeout must be 0..120000 ms` / `Bus recover index must be 0..0xFFFFFFFF` / `Bus recover bus must be 0..0xFFFFFFFF` / `Bus recover SCL pulses must be 0..255`
- 设备返回失败状态（参数无效、超时、忙、不支持、失败）或主机侧错误（旧固件未实现、响应畸形、传输错误等）会输出错误信息并以退出码 1 结束。

常用示例：

```bash
# PowerOnReset（默认超时 3000 ms、index 0）
python powerwriter_at_cli.py --port COM23 extension power-on-reset

# 指定超时与 index
python powerwriter_at_cli.py --port COM23 extension power-on-reset --timeout 4500 --index 0x2A

# 进入测试模式（mode 0 = 固件默认）
python powerwriter_at_cli.py --port COM23 extension enter-test-mode --timeout 3000 --index 0 --mode 0

# 恢复 I2C 总线（bus 0 = I2C；scl-pulses 9）
python powerwriter_at_cli.py --port COM23 extension bus-recover --timeout 3000 --index 0 --bus 0 --scl-pulses 9

# 也可使用子命令写法（兼容旧脚本）
python powerwriter_at_cli.py --port COM23 power-on-reset --timeout 3000
```

目标动作与 I2C/目标校验值组合的典型在线流程：

```bash
python powerwriter_at_cli.py --port COM23 extension power-on-reset --index 0
python powerwriter_at_cli.py --port COM23 extension bus-recover --index 0 --scl-pulses 9
python powerwriter_at_cli.py --port COM23 extension i2c-write --slave 0x49 --access-address 0x31 --data 3E
python powerwriter_at_cli.py --port COM23 extension i2c-read  --slave 0x49 --access-address 0x33 --length 1
python powerwriter_at_cli.py --port COM23 extension target-checksum --timeout 3000 --index 0
python powerwriter_at_cli.py --port COM23 extension enter-test-mode --mode 0 --index 0
```

## 5. 图形界面版本

```bash
python powerwriter_at_gui.py
```

### 5.1 语言设置

界面语言跟随系统，可在设置中切换；缺失翻译回退英文。语言资源规则见
[`i18n/README.md`](../i18n/README.md)。

![加密设置对话框](images/gui_07_encryption.png)

### 5.2 连接栏

选择串口与波特率，支持自动检测 PowerWriter；加密会话可在连接栏配置密钥与 IV。

### 5.3 功能页

| 页面 | 覆盖功能 |
| --- | --- |
| Device Info | 设备信息、库信息 |
| Device Config | 读取/修改配置、设置 AT 波特率 |
| Online Operations | 连接、状态、ID、读写、擦除、OptionByte、复位、工厂固件 |
| Offline Programming | 工程信息、加载、禁用、启动、状态、切换 |
| Extensions（扩展） | 定制/扩展功能专区，内含四个子页：**I2C 透传**（警告条、共享参数、写数据/文件、读数据转储与保存）、**目标校验值**（警告条、超时/Index 参数、4 字节校验值结果）、**扩展动作**（警告条、超时/Index、PowerOnReset、Enter Test Mode 与 Mode、Bus Recover 与 Bus/SCL pulses）、**条码启动**（条码内容/图片、类型、烧录方式、地址、对齐、预览、启动与离线状态） |
| Broadcast | 广播发送与响应 |
| Sample Workflow | 与 `powerwriter_at_samples.c` 对应的完整流程 |
| Log | 通信帧、错误与进度，可保存 |

### 5.4 推荐 GUI 流程

1. 连接设备并读取信息。
2. 在 Device Config 中确认配置。
3. 在 Offline Programming 中加载工程并确认有效。
4. 在 Online Operations 中连接并读写目标。
5. 在 Offline Programming 中启动烧录并查看状态。

![批量测试配置](images/gui_08_batch_settings.png)

### 5.5 扩展 → I2C 透传 页面

> [!WARNING]
> I2C 透传为扩展命令，仅特定定制固件与特定定制芯片可用，不保证所有芯片/设备都支持，使用前请与技术支持确认。

**扩展 → I2C 透传** 子页将读取与写入合并在同一页面，页面顶部固定显示上述扩展警告条。使用前请先确认目标 PowerWriter
设备固件支持扩展命令 501/502；不支持时操作会提示失败（不支持）。

页面结构（统一读写页）：

- **共享参数**：从机地址（十进制或 `0x` 前缀十六进制）、10 位地址、访问地址、访问地址长度（0..4）、
  时钟 kHz（默认 100 kHz，最大 3400；填 0 使用设备默认值）、超时 ms（默认 1000 ms，最大 60000；填 0 使用设备默认值）、
  设备侧 **Index**（0..0xFFFFFFFF，默认 0，支持十进制或 `0x` 十六进制）、
  Repeated START 选项（用于读操作；默认开启，关闭后使用 STOP + START）。
- **Index（设备侧索引）**：仅传给 PowerWriter 设备固件（例如一对多/多通道烧录器的通道索引，具体语义由设备定义），
  不会发送到 I2C 从机，也不会改变总线事务；写操作与读操作共用同一 Index。固件不使用时应接受并忽略；
  固件按自身策略拒绝时可能提示参数无效/不支持。超出 0..0xFFFFFFFF 时提示参数错误并禁用发送；日志与结果会显示 Index。
- **写区**：十六进制直接输入框、**Write buffer** 只读写缓冲区、加载二进制文件按钮、可选写入长度、**Write** 按钮。
  写缓冲区与在线读缓冲区共用同一“地址 / 十六进制 / ASCII”转储格式，按 256 字节分页滑动查看：使用 `<` / `>` 按钮或滑块翻页，
  地址列显示当前页在完整输入中的偏移（例如第 2 页从 `00000100` 开始）；大文件只把内容保存在内存并只渲染当前页，
  64KB 文件加载不会把整文件展开到文本框。直接输入或加载文件会互相替换当前数据源。直接输入十六进制仍为单次最多 256 字节。
  从文件写入时按 256 字节分页依次发送，每页使用相同的 I2C 参数（从机地址、访问地址、访问地址长度、时钟、超时、Index、标志），
  最后一页按实际剩余字节发送；“Write length”留空发送整个文件，填写 0..文件长度 时发送文件前 N 字节（同样按页拆分）。
  未填数据时：访问地址长度为 1（默认）是仅写访问地址前缀；访问地址长度设为 0 是地址探测。
- **读区**：读取长度（1..256）、**Read** 按钮、十六进制转储缓冲区（地址 / 十六进制 / ASCII 三列）、
  保存读数据为二进制文件按钮。
- **状态与错误**：未连接设备或设备忙时读写按钮禁用；参数错误、NACK、超时、总线错误、不支持等失败会
  通过对话框提示并写入日志页，可在 Log 页查看详情。写操作直接作用于 I2C 总线并立即生效，没有二次确认。

使用步骤：

1. 在连接栏连接支持 I2C 透传扩展的设备（或通过测试/模拟传输进行界面验证）。
2. 打开左侧 **扩展（Extensions）** → **I2C 透传** 子页，确认顶部警告并填写共享参数（如 `0x50`、访问地址 `0x10`、长度 1、Index `0`）。
3. 写数据：输入十六进制（如 `A5` 或 `DEADBEEF`）或加载二进制文件，必要时填写写入长度，点击 **Write**。
4. 读数据：填写读取长度，点击 **Read**，在转储区查看结果；需要保存时点击保存按钮导出二进制文件。
5. 多通道设备可在 Index 中填写通道号（如 `2`）；不需要设备侧索引时保持默认 `0`。

限制与提示：

- 单次协议传输（一条 501 命令）最多 256 字节（写可带最多 4 字节访问地址前缀）。Python GUI 从文件写入时会自动按 256 字节分页，
  最后一页按实际剩余长度发送；每页复用相同 I2C 参数，不会自动递增访问地址。直接输入十六进制、读操作以及其他客户端（CLI/Web）仍为单次 256 字节，不自动分包。
- Index 仅作为设备侧参数传给 PowerWriter 固件，不会发送到 I2C 从机，也不计入读写长度；取值 0..0xFFFFFFFF。
- 只对特定设备/固件可用，不保证所有芯片/设备支持；即使界面可操作，也要以设备实际能力为准。
- 界面测试/模拟模式只验证界面与协议流程，真实 I2C 总线行为必须在支持扩展的真机上验证。

### 5.6 扩展 → 目标校验值 页面

> [!WARNING]
> 目标校验值读取为扩展命令，仅特定定制固件与特定定制芯片可用，不保证所有芯片/设备都支持，使用前请与技术支持确认。

**扩展 → 目标校验值** 子页用于读取目标芯片的 **4 字节校验值**，页面顶部固定显示上述扩展警告条。
使用前请先确认目标 PowerWriter 设备固件支持扩展命令 503/504；不支持时操作会提示失败（不支持）。

页面结构：

- **Checksum Parameters**：
  - **Timeout (ms)**：设备侧操作超时，默认 `3000`，最大 `120000`（2 分钟）；填 `0` 使用设备默认值（3000 ms）；
    用于烧录器或目标芯片自行计算校验值可能需要的较长时间。
  - **Device index**：设备侧辅助/通道索引，默认 `0`，范围 `0..0xFFFFFFFF`（支持十进制或 `0x` 十六进制）；
    仅传给 PowerWriter 设备固件（例如多通道烧录器的通道号），不会发送到目标芯片，也不会改变校验值算法。
  - **Read Target Checksum**：读取按钮；未连接设备或设备忙时禁用。
- **Checksum Result**：
  - **Checksum value**：8 位大写十六进制数值（例如 `0xA1B2C3D4`）；未读取或失败时显示 `-`；
  - **4-byte value (little-endian)**：按协议小端序显示的 4 个字节（例如 `D4 C3 B2 A1`）；
  - 状态行显示读取进度/结果（包含生效超时与 Index）或失败原因，同时写入 Log 页。

使用步骤：

1. 在连接栏连接支持目标校验值读取扩展的设备（或通过测试/模拟传输进行界面验证）。
2. 打开左侧 **扩展（Extensions）** → **目标校验值** 子页，确认顶部警告并填写 Timeout 与 Device index（默认 `3000` / `0`）。
3. 点击 **Read Target Checksum**，等待设备返回 4 字节校验值与 4 字节小端序显示。
4. 失败时根据对话框与 Log 页信息排查：参数无效、超时、忙、不支持或目标读取/计算失败。

限制与提示：

- 校验值 4 字节作为无符号 32 位数值返回；其算法/来源由设备固件与目标芯片约定，协议不限定算法。
- 默认超时 3000 ms，最大 120000 ms；主机等待时间为 `5000 + 有效超时` ms（默认 8000 ms，最大 125000 ms）。
- Index 仅作为设备侧参数传给 PowerWriter 固件，不会发送到目标芯片，响应也不回显 index；取值 0..0xFFFFFFFF。
- 只对特定设备/固件可用，不保证所有芯片/设备支持；真实目标芯片流程必须在支持扩展的真机上验证。

### 5.7 扩展 → 扩展动作 页面

> [!WARNING]
> 目标动作为扩展命令，仅特定定制固件与特定定制芯片可用，不保证所有芯片/设备都支持，使用前请与技术支持确认。

**扩展 → 扩展动作** 子页提供板级 **PowerOnReset**、**Enter Test Mode** 与 **Recover Bus** 三条基础动作命令，
页面顶部固定显示上述扩展警告条。使用前请先确认目标 PowerWriter 设备固件支持扩展命令 505..510；
不支持时操作会提示失败（不支持）。

页面结构：

- **Action Parameters**：
  - **Timeout (ms)**：设备侧动作超时，默认 `3000`，最大 `120000`；填 `0` 使用设备默认值（3000 ms）；空白视为默认值。
  - **Device index**：设备侧辅助/通道索引，默认 `0`，范围 `0..0xFFFFFFFF`（支持十进制或 `0x` 十六进制）；
    仅传给 PowerWriter 设备固件（例如多通道烧录器的通道号），不会发送到目标芯片，响应不回显。
- **Actions**：
  - **PowerOnReset** 按钮：执行一次板级 PowerOnReset 时序（断电 → 上电 → 复位释放 → 稳定），使用板级默认时序。
  - **Enter Test Mode** 按钮与 **Mode** 输入框：`0` 表示固件默认测试模式，其他值由设备定义。
  - **Recover Bus** 按钮与 **Bus**（`0` = I2C）、**SCL pulses**（默认 `9`；`0` 使用设备默认 9，显式范围 `1..255`）输入框。
  - 结果状态行显示执行中/成功（包含生效超时与 Index，Bus Recover 还显示生效 SCL 脉冲数）或失败原因。
- 未连接设备或设备忙时三个动作按钮禁用；参数越界时不发送命令并弹出参数错误；失败信息同时写入 Log 页。

使用步骤：

1. 在连接栏连接支持目标动作扩展的设备（或通过测试/模拟传输进行界面验证）。
2. 打开左侧 **扩展（Extensions）** → **扩展动作** 子页，确认顶部警告并填写 Timeout 与 Device index（默认 `3000` / `0`）。
3. 点击 **PowerOnReset** / **Enter Test Mode** / **Recover Bus**，按需填写 Mode、Bus、SCL pulses，等待状态行与 Log 页结果。
4. 失败时根据对话框与 Log 页信息排查：参数无效、超时、忙、不支持或动作执行失败。

限制与提示：

- 目标动作只提供通用板级能力，不包含芯片相关寄存器序列；定制适配流程请结合 **I2C 透传** 与 **目标校验值** 子页使用。
- 默认超时 3000 ms，最大 120000 ms；主机等待时间为 `5000 + 有效超时` ms（默认 8000 ms，最大 125000 ms）。
- Index 仅作为设备侧参数传给 PowerWriter 固件，不会发送到目标芯片；取值 0..0xFFFFFFFF。
- 只对特定设备/固件可用，不保证所有芯片/设备支持；真实目标芯片流程必须在支持扩展的真机上验证。

### 5.8 扩展 → 条码启动 页面

**扩展 → 条码启动** 子页从原离线编程页移入，用于带条码启动离线烧录，保留原有全部控件：

- **Start with Barcode** 区域：**Barcode value**（条码内容）、**Browse...**（选择二维码/条码图片并解码）、**Clear**、**Image preview**（图片预览）。
- **Barcode type**（条码值类型）、**Programming**（烧录方式：仅写条码 / 离线烧录时写入条码）、**Address (required)**（写入地址，必填；示例 `0x08001000`，不得写入 `0x08000000` 起中断向量表）。
- **Enable alignment**、**Align to bytes**、**Padding byte** 对齐设置。
- **Start with barcode** 启动按钮及离线状态/进度显示；未连接设备或忙时禁用。
- 启动前会弹出确认对话框并校验地址/对齐/填充参数；启动后自动轮询离线状态。

### 6. 演示案例

### 6.1 界面总览

![图 1 - Device Info](images/gui_01_device_info.png)

![图 2 - Device Config](images/gui_02_device_config.png)

![图 3 - Online Operations](images/gui_03_target_chip.png)

![图 4 - Offline Programming](images/gui_04_offline_project.png)

![图 5 - Broadcast](images/gui_05_broadcast.png)

![图 6 - Sample Workflow](images/gui_06_sample_workflow.png)

### 6.2 演示 1：读取烧录器信息

1. 选择串口并连接。
2. 打开 Device Info 页。
3. 确认型号、SN、硬件与固件版本。

### 6.3 演示 2：加载并确认离线工程

1. 打开 Offline Programming 页。
2. 选择 `.pkg` 工程并加载。
3. 查询工程信息，确认状态为 `valid`。

### 6.4 演示 3：连接并读取目标内存

1. 在 Online Operations 页点击 Connect。
2. 查询状态并读取芯片 ID。
3. 指定地址与长度读取内存。

### 6.5 演示 4：离线烧录

1. 确认工程有效。
2. 启动离线烧录。
3. 轮询状态直至完成。

### 6.6 演示 5：广播和示例流程

1. 在 Broadcast 页发送数据，可选择等待响应。
2. 在 Sample Workflow 页运行安全流程或完整流程。

### 6.7 演示 6：I2C 读写（扩展命令，需设备支持）

1. 确认设备固件支持 I2C 透传扩展（否则会提示不支持）。
2. 打开 **扩展（Extensions）** → **I2C 透传** 子页，填写从机地址 `0x50`、访问地址 `0x10`、访问地址长度 `1`。
3. 写区输入 `DEADBEEF`，点击 **Write**；命令行等价于
   `extension i2c-write --slave 0x50 --access-address 0x10 --data DEADBEEF`。
4. 读区填写长度 `4`，点击 **Read**，查看转储区并保存读数据。
5. 如需原始直接读写，将访问地址长度设为 `0`；如需 STOP+START，关闭 Repeated START 选项；
   多通道设备可在 Index 中填写 `2`（仅传给设备，不发送到从机）。

### 6.8 演示 7：目标校验值读取（扩展命令，需设备支持）

1. 确认设备固件支持目标校验值扩展（否则会提示不支持）。
2. 打开 **扩展（Extensions）** → **目标校验值** 子页，Timeout 保持默认 `3000`、Device index 保持 `0`。
3. 点击 **Read Target Checksum**，在结果区查看 8 位十六进制校验值与 4 字节小端序显示（如 `0x12345678` / `78 56 34 12`）。
4. 命令行等价于 `extension target-checksum --timeout 3000 --index 0`。

### 6.9 演示 8：条码启动（扩展场景）

1. 在 **离线编程** 页确认已加载有效工程并完成必要配置。
2. 打开 **扩展（Extensions）** → **条码启动** 子页，填写条码内容（或通过 Browse 选择图片解码）、条码类型、烧录方式与写入地址（如 `0x08001000`）。
3. 点击 **Start with barcode** 并确认；随后查看离线状态/进度。命令行等价于 `extension offline-start-with-barcode --code 1234567890 --address 0x08001000 -y`。

### 6.10 演示 9：目标动作（扩展命令，需设备支持）

1. 确认设备固件支持目标动作扩展（否则会提示不支持）。
2. 打开 **扩展（Extensions）** → **扩展动作** 子页，Timeout 保持默认 `3000`、Device index 保持 `0`。
3. 点击 **PowerOnReset**，状态行显示 `PowerOnReset complete: timeout=3000 ms, index=0`（命令行等价于 `extension power-on-reset --timeout 3000 --index 0`）。
4. 设置 Mode（如 `0`）后点击 **Enter Test Mode**，状态行显示 `Enter test mode complete: mode=0, timeout=3000 ms, index=0`。
5. 设置 Bus（默认 `0` = I2C）、SCL pulses（默认 `9`）后点击 **Recover Bus**，状态行显示 `Bus recover complete: bus=0, scl-pulses=9, timeout=3000 ms, index=0`。
6. 可将动作与 I2C 透传、目标校验值按芯片手册顺序组合，完成在线烧录、数据读取与校验。

## 7. 常见问题

| 现象 | 处理 |
| --- | --- |
| 找不到动态库 | 先执行对应平台的构建脚本，或设置 `POWERWRITER_AT_LIB` |
| 找不到设备 | `list` 检查；确认 AT 模式已开启与驱动正常 |
| `0x21` Invalid offline project OEM | 工程与设备型号/OEM/固件不匹配，用官方软件重新导出 |
| `0x24` Offline project is disabled | 重新加载有效工程 |
| `0x09` Target chip not connected | 检查目标供电与连接，重新 `connect` |
| `project-switch` 超时 | 部分固件不响应切换命令，按设备实际能力处理 |
| 波特率切换后无响应 | 使用新波特率重新打开串口 |
| 加密会话超时 | 确认设备已启用加密且密钥/IV 一致 |
| `--image` 报错 | 安装 OpenCV，或改用 `--code` |
| I2C 提示不支持（NotSupported） | 设备/固件未实现扩展命令 501/502，或 10 位地址/Repeated START/请求时钟不受支持；联系技术支持确认 |
| I2C 报 AddressNack / AccessNack / DataNack | 检查从机地址（未左移）、接线与上拉、访问地址前缀长度以及从机是否就绪 |
| I2C 报超时 | 检查从机是否拉低/时钟拉伸过久或总线被占用，必要时增大 `--timeout`（最大 60000 ms） |
| I2C 写入长度或数据文件报错 | 单次最多 256 字节；`--length` 不得大于输入数据；`--data` 与 `-f` 只能二选一 |
| 扩展（Extensions）子页按钮不可用 | 未连接设备或设备正忙；先完成连接并等待当前操作结束 |
| 找不到 I2C 透传、目标校验值或扩展动作页 | 已归入左侧 **扩展（Extensions）** 分类的子页（I2C 透传 / 目标校验值 / 扩展动作 / 条码启动） |
| 找不到条码启动 | 条码启动已从离线编程页移入 **扩展（Extensions）** → **条码启动** 子页 |
| 目标校验值提示不支持 | 设备/固件未实现扩展命令 503/504，或目标/芯片不支持该校验方式；联系技术支持确认 |
| 目标校验值提示失败/超时 | 检查目标连接与供电；校验值可能由烧录器或目标芯片计算，必要时增大 Timeout（默认 3000 ms，最大 120000 ms） |
| 目标校验值提示参数无效 | 检查 Timeout（0..120000）与 Index（0..0xFFFFFFFF）；固件按自身策略拒绝该 Index 时也会返回参数无效/不支持 |
| 目标校验值页按钮不可用 | 未连接设备或设备忙；先完成连接并等待当前操作结束 |
| 目标动作提示不支持 | 设备/固件未实现扩展命令 505..510，或 Enter Test Mode 的 Mode / Recover Bus 的 Bus 不受设备支持；联系技术支持确认 |
| 目标动作提示失败/超时 | 检查目标供电、复位与总线接线；必要时增大 Timeout（默认 3000 ms，最大 120000 ms）；Recover Bus 超时检查 SCL/SDA 是否被从机拉低 |
| 目标动作提示参数无效 | 检查策略参数：Timeout 0..120000、Index 0..0xFFFFFFFF、SCL pulses 0..255；固件按自身策略拒绝该 Index 时也会返回参数无效/不支持 |
| 扩展动作页按钮不可用 | 未连接设备或设备忙；先完成连接并等待当前操作结束 |
| I2C `index` 参数错误 | Index/`--index` 取值必须在 `0..0xFFFFFFFF`（CLI 报错 `I2C index must be 0..0xFFFFFFFF`）；该参数仅传给设备，不发送到 I2C 从机 |

## 8. 安全建议

- 擦除、写入、OptionByte 与离线编程会修改目标数据，执行前确认已备份。
- I2C 写操作会立即作用于目标总线（包括 OTP 等一次性区域）；执行前确认设备支持扩展并核对从机地址与数据。
- 条码写入地址必须避开中断向量表与固件区域；不要使用 `0x08000000`。
- 加密密钥与 IV 不要写入脚本或提交到仓库。
- 生产环境不要使用测试传输，避免误连模拟器。

## 9. 版本与支持

- 版本：1.0.0
- 文档中心：<https://docs.powerwriter.com>
- 技术支持：<https://www.powerwriter.com>
- 作者：cshsoft (csh@icworkshop.com)
- 仓库：GitHub / Gitee `openpowerwriter/PowerWriter_AT_Command`
