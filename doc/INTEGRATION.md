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

> [!WARNING]
> I2C 透传为扩展命令，仅特定定制固件与特定定制芯片可用，不保证所有芯片/设备都支持，使用前请与技术支持确认。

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
- 需要关闭或重新初始化通道时先调用 `powerwriter_at_deinit()`，释放工程信息等动态缓存。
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

/* 离线工程：自动兼容旧固件（ATCmdRspProjectInfo 201）和新固件（ATCmdRspBlobObjectData 207 分片） */
S_ATCmdRspProjectInfoObject *project = NULL;
if (powerwriter_at_project_info(&g_channel, &project) && project) {
    /* 旧固件仅 m_activate / m_projectSize / m_projectCrc32 有效，m_projectName == NULL；
       新固件还可读取 m_projectName、m_option_byte_checksum、m_firmwares_info 等。
       对象/固件数组按实际大小动态分配，数量和总大小无主机固定上限；返回对象由 channel 持有，
       在下一次调用 powerwriter_at_project_info 前有效。 */
}
powerwriter_at_offline_start(&g_channel);

S_ATCmdStatus status;
powerwriter_at_offline_status(&g_channel, &status);

/* 不再使用 channel 或需要释放动态缓存时调用 */
powerwriter_at_deinit(&g_channel);
```

每个 API 返回 `bool`；失败后读取：

```c
E_ATCmdError error = powerwriter_at_last_error(&g_channel);
```

错误码描述由 `powerwriter_at_api.h` 提供：

```c
const char *powerwriter_at_error_text(E_ATCmdError error); /* 常量字符串，永不返回 NULL */
const char *description = powerwriter_at_error_text(error);
```

未知错误码返回 `"Unknown error"`。CLI、GUI 与 Web 的终端/消息通知统一以
`[XXXX] ： 错误描述` 输出（`XXXX` 为至少 4 位大写十六进制错误码，`：` 为全角冒号），
同时保留原有错误码与退出码不变。

### 1.4 移植到新平台

协议核心依赖以下平台函数与内存钩子（`powerwriter_at_porting.h`）：

```c
uint32_t GetSystemTick(void);  /* 单调递增，单位毫秒 */
void ATSleep(uint32_t ms);     /* 休眠指定毫秒 */
uint32_t GetCrc32(const void *data, size_t size);
void *PowerWriterATMemoryAllocate(size_t size);
void PowerWriterATMemoryFree(void *pointer);
```

- Windows：`GetTickCount64` + `Sleep`；
- POSIX：`clock_gettime(CLOCK_MONOTONIC)` + `nanosleep`；
- 裸机：基于 SysTick 或硬件定时器实现。

`GetCrc32` 可直接调用 `3rd/crc/crc32.c`。
`PowerWriterATMemoryAllocate` / `PowerWriterATMemoryFree` 用于离线工程信息对象和固件数组的动态分配
（没有固定数量/大小上限）；默认实现为 `malloc/free`，嵌入式平台可映射到自身堆，分配失败返回 `NULL`
时核心返回 `ATErrorStorageLess`。使用完通道或重新初始化前调用 `powerwriter_at_deinit()` 释放缓存。

### 1.5 加密

默认关闭。编译时定义 `POWERWRITER_AT_ENCRYPT_ENABLE` 开启 AES128-CBC，默认密钥与 IV 位于
`powerwriter_at_config.h`。

如需运行时配置密钥，替换链接时的 `powerwriter_at_encrypt()` 实现，或直接使用 bridge
动态库的 `powerwriter_at_bridge_set_encrypt_key_iv()`。

### 1.6 I2C 透传扩展（501/502）

> [!WARNING]
> I2C 透传为扩展命令，仅特定定制固件与特定定制芯片可用，不保证所有芯片/设备都支持，使用前请与技术支持确认。

协议核心在 `powerwriter_at_api.h` 提供两个业务 API 与一个状态文本函数：

```c
bool powerwriter_at_i2c_write(
    S_ATChannel *ch,
    uint32_t flags, uint32_t slave_address,
    uint32_t access_address, uint32_t access_address_length,
    const void *write_data, size_t write_length,
    uint32_t clock_khz, uint32_t timeout_ms,
    uint32_t index, E_ATI2cStatus *status);

