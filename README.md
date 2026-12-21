# PowerWriter AT Command

PowerWriter® AT 命令接口的跨平台开源实现。协议层由一份 C 核心实现，提供多种可直接使用的形态：

> [!IMPORTANT]
> PowerWriter AT 功能默认关闭。使用本工具前，请先打开 PowerWriter 客户端软件，进入 **设置 → 设备首选项** 开启 AT 功能。未开启时，电脑可能无法发现设备，或无法建立 AT 串口连接。

> [!WARNING]
> I2C 透传为扩展命令，仅特定定制固件与特定定制芯片可用，不保证所有芯片/设备都支持，使用前请与技术支持确认。
>
> 目标校验值读取为扩展命令，仅特定定制固件与特定定制芯片可用，不保证所有芯片/设备都支持，使用前请与技术支持确认。
>
> 目标动作（PowerOnReset / EnterTestMode / BusRecover）为扩展命令，仅特定定制固件与特定定制芯片可用，不保证所有芯片/设备都支持，使用前请与技术支持确认。

- **Python CLI / GUI**：发布包解压即用，无 Python 环境依赖；
- **Windows / Linux / macOS 原生 C++ CLI**：单个可执行文件；
- **C# CLI**：Windows / Linux / macOS 通用 `.NET` 命令行；
- **协议核心（C）**：可编译进你自己的软件，或通过 bridge 动态库集成；
- **Web GUI**：Chrome/Edge/Opera 桌面版通过 Web Serial 直接访问 USB-CDC AT 口，无本地服务，支持深色/浅色主题与 48 种界面语言；
- **扩展功能分类（Extensions）**：Python GUI 与 Web GUI 新增 **扩展 / Extensions** 分类，内部子页包括 **I2C 透传**、**目标校验值**、**扩展动作** 与 **条码启动**（条码启动从离线编程移入）；CLI 新增 `extension <extension-command>` 扩展命令集，旧顶层写法与 C++ 扁平参数继续作为兼容别名保留；
- **I2C 透传扩展命令（501/502）**：CLI（`extension i2c-write` / `extension i2c-read`，支持 `--index` / `-index`；兼容旧写法 `i2c-write` / `i2c-read` 与 `-i2c-write` / `-i2c-read`）、Python GUI（扩展 → I2C 透传）、Web GUI（扩展 → I2C 透传，`?tab=extensions&ext=i2c`，兼容 `?tab=i2c`）与 C 核心/SDK 提供 I2C 读写透传；请求含设备侧辅助索引 `m_index`（0..0xFFFFFFFF，默认 0），仅传给 PowerWriter 设备固件（例如一对多烧录器的通道号），不发送到 I2C 从机；仅特定芯片/设备固件可用，设备端实现见 [设备端开发指南](doc/I2C_PASSTHROUGH_DEVICE.md)；
- **目标校验值读取扩展命令（503/504）**：CLI（`extension target-checksum`，支持 `--timeout` / `-t` 默认 3000 ms、最大 120000 ms、填 0 使用设备默认值，`--index` / `-index`；兼容旧写法 `target-checksum` / `-target-checksum`）、Python GUI 与 Web GUI（扩展 → 目标校验值，`?tab=extensions&ext=checksum`，兼容 `?tab=checksum`）读取目标芯片 4 字节校验值；请求含设备侧辅助/通道索引 `m_index`（0..0xFFFFFFFF，默认 0），仅传给 PowerWriter 设备固件，不发送到目标芯片；仅特定芯片/设备固件可用，设备端实现见 [目标校验值读取扩展设备端开发指南](doc/TARGET_CHECKSUM_DEVICE.md)；
- **目标动作扩展命令（505..510）**：CLI（`extension power-on-reset`、`extension enter-test-mode`、`extension bus-recover`；`--timeout` 默认 3000 ms、最大 120000 ms，`--index` 默认 0；`enter-test-mode` 支持 `--mode`，`bus-recover` 支持 `--bus` 与 `--scl-pulses` 默认 9）、Python GUI 与 Web GUI（扩展 → 扩展动作，`?tab=extensions&ext=actions`）提供板级 PowerOnReset、进入测试模式与总线恢复动作，配合 I2C 透传和目标校验值命令可经 AT 接口完成定制适配芯片的在线烧录、数据读取与校验；请求含设备侧辅助索引 `m_index`，仅传给 PowerWriter 设备固件；仅特定芯片/设备固件可用，设备端实现见 [目标动作扩展设备端开发指南](doc/TARGET_ACTION_DEVICE.md)；
- **嵌入式示例（STM32F407）**：参考演示工程，USB Device CDC 控制台与 USB Host CDC / UART4 AT 链路可切换；已完成静态审查与编译检查，未做硬件或芯片级仿真测试。

