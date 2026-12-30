# 测试指南

测试体系分为四层：Python 单元测试、真机 golden 校验、设备模拟器注入、四端 CLI 对拍。

## 1. Python 单元测试

```bash
cd source/powerwriter_at_commander_python
python -m unittest discover -s tests
```

覆盖：C bridge、帧解析、CLI 参数、GUI 模拟、Intel HEX、串口后端等。

### 1.1 I2C 透传扩展测试

> [!WARNING]
> I2C 透传为扩展命令，仅特定定制固件与特定定制芯片可用，不保证所有芯片/设备都支持，使用前请与技术支持确认。

I2C 透传（`ATCmdI2cTransfer = 501` / `ATCmdRspI2cTransfer = 502`）有独立的仿真测试套件：

```bash
cd source/powerwriter_at_commander_python

# I2C 专项测试
python -m unittest tests.test_i2c -v

# 与全量测试一起执行
python -m unittest discover -s tests
```

测试分层与覆盖内容：

| 测试/工具 | 覆盖内容 |
| --- | --- |
| `tests/test_i2c.py` | C 核心请求帧布局（36 字节请求头 / 9 个 uint32、`m_cmdSize = 36 + writeLength`、`m_index` 位于偏移 32，测试包含 `index=0x12345678` 等值）、参数校验、响应校验与错误码映射；设备侧 index 不透传（`test_index_is_device_side_only`：`0xFFFFFFFF`/`0x80000001` 传给设备模拟层但不进入 I2C 从机写/读数据流，总线字节与 index=0 一致）、Python 客户端 index 范围校验（`<0`/`>0xFFFFFFFF` 不发送任何帧）；标准 I2C 事务（单次/连续读写、1/2 字节访问地址前缀、原始读写、仅写访问地址前缀后直接读、地址探测、Repeated START 与 STOP+START）；7/10 位寻址；地址/访问地址/数据 NACK、超时、总线错误、仲裁丢失、不支持；畸形响应与未知状态；设备非 OK 响应携带部分读数据的 C bridge 语义；AES128-CBC 加密会话（含 256 字节全页）；`device_sim.py` 默认场景联调 |
| `tools/renesas_i2c_sim.py` | 软件 I2C 总线 `VirtualI2cBus`（请求解析为 9 个 uint32 / 36 字节请求头，index 只记录到 trace 的配置项，不进入总线写/读字节；校验规则与设备固件要求一致并记录 START/写字节角色/Repeated START/STOP/读 ACK-NACK trace）、标准寄存器从机 `RegisterI2cSlave`、瑞萨 RRW30100 从机模拟（解锁 0x31=0x3E/0x32=0x59、字节模式 0x46=0x10、RAM 模式 0x46=0xE0 与 2048 字节分块边界、OTP 读 0x46=0x20、CRC 0x46=0xA0 → 0xA6/0xA4 与 0x52..0x55、OTP 16324 字节含 CRC32 + 19 字节 FUSE） |
| `tools/device_sim.py` | 处理 501/502（参数错误也返回 502）；接收 `m_index` 并原样传给虚拟总线、记录于设备侧 trace 配置（不写入 I2C 从机数据）；默认场景启用 I2C 扩展并挂载 0x49 瑞萨从机，可通过场景 JSON 配置 `i2c.enabled`、`max_clock_khz`、`support_ten_bit`、`support_repeated_start`、`renesas` 与 `register_slaves` |
| `tools/compare_cli.py` | 四端 CLI 对拍用例包含 `extension i2c-write` / `extension i2c-read` 扩展命令组、旧顶层子命令与 C++ 扁平参数、成功/错误状态、帮助文本与加密会话场景；包含 `--index` / `-index` 成功用例（`i2c-write-index`、`i2c-read-index` 等）以及 index 越界错误用例（负值、`0x100000000`，校验消息 `I2C index must be 0..0xFFFFFFFF`） |

模拟器只建模数字协议与寄存器行为，不建模 OTP 高压/CC 供电、电气特性和真实时钟时序。