bool powerwriter_at_i2c_read(
    S_ATChannel *ch,
    uint32_t flags, uint32_t slave_address,
    uint32_t access_address, uint32_t access_address_length,
    void *read_buffer, size_t read_buffer_size,
    uint32_t requested_length, size_t *read_length,
    uint32_t clock_khz, uint32_t timeout_ms,
    uint32_t index, E_ATI2cStatus *status);

const char *powerwriter_at_i2c_status_text(E_ATI2cStatus status);
```

调用示例：

```c
uint8_t buffer[256];
size_t received = 0;
E_ATI2cStatus status = ATI2cStatusOk;

/* 写：slave=0x50，access-address=0x10（1 字节前缀），数据 0xA5，400 kHz，总线超时 2000 ms，
 * index=2 为设备侧辅助参数（例如多通道烧录器通道号，不发送到 I2C 从机；不需要时传 0） */
if (!powerwriter_at_i2c_write(&g_channel, ATI2cFlagNone, 0x50, 0x10, 1,
                              "\xA5", 1, 400, 2000, 2, &status)) {
    E_ATCmdError error = powerwriter_at_last_error(&g_channel);
    /* status 为 E_ATI2cStatus，error 为 E_ATCmdError */
}

/* 读：带访问地址前缀 + Repeated START，读 4 字节；默认 100 kHz / 1000 ms 传 0 即可，index=0 */
if (powerwriter_at_i2c_read(&g_channel, ATI2cFlagRepeatedStart, 0x50, 0x10, 1,
                            buffer, sizeof(buffer), 4, &received, 0, 0, 0, &status)) {
    /* 成功：buffer[0..received-1]，received == 4 */
} else if (received > 0) {
    /* 收到合法的设备非 OK 响应且携带部分读数据：buffer[0..received-1] 有效 */
}
```

参数与边界（与 CLI/GUI 共用同一契约）：

| 参数 | 取值范围 / 默认值 | 说明 |
| --- | --- | --- |
| `flags` | `ATI2cFlagTenBitAddress`(0x01)、`ATI2cFlagRepeatedStart`(0x02) | 写 API 仅接受 `TenBitAddress`（传 `RepeatedStart` 被判非法）；读 API 两者均可 |
| `slave_address` | 7 位 `0x00`..`0x7F`；10 位 `0x000`..`0x3FF`（置 10 位标志） | 未左移地址，驱动负责加 R/W 位 |
| `access_address` / `access_address_length` | `length` 0..4；`address` 的低 `length` 字节按 MSB 在前发送 | `length=0` 忽略 `address` 且不发前缀；1..3 字节时值不得越出该长度 |
| `write_data` / `write_length` | 0..256；`write_length=0` 时 `write_data` 可为 NULL | 写数据最多一页（256 字节）；`access_address_length=0` 且 `write_length=0` 为地址探测；`access_address_length>0` 且 `write_length=0` 为仅写访问地址前缀 |
| `read_buffer` / `read_buffer_size` / `requested_length` / `read_length` | `requested_length` 1..256；`read_buffer_size >= requested_length` | 缓冲区与 `read_length` 指针不能为空；`read_length` 输出实际有效字节数 |
| `clock_khz` | 0..3400；0 = 默认 100 kHz | 请求 SCL 频率（kHz）；设备不支持该频率时返回 `ATI2cStatusNotSupported` |
| `timeout_ms` | 0..60000；0 = 默认 1000 ms | 设备总线超时（ms）；主机等待超时 = `5000 + 有效超时` ms |
| `index` | uint32 `0..0xFFFFFFFF`；默认 `0` | 设备侧辅助索引（不透明）：仅传给 PowerWriter 设备固件（例如一对多烧录器的通道索引），**绝不发送到 I2C 从机**，不进入地址/访问地址/写读数据流；设备固件可自用或忽略，也可按自身策略返回 `InvalidParameter`/`NotSupported`。C API 参数类型为 `uint32_t`，任意取值均合法 |

- 请求属性头为 36 字节（9 个 uint32，`m_index` 位于偏移 32，`m_writeData` 位于偏移 36），
  `m_cmdSize = 36 + write_length`（最大 292），响应仍固定 268 字节且不回显 index。
- 单次调用最多写 256 字节数据（加最多 4 字节访问地址前缀，总线上写阶段最多 260 字节）或读 256 字节；
  **不会自动分包**，更长的连续传输由应用拆成多次调用。
- 写操作直接作用于总线并立即生效。
- `ATI2cFlagRepeatedStart` 仅在写阶段与读阶段同时存在时生效；直接读（无访问地址前缀）时忽略。

返回值与状态/错误处理：

- 两个 API 仅在设备返回 `ATI2cStatusOk`（且长度完整一致）时返回 `true`；其它情况返回 `false`。
- `status` 为可选输出，接收 `E_ATI2cStatus`（0..10 以及主机侧 `ATI2cStatusUnknown`）；
  `powerwriter_at_last_error(&g_channel)` 给出 `E_ATCmdError`。扩展错误码（独立区间 `3000` 起）：
  `ATErrorI2cInvalidParameter(3004)`、`ATErrorI2cAddressNack(3005)`、`ATErrorI2cAccessNack(3006)`、
  `ATErrorI2cDataNack(3007)`、`ATErrorI2cBusError(3008)`、`ATErrorI2cArbitrationLost(3009)`、
  `ATErrorI2cNotSupported(3010)`；原有错误码（如 `ATErrorTimeout(13)`、`ATErrorBusy(3)`、
  `ATErrorSize(37)`、`ATErrorPacket(39)`、`ATErrorCmd(43)`、`ATErrorNullValue(44)`）复用。
- 设备状态到 `lastError` 的映射：0→0、1→3004、2→3005、3→3006、4→3007、5→13、6→3008、7→3009、8→3010、
  9→3、10 或未知/畸形响应→39。
- **部分读行为**：如果收到合法的 502 响应但设备状态非 OK 且 `m_readLength > 0`，API 返回 `false`，
  `status` 为对应失败状态，`read_buffer` 前 `*read_length` 字节为失败前的部分读数据（`*read_length` 为实际字节数）。
  传输层失败（无有效响应、响应类型/长度畸形、主机等待超时等）时 `read_buffer` 保持不变且 `*read_length = 0`。
- 参数非法时不会发送任何命令：本地校验失败 `status = ATI2cStatusInvalidParameter`，
  `lastError` 为 `ATErrorI2cInvalidParameter(3004)`（越界/未知标志等）、`ATErrorSize(37)`
  （`write_length > 256` 或 `read_buffer_size < requested_length`）或 `ATErrorNullValue(44)`（空指针）；
  读 API 的 `requested_length` 为 0 或 >256 时为 `ATErrorI2cInvalidParameter(3004)`。
- 设备未实现扩展（对 501 回复 `ATCmdStatusError(ATErrorCmd=43)`）：API 返回 `false`，
  `status = ATI2cStatusNotSupported`，`lastError = ATErrorCmd(43)`。
- 线程模型：协议核心不提供内部互斥；同一 `S_ATChannel` 上一次只能有一条命令在途。
  接收线程只调用 `powerwriter_at_datain`，命令线程串行调用包括 `i2c_write/read` 在内的 API，
  不要与其它 API 并发调用。
- 上层应用应优先使用业务 API（C 核心 `powerwriter_at_i2c_*`、Python `PowerWriterAT.i2c_*`、
  CLI/GUI）；`S_ATCmdI2cTransfer` / `S_ATCmdRspI2cTransfer` 是线协议结构，仅在实现自有主机/设备固件时直接使用。

### 1.7 目标校验值读取扩展（503/504）

> [!WARNING]
> 目标校验值读取为扩展命令，仅特定定制固件与特定定制芯片可用，不保证所有芯片/设备都支持，使用前请与技术支持确认。

协议核心在 `powerwriter_at_api.h` 提供业务 API 与状态文本函数：

```c
bool powerwriter_at_target_read_checksum(
    S_ATChannel *ch,
    uint32_t timeout_ms,
    uint32_t index,
    uint32_t *checksum,
    E_ATTargetChecksumStatus *status);