普通用户可直接下载桌面发布包使用，无需安装开发环境；Web GUI 可在线使用，也可构建并部署静态站点；只有需要自行编译、定制或把协议集成到自有软件时，才需要阅读构建与集成章节。

- 文档中心：<https://docs.powerwriter.com>
- 在线版：<https://docs.powerwriter.com/at-web/>（在线版可能不是最新版本，最新版本请从仓库源码构建）
- 协议参考：[doc/AT_PROTOCOL.md](doc/AT_PROTOCOL.md)
- 许可证：MIT（允许商业使用）

## 获取方式

### 方式一：下载发布包（推荐）

从 GitHub Releases 或 Gitee Releases 下载对应平台的 ZIP：

| 平台 | 解压后可直接运行 |
| --- | --- |
| Windows | `powerwriter_at_cli.exe`、`powerwriter_at_cli_csharp.exe`、`powerwriter_at_cli_python.exe`、`powerwriter_at_gui_python.exe` |
| Linux | `powerwriter_at_cli`、`powerwriter_at_cli_csharp`、`powerwriter_at_cli_python`、`powerwriter_at_gui_python` |
| macOS | `powerwriter_at_cli`、`powerwriter_at_cli_csharp`、`powerwriter_at_cli_python`、`powerwriter_at_gui_python.app` |

每个平台包都包含 C++、C#、Python CLI 与 Python GUI；C# 为自包含单文件，Python 包已包含运行时与 bridge 动态库，无需安装 Python 或 .NET。

```bat
powerwriter_at_cli_python.exe list
powerwriter_at_cli_python.exe --port COM23 info --config
```

```bash
./powerwriter_at_cli_python list
./powerwriter_at_cli_python --port /dev/ttyACM0 info --config
```

GUI 直接双击运行（macOS 为 `powerwriter_at_gui_python.app`）。

### 方式二：从源码构建

仅在你需要自行编译、定制或把协议集成到自有软件时使用。

| 版本 | 目录 | 构建 | 发布文件名 |
| --- | --- | --- | --- |
| Python（含 GUI） | `source/powerwriter_at_commander_python` | `build_windows.bat` / `build_linux.sh` / `build_macos.sh` | `powerwriter_at_cli_python` / `powerwriter_at_gui_python` |
| Windows C++ | `source/powerwriter_at_commander_windows` | CMake + MSVC | `powerwriter_at_cli.exe` |
| Linux C++ | `source/powerwriter_at_commander_linux` | CMake + GCC/Clang | `powerwriter_at_cli` |
| macOS C++ | `source/powerwriter_at_commander_macos` | CMake + Clang | `powerwriter_at_cli` |
| C# | `source/powerwriter_at_commander_csharp/powerwriter_at_cli` | `dotnet publish -c Release -r <RID> --self-contained true` | `powerwriter_at_cli_csharp` |
| Web GUI | `source/powerwriter_at_commander_web` | `npm install` + `npm run build` | 静态 `dist/` |
| STM32F407 示例（参考演示） | `source/powerwriter_at_commander_embedded system/powerwriter_at_sample` | CMake + `arm-none-eabi-gcc` | 不进入发布包 |

完整依赖与命令见 [doc/BUILDING.md](doc/BUILDING.md)。

Web 版说明见 [source/powerwriter_at_commander_web/README.md](source/powerwriter_at_commander_web/README.md)，用户手册见 [Web 用户手册](source/powerwriter_at_commander_web/docs/USER_MANUAL_zh-CN.md)。Web 端只支持 Chrome/Edge/Opera 桌面版，首次连接需要用户授权串口；详见 [浏览器支持说明](source/powerwriter_at_commander_web/docs/BROWSER_SUPPORT.md)。

## 快速开始

### 命令行

```bash
# 列出串口
powerwriter_at_cli_python list

# 读取设备信息与配置
powerwriter_at_cli_python --port COM23 info --config

# 在线读取目标内存
powerwriter_at_cli_python --port COM23 connect
powerwriter_at_cli_python --port COM23 status
powerwriter_at_cli_python --port COM23 read 0x08000000 256

# 离线工程
powerwriter_at_cli_python --port COM23 project-load project.pkg -y
powerwriter_at_cli_python --port COM23 offline-start -y
powerwriter_at_cli_python --port COM23 offline-status
```

完整命令与参数见 [doc/CLI_REFERENCE.md](doc/CLI_REFERENCE.md)。

### Web GUI

```bash
cd source/powerwriter_at_commander_web
npm ci
npm run dev
```

浏览器打开 Vite 输出的 localhost 地址，点击“扫描并授权设备”。首次使用必须选择串口；之后页面可自动重连单个已授权设备。无硬件时可打开 `?demo=1` 使用内置模拟设备。扩展功能统一位于左侧 **扩展（Extensions）** 分类中，可分别用 `?tab=extensions&ext=i2c`、`?tab=extensions&ext=checksum`、`?tab=extensions&ext=actions`、`?tab=extensions&ext=barcode` 直接打开；旧深链 `?tab=i2c` 与 `?tab=checksum` 保持兼容。