### 1.2 目标校验值读取扩展测试

> [!WARNING]
> 目标校验值读取为扩展命令，仅特定定制固件与特定定制芯片可用，不保证所有芯片/设备都支持，使用前请与技术支持确认。

目标校验值读取（`ATCmdReadTargetChecksum = 503` / `ATCmdRspTargetChecksum = 504`）有独立的仿真测试套件：

```bash
cd source/powerwriter_at_commander_python

# 目标校验值专项测试
python -m unittest tests.test_target_checksum -v

# 与全量测试一起执行
python -m unittest discover -s tests
```

测试分层与覆盖内容：

| 测试/工具 | 覆盖内容 |
| --- | --- |
| `tests/test_target_checksum.py` | C 核心请求属性布局（固定 8 字节：`m_timeoutMs` 偏移 0、`m_index` 偏移 4，`m_cmdSize = 8`）、默认超时 3000 ms / 最大 120000 ms / index 0..0xFFFFFFFF 与越界本地拒绝、全部设备状态到错误码/状态映射（1/2/3/4/5）、旧固件 `ATCmdStatusError(43)` → 不支持、畸形响应（错误类型/长度/未知状态/线值 6）、状态文本、Python 客户端与 bridge、CLI/flat 输出与错误、`extension` 扩展命令集（`extension --help`、`extension target-checksum`、缺失/非法子命令）、AES128-CBC 加密会话、`device_sim.py` 联调；Web 端由 `tests/checksum.test.ts` 与 `tests/extensions.test.ts` 覆盖 |
| `tools/device_sim.py` | 处理 503/504（格式非法也返回 504）；默认返回校验值 `0x12345678`；场景 JSON `checksum.enabled` / `value` / `status` / `delay_ms` 可模拟不支持、失败与超时；记录 `last_checksum_request`（`timeout_ms`、`index`）且不向目标发送 index |
| `tools/test_sim.py` | 503/504 成功、默认超时/index、截断请求、超时参数越界、自定义校验值、index 记录、失败状态、未启用、超时状态 |
| `tools/run_sim_cli_smoke.py` | Python CLI `extension target-checksum`、旧写法 `target-checksum` 与扁平 `-target-checksum` 子进程联调（`extension --help`、扩展子命令 I2C 读写、默认参数、`--timeout`/`--index`、越界错误） |
| `tools/compare_cli.py` | 四端 CLI 对拍包含 `extension target-checksum`、旧写法 `target-checksum` / `-target-checksum` 成功、参数错误、扩展子命令缺失/非法、设备失败状态、帮助文本与加密会话 |


### 1.3 目标动作扩展测试

> [!WARNING]
> 目标动作为扩展命令，仅特定定制固件与特定定制芯片可用，不保证所有芯片/设备都支持，使用前请与技术支持确认。

目标动作（`ATCmdTargetPowerOnReset = 505` / `ATCmdRspTargetPowerOnReset = 506`、
`ATCmdTargetEnterTestMode = 507` / `ATCmdRspTargetEnterTestMode = 508`、
`ATCmdBusRecover = 509` / `ATCmdRspBusRecover = 510`）有独立的仿真测试套件：

```bash
cd source/powerwriter_at_commander_python

# 目标动作专项测试
python -m unittest tests.test_target_actions -v

# 与全量测试一起执行
python -m unittest discover -s tests
```

测试分层与覆盖内容：

