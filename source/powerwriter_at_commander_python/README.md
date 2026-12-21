# PowerWriter AT Commander（Python）

跨平台 Python 实现，同时提供 CLI、GUI 与 ctypes 桥接库（bridge），
与其他实现共享同一命令契约。

> [!IMPORTANT]
> PowerWriter AT 功能默认关闭。使用本工具前，请先打开 PowerWriter 客户端软件，进入 **设置 → 设备首选项** 开启 AT 功能。未开启时，电脑可能无法发现设备，或无法建立 AT 串口连接。

> [!WARNING]
> I2C 透传为扩展命令，仅特定定制固件与特定定制芯片可用，不保证所有芯片/设备都支持，使用前请与技术支持确认。
>
> 目标校验值读取为扩展命令，仅特定定制固件与特定定制芯片可用，不保证所有芯片/设备都支持，使用前请与技术支持确认。
>
> 目标动作（PowerOnReset / EnterTestMode / BusRecover）为扩展命令，仅特定定制固件与特定定制芯片可用，不保证所有芯片/设备都支持，使用前请与技术支持确认。

## 形态

| 组件 | 文件 | 说明 |
| --- | --- | --- |
| CLI | `powerwriter_at_cli.py` | 子命令与 C++ 扁平参数两种风格（含 `extension i2c-write` / `extension i2c-read` / `extension target-checksum` / `extension power-on-reset` / `extension enter-test-mode` / `extension bus-recover` / `extension offline-start-with-barcode` 扩展命令集） |
| GUI | `powerwriter_at_gui.py` | 图形界面，含 48 种界面语言、**扩展 / Extensions** 分类（子页：I2C 透传、目标校验值、扩展动作、条码启动） |
| bridge | `lib/<platform>/<arch>/` | 由 C 核心编译的动态库（含 `powerwriter_at_bridge_i2c_*`、`powerwriter_at_bridge_target_read_checksum`、`powerwriter_at_bridge_target_power_on_reset`、`powerwriter_at_bridge_target_enter_test_mode`、`powerwriter_at_bridge_bus_recover`） |

协议层（组帧、CRC32、AES128-CBC、超时与响应校验）全部位于 `../powerwriter_at_core`；
Python 侧仅负责参数、串口字节流与输出。

## 环境要求

- Python 3.8+；无第三方运行时依赖（串口使用标准库）
- 构建 bridge：CMake 3.15+、C 编译器
- 打包独立可执行文件：PyInstaller 6.x（仅构建机）
- 条码图片解码：OpenCV（可选，仅 `--image`）

## 构建 bridge

```bash
cd source/powerwriter_at_commander_python
./build_linux.sh          # Linux
./build_macos.sh          # macOS
build_windows.bat         # Windows
```

输出：

| 平台 | 路径 |
| --- | --- |
| Windows | `lib/windows/x64/powerwriter_at.dll` |
| Linux | `lib/linux/x64/libpowerwriter_at.so` |
| macOS | `lib/macos/<arch>/libpowerwriter_at.dylib` |

## 快速开始