const char *powerwriter_at_target_checksum_status_text(
    E_ATTargetChecksumStatus status);
```

调用示例：

```c
uint32_t checksum = 0;
E_ATTargetChecksumStatus status = ATTargetChecksumStatusOk;

/* timeout_ms=0 使用默认 3000 ms；index=2 为设备侧辅助/通道参数（不发送到目标芯片） */
if (powerwriter_at_target_read_checksum(&g_channel, 3000, 2, &checksum, &status)) {
    printf("Target checksum: 0x%08X\n", (unsigned int)checksum);
} else {
    E_ATCmdError error = powerwriter_at_last_error(&g_channel);
    /* status 为 E_ATTargetChecksumStatus，error 为 E_ATCmdError */
}
```

参数与边界（与 CLI/GUI 共用同一契约）：

| 参数 | 取值范围 / 默认值 | 说明 |
| --- | --- | --- |
| `timeout_ms` | 0..120000；0 = 默认 3000 ms | 设备侧操作超时（ms），覆盖烧录器或目标芯片读取/计算校验值的全过程；主机等待超时 = `5000 + 有效超时` ms（默认 8000 ms，最大 125000 ms） |
| `index` | uint32 `0..0xFFFFFFFF`；默认 `0` | 设备侧辅助/通道索引（不透明）：仅传给 PowerWriter 设备固件，不发送到目标芯片，不改变校验值计算；设备固件可自用或忽略，也可按自身策略返回 `InvalidParameter`/`NotSupported`。C API 参数类型为 `uint32_t`，任意取值均合法 |
| `checksum` | 输出 4 字节校验值（uint32） | 成功时写入校验值；失败时置 0；不能为 NULL（否则 `lastError=ATErrorNullValue(44)`） |
| `status` | 可选输出 `E_ATTargetChecksumStatus` | 成功为 `Ok(0)`；设备失败为对应状态；本地校验失败为 `InvalidParameter(1)`；传输失败按 `lastError` 映射 |

- 请求固定 8 字节（`m_timeoutMs` 偏移 0、`m_index` 偏移 4），响应固定 8 字节（`m_status` 偏移 0、`m_checksum` 偏移 4），
  `m_cmdSize = 8`，未加密/加密 `frameLength = 28`；504 响应不回显 index。
- 有效超时 = `timeout_ms ? timeout_ms : 3000`。`timeout_ms > 120000` 时本地拒绝，不发送命令：
  `status = ATTargetChecksumStatusInvalidParameter`，`lastError = ATErrorTargetChecksumInvalidParameter(3011)`。
- 仅在设备返回 `m_status == ATTargetChecksumStatusOk` 时 API 返回 `true` 并写出 `*checksum`；
  其它设备状态返回 `false` 并将 `*checksum` 置 0。
- 设备状态到 `lastError` 的映射：0→0、1→`ATErrorTargetChecksumInvalidParameter(3011)`、
  2→`ATErrorTimeout(13)`、3→`ATErrorBusy(3)`、4→`ATErrorTargetChecksumNotSupported(3012)`、
  5→`ATErrorTargetChecksumFailed(3013)`、6/未知/畸形响应→`ATErrorPacket(39)`。
- 设备未实现扩展（对 503 回复 `ATCmdStatusError(ATErrorCmd=43)`）：API 返回 `false`，
  `status = ATTargetChecksumStatusNotSupported`，`lastError = ATErrorCmd(43)`。
- 本地空 `checksum` 指针：`lastError = ATErrorNullValue(44)`，`status = InvalidParameter`。
- 线程模型与 I2C 扩展相同：同一 `S_ATChannel` 上一次只能有一条命令在途；不要与其它 API 并发调用。
- CLI/GUI 已实现 `extension target-checksum`（兼容旧写法 `target-checksum` / `-target-checksum`）、
  Python `PowerWriterAT.target_read_checksum()` 与 Web `PowerWriterClient.targetReadChecksum()`；
  GUI 位于 **扩展 → 目标校验值** 子页。

### 1.8 目标动作扩展（505..510）

> [!WARNING]
> 目标动作为扩展命令，仅特定定制固件与特定定制芯片可用，不保证所有芯片/设备都支持，使用前请与技术支持确认。

协议核心在 `powerwriter_at_api.h` 提供三条目标动作 API 与状态文本函数：

```c
bool powerwriter_at_target_power_on_reset(
    S_ATChannel *ch,
    uint32_t timeout_ms,
    uint32_t index,
    E_ATTargetActionStatus *status);