| 测试/工具 | 覆盖内容 |
| --- | --- |
| `tests/test_target_actions.py` | C 核心请求属性布局（PowerOnReset 8 字节、EnterTestMode 12 字节、BusRecover 16 字节）、默认值与生效超时、`timeout`/`index`/`mode`/`bus`/`scl_pulses` 边界与越界本地拒绝、全部设备状态到错误码/状态映射（1/2/3/4/5）、旧固件 `ATCmdStatusError(43)` → 不支持、畸形响应（错误类型/长度/未知状态/线值 6）、状态文本、Python 客户端与 bridge、CLI/扩展命令组输出与错误、AES128-CBC 加密会话、`device_sim.py` 联调；Web 端由 `tests/actions.test.ts` 与 `tests/extensions.test.ts` 覆盖 |
| `tools/device_sim.py` | 处理 505..510（格式非法/属性不足也返回对应响应）；场景 JSON `actions.enabled`、`actions.<action>.enabled` / `status` / `delay_ms` 可模拟不支持、失败与超时；记录 `last_power_on_reset_request`、`last_enter_test_mode_request`、`last_bus_recover_request` 且不向目标发送 index |
| `tools/test_sim.py` | 505..510 成功请求/响应、请求截断、超时参数越界、EnterTestMode 模式/索引记录、BusRecover 总线/SCL 脉冲记录与 `scl_pulses > 255`、动作未启用、失败状态、超时状态 |
| `tools/run_sim_cli_smoke.py` | Python CLI `extension power-on-reset` / `enter-test-mode` / `bus-recover` 与子命令写法子进程联调（默认参数、显式参数、越界校验、扩展 `--help`） |
| `tools/compare_cli.py` | 四端 CLI 对拍包含目标动作子命令与 `extension` 组成功、参数错误、设备失败/超时状态、帮助文本与加密会话 |


### 1.4 离线工程信息（新旧固件兼容）测试

`ATCmdGetProjectInfo`（200）同时支持旧固件 `ATCmdRspProjectInfo`（201，固定 9 字节）与
新固件 `ATCmdRspBlobObjectData`（207，动态对象分片流）。设备端适配细节见固件开发文档
`PROJECT_INFO_DEVICE.md`（位于上层 `firmware_dev_docs` 目录，不随仓库发布）。

```bash
cd source/powerwriter_at_commander_python
python -m unittest tests.test_project_info -v
python -m unittest tests.test_bridge -v
```

| 测试/工具 | 覆盖内容 |
| --- | --- |
| `tests/test_project_info.py` | 设备模拟器旧 201 / 新 207 协议、多分片与完成后重启、超过 16 条固件与超长名称、UTF-8/GBK 名称自动识别、AES128-CBC 加密会话、0 固件、旧 201 立即返回、CLI 旧/新输出与分片请求次数 |
| `tests/test_bridge.py` | C 核心 201 旧响应扩展字段清零、207 多分片与重启、超过 16 条固件/超过 8 KB 对象/长名称动态分配、重复查询申请与释放、固定 268 字节 `cmdSize` 兼容、非法进度/不一致固件数量/缺失 NUL/中途返回 201 等错误路径；Python 模型字段与 bridge 扩展结构 |
| `tests/test_gui_sim.py` | Python GUI 模拟显示扩展工程信息（工程名、回读、选项字节校验值、固件数量、总校验值及动态固件列表）；逐行文本、固定 7 行高度与滚动区验证 |
| Web `tests/protocol.test.ts`、`tests/client.test.ts`、`tests/encoding.test.ts`、`tests/offlinePanel.test.ts` | 旧 201 空扩展字段、对象解码、动态固件数量与长名称、GBK/UTF-8 自动识别、分片校验、Mock 设备 blob 分片与重启、Mock 加载工程后状态同步、OfflinePanel 扩展信息与可滚动固件表格渲染 |
| `tools/device_sim.py`、`tools/test_sim.py` | `project.protocol = "blob"` 场景生成 207 分片响应，验证对象头/名称/重启；默认 `legacy` 保持 golden 行为不变 |
| `tools/compare_cli.py` | Python / C++ / C# CLI 旧工程信息输出回归 + 新增 `project-info-extended`（207 多分片、20 条固件、超长固件名、UTF-8 工程名/固件名、校验值输出逐行一致） |

## 2. 真机 golden

`tools/capture_golden.py` 通过真实设备录制帧级会话（tx/rx、分包、时间戳与错误码），
`tools/verify_sim_golden.py` 用录制数据校验模拟器的响应。