### 无硬件试用

发布包与源码均支持连接设备模拟器：

```bash
# 源码仓库中启动模拟器
cd source/powerwriter_at_commander_python
python tools/device_sim.py --listen 127.0.0.1:19000

# 在另一个终端用 CLI 连接模拟器（发布包中的可执行文件名见上表）
powerwriter_at_cli_python --port tcp://127.0.0.1:19000 info
```

## 集成到你的项目

### C / C++

协议核心是纯 C 源码，可直接编译进你的工程：

1. 将 `source/powerwriter_at_core` 的源文件加入构建（`powerwriter_at_api.c`、`powerwriter_at_cert.c`、
   `powerwriter_at_porting.c`、`powerwriter_at_utils.c`、`3rd/aes`、`3rd/crc`）；
2. 提供串口发送回调与接收入口；
3. 调用 API。

```c
#include "powerwriter_at_api.h"

static S_ATChannel g_channel;

static bool at_stream_out(S_ATCmdFrame *frame, int timeout_ms)
{
    (void)timeout_ms;
    /* 把 frame 指向的 frame->m_frameLength 字节写入串口 */
    return serial_write(frame, frame->m_frameLength);
}

static void at_event_out(void *object, S_ATCmdEvent event)
{
    (void)object;
    (void)event;
}

int main(void)
{
    if (!powerwriter_at_init(&g_channel, false, at_stream_out, at_event_out)) {
        return 1;
    }

    S_ATCmdRspWriterInfo info;
    if (powerwriter_at_get_writer_info(&g_channel, &info)) {
        /* info.m_oem、info.m_sn 等 */
    }

    S_ATCmdRspTargetMemory *block = NULL;
    if (powerwriter_at_target_read(&g_channel, 0x08000000, 64, &block) && block) {
        /* block->m_buffer 中的数据长度为 block->m_size */
    }
    return 0;
}
```

串口接收线程收到数据后调用 `powerwriter_at_datain(&g_channel, data, size)`。
移植到新平台时只需实现 `GetSystemTick` 与 `ATSleep`，详见
[doc/INTEGRATION.md](doc/INTEGRATION.md)。

### Python

发布包提供独立可执行文件；如需嵌入 Python 程序，可直接使用 bridge 与高层客户端：

```python
from powerwriter_at import PowerWriterAT

with PowerWriterAT() as device:
    device.open_serial("COM23")
    info = device.get_writer_info()
    print(info.oem, info.sn)

    device.target_connect()
    data = device.target_read(0x08000000, 64)
    print(data.hex())
```

源码方式使用时先构建 bridge 库：

```bash
cd source/powerwriter_at_commander_python
./build_linux.sh      # 或 build_windows.bat / build_macos.sh
```

### C#

通过 P/Invoke 使用同一个 bridge 动态库（由 `powerwriter_at_core` 编译）：

```csharp
[DllImport("powerwriter_at", CallingConvention = CallingConvention.Cdecl)]
static extern IntPtr powerwriter_at_bridge_create(int encrypt, WriteCallback write,
                                 EventCallback evt, IntPtr user);
```

完整的结构体、回调与调用封装见
`source/powerwriter_at_commander_csharp/powerwriter_at_cli/Bridge.cs`。

### 脚本与流水线

任何语言都可以把 CLI 当作子进程集成，按退出码判断结果：

```bash
powerwriter_at_cli_python --port COM23 read 0x08000000 64 -o readback.bin
if [ $? -eq 0 ]; then
  echo "read ok"
fi
```

退出码：0 成功；1 设备/执行失败；2 参数解析错误；130 中断。

## 实现矩阵

| 版本 | 目录 | 形态 |
| --- | --- | --- |
| Python | `source/powerwriter_at_commander_python` | CLI + GUI + ctypes 桥接库 |
| Windows C++ | `source/powerwriter_at_commander_windows` | 原生 CLI |
| Linux C++ | `source/powerwriter_at_commander_linux` | 原生 CLI |
| macOS C++ | `source/powerwriter_at_commander_macos` | 原生 CLI |
| C# | `source/powerwriter_at_commander_csharp/powerwriter_at_cli` | .NET CLI（三平台） |
| Web | `source/powerwriter_at_commander_web` | 浏览器 Web Serial GUI（Chrome / Edge / Opera） |

各 CLI 实现的命令、参数、输出与退出码保持一致；三平台 C++ 共用
`source/powerwriter_at_commander_common`。Web 版复用同一协议行为，功能对齐桌面 GUI
的常用操作，通过 Web Serial 直接访问 USB-CDC AT 口。