bool powerwriter_at_target_enter_test_mode(
    S_ATChannel *ch,
    uint32_t timeout_ms,
    uint32_t index,
    uint32_t mode,
    E_ATTargetActionStatus *status);

bool powerwriter_at_bus_recover(
    S_ATChannel *ch,
    uint32_t timeout_ms,
    uint32_t index,
    uint32_t bus,
    uint32_t scl_pulses,
    E_ATTargetActionStatus *status);

const char *powerwriter_at_target_action_status_text(
    E_ATTargetActionStatus status);
```

调用示例：

```c
E_ATTargetActionStatus status = ATTargetActionStatusOk;

/* 板级 PowerOnReset；timeout_ms=0 使用默认 3000 ms；index 仅传给设备固件 */
if (!powerwriter_at_target_power_on_reset(&g_channel, 3000, 2, &status)) {
    E_ATCmdError error = powerwriter_at_last_error(&g_channel);
    /* status 为 E_ATTargetActionStatus，error 为 E_ATCmdError */
}

/* 进入测试模式（mode=0 为固件默认测试模式） */
if (!powerwriter_at_target_enter_test_mode(&g_channel, 3000, 2, 0, &status)) {
    /* 处理失败 */
}

/* 恢复 I2C 总线（bus=0；scl_pulses=0 使用默认 9） */
if (!powerwriter_at_bus_recover(&g_channel, 3000, 2, 0, 9, &status)) {
    /* 处理失败 */
}
```

参数与边界（与 CLI/GUI 共用同一契约）：

| 参数 | 取值范围 / 默认值 | 说明 |
| --- | --- | --- |
| `timeout_ms` | 0..120000；0 = 默认 3000 ms | 设备侧动作超时（ms），覆盖动作全过程；主机等待超时 = `5000 + 有效超时` ms（默认 8000 ms，最大 125000 ms） |
| `index` | uint32 `0..0xFFFFFFFF`；默认 `0` | 设备侧辅助/通道索引（不透明）：仅传给 PowerWriter 设备固件，不发送到目标芯片；设备固件可自用或忽略，也可按自身策略返回 `InvalidParameter`/`NotSupported` |
| `mode` | uint32 `0..0xFFFFFFFF`；0 = 固件默认测试模式 | 仅 `enter_test_mode` 使用；由设备定义，不支持的取值由设备返回 `NotSupported` |
| `bus` | uint32 `0..0xFFFFFFFF`；0 = 默认 I2C 总线 | 仅 `bus_recover` 使用；由设备定义，不支持的总线由设备返回 `NotSupported` |
| `scl_pulses` | 0..255；0 = 默认 9 | 仅 `bus_recover` 使用；大于 255 时本地拒绝，不发送命令 |
| `status` | 可选输出 `E_ATTargetActionStatus` | 成功为 `Ok(0)`；设备失败为对应状态；本地校验失败为 `InvalidParameter(1)`；传输失败按 `lastError` 映射 |

- 请求属性固定为 8 字节（PowerOnReset：`timeoutMs`、`index`）、12 字节（EnterTestMode：增加 `mode`）或
  16 字节（BusRecover：增加 `bus`、`sclPulses`），响应固定 8 字节（`m_status`、`m_reserved`），
  `m_reserved` 由固件写 0，主机忽略；响应不回显 index。
- 有效超时 = `timeout_ms ? timeout_ms : 3000`。`timeout_ms > 120000` 或 `bus_recover` 的
  `scl_pulses > 255` 时本地拒绝，不发送命令：`status = ATTargetActionStatusInvalidParameter`，
  `lastError = ATErrorTargetActionInvalidParameter(3014)`。
- 仅在设备返回 `m_status == ATTargetActionStatusOk` 时 API 返回 `true`；其它设备状态返回 `false`。
- 设备状态到 `lastError` 的映射：0→0、1→`ATErrorTargetActionInvalidParameter(3014)`、
  2→`ATErrorTimeout(13)`、3→`ATErrorBusy(3)`、4→`ATErrorTargetActionNotSupported(3015)`、
  5→`ATErrorTargetActionFailed(3016)`、6/未知/畸形响应→`ATErrorPacket(39)`。
- 设备未实现扩展（对 505/507/509 回复 `ATCmdStatusError(ATErrorCmd=43)`）：API 返回 `false`，
  `status = ATTargetActionStatusNotSupported`，`lastError = ATErrorCmd(43)`。
- 异常模型：传输失败（无有效响应、响应类型/长度畸形、主机等待超时等）按 `lastError` 映射为
  `Timeout`/`NotSupported`/`Busy`/`TransportError`，并保留原始 `lastError`。
- 线程模型与 I2C/目标校验值扩展相同：同一 `S_ATChannel` 上一次只能有一条命令在途；不要与其它 API 并发调用。
- 各端入口：
  - CLI：`extension power-on-reset`、`extension enter-test-mode`、`extension bus-recover`（也支持对应子命令写法）；
  - Python：`PowerWriterAT.target_power_on_reset(timeout_ms=0, index=0)`、
    `target_enter_test_mode(timeout_ms=0, index=0, mode=0)`、
    `bus_recover(timeout_ms=0, index=0, bus=0, scl_pulses=0)`，失败抛出 `PowerWriterTargetActionError`（含 `action_status`）；
  - Web：`PowerWriterClient.targetPowerOnReset(options)`、`targetEnterTestMode(options)`、`busRecover(options)`，
    失败抛出 `PowerWriterTargetActionError`（含 `actionStatus`）；
  - GUI：**扩展 → 扩展动作** 子页（Web `?tab=extensions&ext=actions`）。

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

I2C 透传扩展的 bridge 导出（`powerwriter_at_bridge.h`，扩展命令仅特定设备/固件支持）：

```c
int powerwriter_at_bridge_i2c_write(
    void *handle, uint32_t flags, uint32_t slave_address,
    uint32_t access_address, uint32_t access_address_length,
    const uint8_t *data, uint32_t data_length,
    uint32_t clock_khz, uint32_t timeout_ms, uint32_t index,
    uint32_t *status);