```bash
python powerwriter_at_cli.py list
python powerwriter_at_cli.py --port COM23 info --config
python powerwriter_at_cli.py --port COM23 read 0x08000000 64
python powerwriter_at_cli.py --port COM23 -read -addr 0x08000000 -s 16

# 扩展命令集（特定芯片/定制固件或扩展场景；extension --help 查看全部）
python powerwriter_at_cli.py --port COM23 extension --help

# I2C 透传扩展命令（仅特定芯片/设备可用，使用前请与技术支持确认）
python powerwriter_at_cli.py --port COM23 extension i2c-write --slave 0x50 --access-address 0x10 --data A5
python powerwriter_at_cli.py --port COM23 extension i2c-read --slave 0x50 --access-address 0x10 --length 4
# 设备侧辅助索引 --index/-index（0..0xFFFFFFFF，默认 0；仅传给 PowerWriter 设备，不发送到 I2C 从机）
python powerwriter_at_cli.py --port COM23 extension i2c-write --slave 0x50 --access-address 0x10 --data A5 --index 2

# 目标校验值读取扩展命令（仅特定芯片/设备可用，使用前请与技术支持确认）
python powerwriter_at_cli.py --port COM23 extension target-checksum
python powerwriter_at_cli.py --port COM23 extension target-checksum --timeout 4500 --index 0x2A

# 目标动作扩展命令（仅特定芯片/设备可用，使用前请与技术支持确认）
python powerwriter_at_cli.py --port COM23 extension power-on-reset --timeout 3000 --index 0
python powerwriter_at_cli.py --port COM23 extension enter-test-mode --timeout 3000 --index 0 --mode 0
python powerwriter_at_cli.py --port COM23 extension bus-recover --timeout 3000 --index 0 --bus 0 --scl-pulses 9

# 带条码启动离线烧录（仅 Python 版支持 --image 图片解码）
python powerwriter_at_cli.py --port COM23 extension offline-start-with-barcode --code 1234567890 --address 0x08001000 -y

# 兼容旧写法（顶层子命令与 C++ 扁平参数）仍可使用：
python powerwriter_at_cli.py --port COM23 i2c-read --slave 0x50 --access-address 0x10 --length 4
python powerwriter_at_cli.py --port COM23 -i2c-write -slave 0x50 -access-address 0x10 -data A5
python powerwriter_at_cli.py --port COM23 -target-checksum -t 5000 -index 7
```

无硬件时连接设备模拟器：

```bash
python tools/device_sim.py --listen 127.0.0.1:19000
python powerwriter_at_cli.py --port tcp://127.0.0.1:19000 info
```

## GUI

```bash
python powerwriter_at_gui.py
```

界面语言跟随系统，可在设置中切换。GUI 与 CLI 共用同一 bridge 与命令语义。
GUI 顶层新增 **扩展 / Extensions** 分类，内含四个子页：**I2C 透传**、**目标校验值**、**扩展动作** 与 **条码启动**
（条码启动已从离线编程页移入扩展分类；离线编程页保留工程信息/加载/禁用/切换/启动与状态）。
**I2C 透传** 子页带扩展命令警告条，共享从机地址/10 位地址/访问地址/访问地址长度/时钟/超时/
设备侧 Index（0..0xFFFFFFFF，默认 0）/Repeated START 参数，支持十六进制直接输入或二进制文件写数据；
写缓冲区与在线读缓冲区共用同一套“地址 / 十六进制 / ASCII”十六进制转储显示，按 256 字节分页滑动查看
（左右按钮或滑块翻页，地址列显示当前页在完整数据中的起始偏移，64KB 等大文件只渲染当前页，不会把整文件展开到文本框）；
从文件写入时自动按 256 字节分页依次发送，最后一页按实际剩余字节发送（每页复用相同 I2C 参数）；
“Write length”留空发送文件全部内容，填写时为要发送的总字节数（0..文件长度）；直接输入仍为单次最多 256 字节；
读数据同样以地址/十六进制/ASCII 转储显示并支持保存为二进制文件；未连接或忙时禁用操作；
使用前请确认设备固件支持扩展命令 501/502。
Index 仅传给 PowerWriter 设备固件（例如多通道烧录器的通道号），不发送到 I2C 从机，日志与输出会显示 index。
**目标校验值** 子页读取目标芯片 4 字节校验值，支持超时（默认 3000 ms，最大 120000 ms，填 0 使用设备默认值）
与设备侧 Index（0..0xFFFFFFFF，默认 0；仅传给 PowerWriter 固件，不发送到目标芯片）；结果同时显示 8 位十六进制数值与
4 字节小端序数值；使用前请确认设备固件支持扩展命令 503/504。
**扩展动作** 子页提供板级 **PowerOnReset**、**Enter Test Mode**（Mode，默认 0）与 **Recover Bus**（Bus，默认 0 = I2C；SCL pulses，默认 9），共享超时（默认 3000 ms，最大 120000 ms，填 0 使用设备默认值）与设备侧 Index（0..0xFFFFFFFF，默认 0；仅传给 PowerWriter 固件，不发送到目标芯片）；使用前请确认设备固件支持扩展命令 505..510。
**条码启动** 子页提供条码内容/图片解码、条码类型、烧录方式、地址（必填）、对齐选项、图片预览、启动按钮与离线状态/进度显示。