## 架构

```text
powerwriter_at_core (C)
  帧格式 / CRC32 / AES128-CBC / 超时 / 响应类型校验
        │
        ├── Python bridge (C)  ── ctypes ──> Python CLI / GUI
        ├── 共享 C++ CLI       ── CMake ───> Windows / Linux / macOS 原生 CLI
        └── C# CLI             ── P/Invoke ─> bridge 动态库
```

## 目录结构

```text
source/
  powerwriter_at_core/                协议核心（C）
  powerwriter_at_commander_python/    Python CLI、GUI、bridge 与工具
  powerwriter_at_commander_common/    共享 C++ CLI
  powerwriter_at_commander_windows/   Windows 原生 CLI
  powerwriter_at_commander_linux/     Linux 原生 CLI
  powerwriter_at_commander_macos/     macOS 原生 CLI
  powerwriter_at_commander_csharp/    C# CLI
  powerwriter_at_commander_web/       Web GUI（Web Serial / TypeScript）
doc/                                  协议、CLI、构建、测试、集成文档
samples/                              示例工程（.pkg）
```

## 文档

| 文档 | 内容 |
| --- | --- |
| [doc/AT_PROTOCOL.md](doc/AT_PROTOCOL.md) | AT 命令帧结构、命令分类与字段定义 |
| [doc/I2C_PASSTHROUGH_DEVICE.md](doc/I2C_PASSTHROUGH_DEVICE.md) | I2C 透传扩展（501/502）设备端开发指南：线协议、状态/错误码、转发流程与验收 |
| [doc/TARGET_CHECKSUM_DEVICE.md](doc/TARGET_CHECKSUM_DEVICE.md) | 目标校验值读取扩展（503/504）设备端开发指南：线协议、状态/错误码、超时/index、固件流程与验收 |
| [doc/TARGET_ACTION_DEVICE.md](doc/TARGET_ACTION_DEVICE.md) | 目标动作扩展（505..510）设备端开发指南：PowerOnReset、进入测试模式、总线恢复的线协议、状态/错误码、超时/index、固件流程与验收 |
| [doc/CLI_REFERENCE.md](doc/CLI_REFERENCE.md) | 四端统一 CLI 参考 |
| [doc/INTEGRATION.md](doc/INTEGRATION.md) | C/C++、Python、C# 与脚本集成指南 |
| [doc/BUILDING.md](doc/BUILDING.md) | 构建矩阵（自行编译时参考） |
| [doc/TESTING.md](doc/TESTING.md) | 测试与验证方式（维护者参考） |
| [Python 用户手册](source/powerwriter_at_commander_python/docs/USER_MANUAL_zh-CN.md) | CLI / GUI 使用说明 |
| [发布自动化](.github/RELEASE_AUTOMATION.md) | 维护者文档：GitHub / Gitee 发布流程 |

## 质量与兼容性

- 四端命令、参数、输出与退出码遵循统一命令契约，自动对拍验证；
- 覆盖在线读写擦除、OptionByte、离线全链路、条码启动、广播、工厂测试、`benchmark`、
  I2C 透传扩展（标准 I2C 事务、设备侧索引参数、瑞萨模拟从机流程、NACK/超时/错误注入）、
  目标校验值读取扩展（4 字节校验值、超时/index、失败状态、旧固件不支持、加密会话）、
  目标动作扩展（PowerOnReset、进入测试模式、总线恢复、超时/index/模式/总线/SCL 脉冲参数、失败状态、旧固件不支持、加密会话）、
  `extension` 扩展命令集与 GUI 扩展分类（含扩展动作子页与条码启动移入扩展子页），以及超时、错误码、
  错误响应类型、坏 CRC、参数错误等异常路径；
- Windows / Linux / macOS 三平台构建与对拍由 CI 覆盖。

## 需求与问题反馈

使用中遇到问题或有功能需求，可直接提交，无需参与开发：

- GitHub Issues：<https://github.com/openpowerwriter/PowerWriter_AT_Command/issues>
- Gitee Issues：<https://gitee.com/openpowerwriter/PowerWriter_AT_Command/issues>
- 技术支持：<https://www.powerwriter.com>
- 作者：cshsoft (csh@icworkshop.com)

提交时建议附上：设备型号、固件版本、操作系统、使用的版本（`--version`）、完整命令与错误输出。

## 支持

- 文档中心：<https://docs.powerwriter.com>
- 官网：<https://www.powerwriter.com>
- GitHub：<https://github.com/openpowerwriter/PowerWriter_AT_Command>
- Gitee：<https://gitee.com/openpowerwriter/PowerWriter_AT_Command>
- 作者：cshsoft (csh@icworkshop.com)

## 许可证

MIT License，允许商业使用与修改，详见 [LICENSE](LICENSE)。