int powerwriter_at_bridge_i2c_read(
    void *handle, uint32_t flags, uint32_t slave_address,
    uint32_t access_address, uint32_t access_address_length,
    uint8_t *buffer, uint32_t buffer_size, uint32_t requested_length,
    uint32_t *actual_length, uint32_t clock_khz, uint32_t timeout_ms,
    uint32_t index, uint32_t *status);
```

返回 1 表示 `ATI2cStatusOk`，0 表示失败；`status` 输出 `E_ATI2cStatus` 线值（可选）；
失败后通过 `powerwriter_at_bridge_last_error(handle)` 查询 `E_ATCmdError`。参数与状态语义与 1.6 节完全一致。

bridge 同时导出 `const char *powerwriter_at_bridge_error_text(uint32_t error)`，
返回与 `powerwriter_at_error_text()` 一致的常量描述字符串。

### 2.3 I2C 透传扩展

> [!WARNING]
> I2C 透传为扩展命令，仅特定定制固件与特定定制芯片可用，不保证所有芯片/设备都支持，使用前请与技术支持确认。

```python
from powerwriter_at import PowerWriterAT, I2cFlag, PowerWriterI2cError

with PowerWriterAT() as device:
    device.open_serial("COM23", baudrate=9600)

    # 写：access-address=0x10，写 1 字节 0xA5，400 kHz；index=0 表示默认/不使用设备侧索引
    device.i2c_write(0x50, b"\xA5", access_address=0x10, access_address_length=1,
                     clock_khz=400, index=0)

    # 读：带访问地址前缀（flags=None 且 access_address_length>0 时默认使用 Repeated START）
    data = device.i2c_read(0x50, 4, access_address=0x10, access_address_length=1)
    print(data.hex())

    # 设备侧索引示例（例如多通道烧录器的通道 2）；仅传给 PowerWriter 设备
    device.i2c_write(0x50, b"\xA5", access_address=0x10, access_address_length=1, index=2)
    data = device.i2c_read(0x50, 4, access_address=0x10, access_address_length=1, index=2)

    # 直接读（无访问地址前缀）、指定 10 位地址/时钟/超时
    raw = device.i2c_read(0x50, 8, access_address_length=0, clock_khz=400, timeout_ms=2000)

    # STOP + START 代替 Repeated START
    try:
        value = device.i2c_read(0x7F, 1, access_address=0x00, access_address_length=1,
                                flags=0)
    except PowerWriterI2cError as exc:
        print("I2C failed:", exc.code, exc.i2c_status, exc)
