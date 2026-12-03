# 集成指南

本文说明如何把 PowerWriter AT 集成到你自己的软件中。可按语言与集成深度选择：

> [!IMPORTANT]
> PowerWriter AT 功能默认关闭。使用本工具前，请先打开 PowerWriter 客户端软件，进入 **设置 → 设备首选项** 开启 AT 功能。未开启时，电脑可能无法发现设备，或无法建立 AT 串口连接。

| 方式 | 适用场景 | 依赖 |
| --- | --- | --- |
| C / C++ 直接链接协议核心 | 需要完全控制传输与线程 | C11 编译器 |
| Python bridge / 高层客户端 | 快速开发、脚本、生产工具 | Python 3.8+ |
| C# P/Invoke | .NET 桌面应用或服务 | .NET 7+ |
| CLI 子进程 | 任意语言、流水线与自动化 | 发布包可执行文件 |

## 1. C / C++ 集成

### 1.1 源码清单

```text
powerwriter_at_core/
  powerwriter_at_api.c     组帧、CRC、超时、响应校验
  powerwriter_at_cert.c    AES128-CBC（编译期默认密钥）
  powerwriter_at_porting.c 平台函数（可替换）
  powerwriter_at_utils.c   工具函数
  3rd/aes/                  AES 实现
  3rd/crc/                  CRC32 实现
```

`powerwriter_at_samples.c` 提供完整调用顺序示例，可按需编译或删除。
`powerwriter_at_samples.c` 依赖打印函数，嵌入到无标准库环境时可移除。

### 1.2 初始化

```c
#include "powerwriter_at_api.h"

static S_ATChannel g_channel;

static bool at_stream_out(S_ATCmdFrame *frame, int timeout_ms)
{
    (void)timeout_ms;
    return serial_write(frame, frame->m_frameLength);
}

static void at_event_out(void *object, S_ATCmdEvent event)
{
    (void)object;
    (void)event;
}

bool at_open(void)
{
    return powerwriter_at_init(&g_channel, false, at_stream_out, at_event_out);
}
```

- `powerwriter_at_init` 的第二个参数为是否启用加密会话。
- `at_stream_out` 在调用线程中执行，必须同步把整帧写入传输层。
- 串口接收线程（或中断）收到任意字节后调用：

```c
powerwriter_at_datain(&g_channel, data, size);
```

协议核心不创建线程，线程模型由集成方决定。多数平台采用“一个接收线程 + 一个命令线程”：
接收线程只调用 `powerwriter_at_datain`，命令线程串行调用 API。

### 1.3 常用调用

```c
/* 设备信息与配置 */
S_ATCmdRspWriterInfo info;
S_ATCmdRspWriterCfg config;
powerwriter_at_get_writer_info(&g_channel, &info);
powerwriter_at_get_writer_config(&g_channel, &config);

/* 在线操作 */
powerwriter_at_target_connect(&g_channel);
powerwriter_at_target_status(&g_channel);

S_ATCmdRspTargetChipID chip;
powerwriter_at_target_id(&g_channel, &chip);

S_ATCmdRspTargetMemory *block = NULL;
if (powerwriter_at_target_read(&g_channel, 0x08000000, 64, &block) && block) {
    /* block->m_size 字节，位于 block->m_buffer */
}

powerwriter_at_target_write_prepare(&g_channel, 256);
powerwriter_at_target_write(&g_channel, 0x08001000, buffer, 256);

/* 离线工程 */
S_ATCmdRspProjectInfo *project = NULL;
powerwriter_at_project_info(&g_channel, &project);
powerwriter_at_offline_start(&g_channel);

S_ATCmdStatus status;
powerwriter_at_offline_status(&g_channel, &status);
```

每个 API 返回 `bool`；失败后读取：

```c
E_ATCmdError error = powerwriter_at_last_error(&g_channel);
```

### 1.4 移植到新平台

协议核心只依赖三个平台函数（`powerwriter_at_porting.h`）：

```c
uint32_t GetSystemTick(void);  /* 单调递增，单位毫秒 */
void ATSleep(uint32_t ms);     /* 休眠指定毫秒 */
uint32_t GetCrc32(const void *data, size_t size);
```

- Windows：`GetTickCount64` + `Sleep`；
- POSIX：`clock_gettime(CLOCK_MONOTONIC)` + `nanosleep`；
- 裸机：基于 SysTick 或硬件定时器实现。

`GetCrc32` 可直接调用 `3rd/crc/crc32.c`。

### 1.5 加密

默认关闭。编译时定义 `POWERWRITER_AT_ENCRYPT_ENABLE` 开启 AES128-CBC，默认密钥与 IV 位于
`powerwriter_at_config.h`。

如需运行时配置密钥，替换链接时的 `powerwriter_at_encrypt()` 实现，或直接使用 bridge
动态库的 `powerwriter_at_bridge_set_encrypt_key_iv()`。