## 打包独立可执行文件

```bash
pip install -r requirements-build.txt
python build_exe.py
```

产物位于 `dist/`，无需目标机安装 Python。

## 测试

```bash
python -m unittest discover -s tests
python -m unittest tests.test_i2c -v
python -m unittest tests.test_target_checksum -v
python -m unittest tests.test_target_actions -v
python tools/verify_sim_golden.py
python tools/test_sim.py
python tools/run_sim_cli_smoke.py
```

`tools/compare_cli.py` 用于与其他实现进行四端对拍。

## 目录结构

```text
powerwriter_at_commander_python/
  powerwriter_at_cli.py      CLI 入口
  powerwriter_at_gui.py      GUI 入口
  powerwriter_at/                     Python 包（client、ffi、transport、模型、i18n）
  csrc/                      bridge 源码（powerwriter_at_bridge、powerwriter_at_crypto、powerwriter_at_port）
  tools/                     模拟器、golden 采集/校验、对拍、批量测试
  tests/                     单元测试
  docs/                      用户手册（中/英）
  i18n/                      GUI 语言资源
  assets/                    演示工程
  lib/                       构建产物（bridge 动态库）
  build/ dist/               构建产物（已忽略）
```

## 注意事项

- 使用前需在设备首选项中开启 AT 模式。
- `--image` 条码解码依赖 OpenCV，仅 Python 版提供。
- 加密会话需要设备启用加密，并提供 `--encrypt-key` / `--encrypt-iv`。
- 破坏性命令需要 `-y`；非交互环境缺少该选项会直接拒绝执行。
- I2C 透传为扩展命令，仅特定定制固件与特定定制芯片可用，不保证所有芯片/设备都支持，
  使用前请与技术支持确认；协议单次读/写最多 256 字节；Python GUI 从文件写入时自动按 256 字节分页发送
  （最后一页按实际剩余长度），直接输入、读操作及 CLI 等其他调用仍为单次 256 字节、不自动分包；写入直接作用于总线并立即生效。
- I2C 的 `index` / `--index` / `-index`（0..0xFFFFFFFF，默认 0）是设备侧辅助索引：仅传给 PowerWriter
  固件（例如一对多烧录器的通道号），不会发送到 I2C 从机，也不会改变 I2C 总线事务；越界时提示
  `I2C index must be 0..0xFFFFFFFF`。
- 目标校验值读取为扩展命令，仅特定定制固件与特定定制芯片可用，不保证所有芯片/设备都支持；默认超时
  3000 ms、最大 120000 ms、填 0 使用设备默认值；设备侧 `index` / `--index` / `-index` 仅传给 PowerWriter
  固件，不发送到目标芯片；越界时提示 `Target checksum timeout must be 0..120000 ms` /
  `Target checksum index must be 0..0xFFFFFFFF`。
- 目标动作为扩展命令，仅特定定制固件与特定定制芯片可用，不保证所有芯片/设备都支持；默认超时 3000 ms、
  最大 120000 ms、填 0 使用设备默认值；`enter-test-mode --mode` 默认 0（固件默认测试模式）；`bus-recover --bus`
  默认 0（I2C）、`--scl-pulses` 默认 9（0 使用设备默认 9，显式范围 1..255）；`index` 仅传给 PowerWriter
  固件，不发送到目标芯片；越界时提示对应命令的 `... timeout/index/mode/bus/SCL pulses ...` 错误。

## 文档

- [用户手册（中文）](docs/USER_MANUAL_zh-CN.md)
- [用户手册（English）](docs/USER_MANUAL_en.md)
- [CLI 参考](../../doc/CLI_REFERENCE.md)
- [I2C 透传扩展设备端开发指南](../../doc/I2C_PASSTHROUGH_DEVICE.md)
- [目标校验值读取扩展设备端开发指南](../../doc/TARGET_CHECKSUM_DEVICE.md)
- [目标动作扩展设备端开发指南](../../doc/TARGET_ACTION_DEVICE.md)
- [测试指南](../../doc/TESTING.md)