```bash
# 采集（需要真实 PowerWriter）
python tools/capture_golden.py --port COM23 --safe --destructive --offline

# 校验模拟器
python tools/verify_sim_golden.py
```

golden 采集工具用于维护者回归。`source/_device_test_internal/` 是本地维护资料目录
（真机会话、设备记录、审计报告），已被 `.gitignore` 排除，不进入仓库或发布包；
其中包含设备序列号与本地路径，不得对外分发。

## 3. 设备模拟器

`tools/device_sim.py` 独立实现设备状态机，支持 TCP 传输与错误注入：

```bash
python tools/device_sim.py --listen 127.0.0.1:19000
```

注入模式：`timeout`、`error`、`wrong_type`、`bad_crc`、`truncated`、`duplicate`、
`delay`、`garbage`，并可限制注入次数。

I2C 场景示例（在默认瑞萨从机 0x49 之外添加标准寄存器从机 0x50，并设置能力上限）：

```json
{
  "i2c": {
    "enabled": true,
    "max_clock_khz": 1000,
    "support_ten_bit": true,
    "support_repeated_start": true,
    "register_slaves": [
      {"address": "0x50", "memory_size": 256, "address_width": 1, "initial": 0}
    ]
  }
}
```

```bash
python tools/device_sim.py --listen 127.0.0.1:19000 --scenario i2c_scenario.json
python powerwriter_at_cli.py --port tcp://127.0.0.1:19000 \
  extension i2c-write --slave 0x50 --access-address 0x10 --data DEADBEEF
python powerwriter_at_cli.py --port tcp://127.0.0.1:19000 \
  extension i2c-read --slave 0x50 --access-address 0x10 --length 4
# 带设备侧索引（仅记录在模拟器 trace/config 中，不进入 I2C 从机写数据流）
python powerwriter_at_cli.py --port tcp://127.0.0.1:19000 \
  extension i2c-write --slave 0x50 --access-address 0x10 --data DEADBEEF --index 2
```

自检：

```bash
python tools/test_sim.py        # 模拟器协议与注入
python tools/run_sim_cli_smoke.py  # Python CLI 全命令冒烟
```

## 4. 四端 CLI 对拍

`tools/compare_cli.py` 在相同模拟器场景与相同参数下运行参考 CLI 与目标 CLI，比较：

- 退出码
- 规范化后的 stdout / stderr
- 模拟器收到的命令序列
- `-o/--output` 写出的文件内容

```bash
python tools/compare_cli.py --candidate <C++ 或 C# 可执行文件>
```

对拍用例覆盖：在线读写擦除、OptionByte、复位、广播、工程加载/禁用/切换、
离线启动/状态、条码启动与 `extension offline-start-with-barcode`/`extension barcode-start`、
`config-set`、`set-baud`、工厂测试、`benchmark`
（安全与破坏性）、`extension i2c-write`/`extension i2c-read` 与旧写法（成功与 NACK/参数错误等状态、
`--no-repeated-start`、10 位地址、`--index`/`-index` 成功与越界校验、读输出文件）、
`extension` 命令组帮助与错误、目标校验值与目标动作（`power-on-reset`、`enter-test-mode`、`bus-recover`）成功/参数错误/失败状态用例、帮助文本、版本、
参数错误，以及错误注入与加密会话
（默认密钥、自定义密钥、错误密钥）。

参数契约回归用例单独覆盖 argparse 行为：未知子命令与未知选项、多余位置参数、
缺少选项值、布尔选项显式赋值、严格十进制/自动进制数值解析、已移除的兼容别名，
以及设备不可达时仍先报参数错误。新增或修改 CLI 参数时必须同步补充用例。

## CI

`.github/workflows/powerwriter_at_commander.yml` 在 Windows / Linux / macOS 上：

1. 构建 Python bridge 库；
2. 构建原生 C++ CLI 或 C# CLI；
3. 运行 Python 单元测试、模拟器自检与 CLI 冒烟；
4. 执行四端对拍。

该工作流覆盖 Windows / Linux / macOS 三平台的构建与对拍。