## 2. Python 集成

### 2.1 高层客户端

```python
from powerwriter_at import PowerWriterAT, PowerWriterATError

with PowerWriterAT() as device:
    device.open_serial("COM23", baudrate=9600)
    info = device.get_writer_info()
    print(info.oem, info.sn)

    device.target_connect()
    if device.target_status():
        print(device.target_get_id().hex)

    data = device.target_read(0x08000000, 64)
    print(data.hex())

    try:
        device.target_erase(10000)
    except PowerWriterATError as exc:
        print("erase failed:", exc)
```

- `PowerWriterAT` 支持上下文管理器，退出时自动关闭串口并销毁通道。
- 所有 API 在失败时抛出 `PowerWriterATError`，包含错误码、名称与描述。
- 加密会话：

```python
device = PowerWriterAT(
    encrypt=True,
    encrypt_key="00112233445566778899AABBCCDDEEFF",
    encrypt_iv="0102030405060708090A0B0C0D0E0F10",
)
```

### 2.2 使用 bridge 动态库

如果只想要底层能力，bridge 暴露扁平 C ABI：

```c
void *powerwriter_at_bridge_create(int encrypt, POWERWRITER_AT_WRITE_CB write_cb,
                  POWERWRITER_AT_EVENT_CB event_cb, void *user);
int   powerwriter_at_bridge_feed(void *handle, const uint8_t *data, uint32_t size);
```

Python 的 `powerwriter_at.ffi.Bridge` 与 C# 的 `Bridge.cs` 都是该 ABI 的封装，可作为其他语言的参考。

### 2.3 文件与打包

`build_exe.py` 使用 PyInstaller 生成独立可执行文件，已内置 bridge 库与 Python 运行时。
发布包无需目标机安装 Python。

## 3. C# 集成

C# 通过 P/Invoke 使用 bridge 动态库（`powerwriter_at.dll` / `libpowerwriter_at.so` /
`libpowerwriter_at.dylib`）。

```csharp
[StructLayout(LayoutKind.Sequential, Pack = 1)]
internal struct WriterInfo
{
    public fixed byte Oem[8];
    public fixed byte Sn[32];
    public fixed byte HardwareVersion[8];
    public fixed byte BootloaderVersion[8];
    public fixed byte InterfaceVersion[8];
}

[UnmanagedFunctionPointer(CallingConvention.Cdecl)]
internal delegate int WriteCallback(IntPtr user, IntPtr frame, uint size, int timeoutMs);

[DllImport("powerwriter_at", CallingConvention = CallingConvention.Cdecl)]
internal static extern IntPtr powerwriter_at_bridge_create(int encrypt, WriteCallback write,
                                          EventCallback evt, IntPtr user);

[DllImport("powerwriter_at", CallingConvention = CallingConvention.Cdecl)]
internal static extern int powerwriter_at_bridge_get_writer_info(IntPtr handle, out WriterInfo info);

[DllImport("powerwriter_at", CallingConvention = CallingConvention.Cdecl)]
internal static extern int powerwriter_at_bridge_feed(IntPtr handle, byte[] data, uint size);
```

- 结构体必须使用 `Pack = 1`。
- 委托实例需要保持引用，避免被回收。
- 接收线程收到字节后调用 `powerwriter_at_bridge_feed`。
- 完整参考实现见 `source/powerwriter_at_commander_csharp/powerwriter_at_cli/Bridge.cs`。

## 4. CLI 子进程集成

任何语言都可以直接调用可执行文件：

```bash
powerwriter_at_cli_python --port COM23 info --config
powerwriter_at_cli_python --port COM23 read 0x08000000 64 -o readback.bin
powerwriter_at_cli_python --port COM23 write 0x08001000 app.bin --verify -y
```

退出码：

| 退出码 | 含义 |
| --- | --- |
| 0 | 成功 |
| 1 | 设备错误、执行失败、用户取消、文件错误 |
| 2 | 参数解析错误 |
| 130 | 中断 |

脚本集成时建议显式传 `--port`，破坏性命令加 `-y`。

## 5. 常见问题

| 现象 | 原因与处理 |
| --- | --- |
| 打开串口失败 | 端口被占用或无权限；Linux 加入 `dialout` 组 |
| 命令超时 | 检查串口收发线程是否把数据传入 `powerwriter_at_datain` |
| 加密会话超时 | 确认设备已启用加密，密钥与 IV 一致 |
| 动态库加载失败 | 库名/路径或架构不匹配；确保与进程位数一致 |
| 工程加载报 0x21 | 工程 OEM 与设备型号/固件不匹配，用官方工具重新导出 |
| 目标连接失败 0x09 | 检查目标供电与接线，重新 `connect` |

## 6. 相关文档

- [AT 协议](AT_PROTOCOL.md)
- [CLI 参考](CLI_REFERENCE.md)
- [构建指南](BUILDING.md)
- [测试指南](TESTING.md)
