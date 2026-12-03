# PowerWriter AT Commander（Python 版）用户手册

> [!IMPORTANT]
> PowerWriter AT 功能默认关闭。使用本工具前，请先打开 PowerWriter 客户端软件，进入 **设置 → 设备首选项** 开启 AT 功能。未开启时，电脑可能无法发现设备，或无法建立 AT 串口连接。

> 适用版本 1.0.0。Windows / Linux / macOS 原生 C++ CLI 与 C# CLI 的命令行为与本手册一致；
> 平台差异与构建方式见各目录 README 与 [CLI 参考](../../../doc/CLI_REFERENCE.md)。

## 1. 功能概览

- **命令行**：子命令风格与 C++ 扁平参数风格，覆盖信息查询、配置、在线读写擦除、
  OptionByte、复位、离线工程、条码启动、广播、工厂测试与示例流程。
- **图形界面**：设备信息、设备配置、在线操作、脱机编程、广播、示例流程与日志。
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
| 离线 | `project-info`、`project-load`、`project-disable`、`offline-start`、`offline-start-with-barcode`（别名 `barcode-start`）、`offline-status`、`project-switch` |
| 其它 | `broadcast`、`factory-sram`、`factory-flash`、`benchmark` |

完整参数、默认值与取值见 [CLI 参考](../../../doc/CLI_REFERENCE.md)。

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
python powerwriter_at_cli.py --port COM23 barcode-start \
  --code 1234567890 --address 0x08001000 -y
```

### 4.5 C++ 扁平参数

与子命令等价的旧式参数，适合已有脚本迁移：

```bash
python powerwriter_at_cli.py --port COM23 -info
python powerwriter_at_cli.py --port COM23 -read -addr 0x08000000 -s 16
python powerwriter_at_cli.py --port COM23 -write -addr 0x08001000 -f app.bin
python powerwriter_at_cli.py --port COM23 -prj-ld -f project.pkg
python powerwriter_at_cli.py --port COM23 -start
python powerwriter_at_cli.py --port COM23 -bcst -data hello -dir usbtouart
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
| Offline Programming | 工程信息、加载、禁用、启动、状态、切换、条码启动 |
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

## 6. 演示案例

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

## 8. 安全建议

- 擦除、写入、OptionByte 与离线编程会修改目标数据，执行前确认已备份。
- 条码写入地址必须避开中断向量表与固件区域；不要使用 `0x08000000`。
- 加密密钥与 IV 不要写入脚本或提交到仓库。
- 生产环境不要使用测试传输，避免误连模拟器。

## 9. 版本与支持

- 版本：1.0.0
- 文档中心：<https://docs.powerwriter.com>
- 技术支持：<https://www.powerwriter.com>
- 作者：cshsoft (csh@icworkshop.com)
- 仓库：GitHub / Gitee `openpowerwriter/PowerWriter_AT_Command`