```

- `i2c_write(slave_address, data=b"", access_address=0, access_address_length=0, flags=0,
  clock_khz=0, timeout_ms=0, index=0)`：写数据为空且 `access_address_length=0` 时为地址探测；
  `access_address_length>0` 且数据为空时为仅写访问地址前缀。**注意 Python 客户端方法默认 `access_address_length=0`**
  （CLI 默认 `--access-address-length 1`、`--clock 100`、`--timeout 1000`）。
- `i2c_read(slave_address, length, access_address=0, access_address_length=0, flags=None,
  clock_khz=0, timeout_ms=0, index=0) -> bytes`：`flags=None` 时，`access_address_length > 0` 自动使用
  `I2cFlag.REPEATED_START`，否则不带标志；传显式 `I2cFlag` 可覆盖。
- `index` 为设备侧辅助索引（`0..0xFFFFFFFF`，默认 0）：只传给 PowerWriter 设备，不发送到 I2C 从机。
  客户端在本地校验范围，越界时抛出 `PowerWriterATError`（`ATError.SIZE`），消息为
  `I2C index must be 0..0xFFFFFFFF`；日志/输出包含 index。`i2c_write`/`i2c_read` 示例：
  `device.i2c_write(0x50, b"\xA5", access_address=0x10, access_address_length=1, index=2)`、
  `device.i2c_read(0x50, 4, access_address=0x10, access_address_length=1, index=2)`。
- 失败时抛出 `PowerWriterI2cError`（继承 `PowerWriterATError`），包含 `.code`（`E_ATCmdError`）与
  `.i2c_status`（`E_ATI2cStatus`）；本地参数校验失败可能直接抛出 `PowerWriterATError` 或
  `PowerWriterI2cError`，调用方按 `PowerWriterATError` 捕获即可。读取失败时 Python 高层客户端不返回
  部分数据；需要保留部分读数据请使用 C 核心 API 或 bridge。
- 单次最多一页 256 字节（写可带 4 字节前缀），不自动分包；参数范围与 C 核心一致（见 1.6 节）。

### 2.4 文件与打包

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
- I2C 透传扩展可通过同一 bridge 动态库的 `powerwriter_at_bridge_i2c_write` /
  `powerwriter_at_bridge_i2c_read` 导出调用（声明见 2.2 节与 `powerwriter_at_bridge.h`，其中 `index`
  参数位于 `status` 之前，表示设备侧辅助索引 0..0xFFFFFFFF，不发送到 I2C 从机），
  注意扩展命令仅特定设备/固件支持（见 1.6 节）。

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
| I2C 透传报 `NotSupported` | 设备/固件未实现扩展命令 501/502，或请求的 10 位地址/Repeated START/时钟不支持；联系技术支持确认 |
| I2C 报 `AddressNack` / `AccessNack` / `DataNack` | 检查从机地址（未左移）、接线、上拉、访问地址前缀长度与从机是否就绪 |
| I2C 报 `Timeout` | 检查从机是否拉低/时钟拉伸超时、总线是否被占用，必要时增大 `timeout`（最大 60000 ms） |
| 目标校验值报 `NotSupported` | 设备/固件未实现扩展命令 503/504，或目标/芯片不支持该校验方式；联系技术支持确认 |
| 目标校验值报 `Failed` / `Timeout` | 检查目标连接与供电；校验值由烧录器或目标芯片计算，必要时增大 `timeout`（默认 3000 ms，最大 120000 ms） |
| 目标动作报 `NotSupported` | 设备/固件未实现扩展命令 505..510，或 `enter-test-mode` 的 `mode` / `bus-recover` 的 `bus` 不被设备支持；联系技术支持确认 |
| 目标动作报 `InvalidParameter` | 检查 `timeout`（0..120000）、`index`（0..0xFFFFFFFF）、`scl-pulses`（0..255）与设备的 index 策略 |
| 目标动作报 `Failed` / `Timeout` | 检查目标供电/复位/总线接线；必要时增大 `timeout`（默认 3000 ms，最大 120000 ms）；`bus-recover` 超时检查 SCL/SDA 是否被从机拉低 |

## 6. 相关文档

- [AT 协议](AT_PROTOCOL.md)
- [CLI 参考](CLI_REFERENCE.md)
- [构建指南](BUILDING.md)
- [测试指南](TESTING.md)
