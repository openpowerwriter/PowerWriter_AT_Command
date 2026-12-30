# PowerWriter AT Commander（嵌入式移植）

`powerwriter_at_core` 是与平台无关的 PowerWriter AT 协议核心，桌面端的 Windows / Linux / macOS 原生实现、C# 实现、Python 实现以及本目录的 MCU 示例都基于同一条协议约定。核心负责组帧、CRC32、AES128-CBC、超时与响应解析，移植层只负责字节收发、时间/CRC 函数与动态内存钩子。

> [!IMPORTANT]
> PowerWriter AT 功能默认关闭。使用本工具前，请先打开 PowerWriter 客户端软件，进入 **设置 → 设备首选项** 开启 AT 功能。未开启时，电脑可能无法发现设备，或无法建立 AT 串口连接。

嵌入式集成提供两条 AT 物理通道：

- USB ACM-CDC：MCU 作为 USB Host 时控制 PowerWriter 的 USB 虚拟串口；MCU 作为 USB Device 时让 PC 通过虚拟串口输入命令。
- UART：直接连接 PowerWriter 的串口信号端。

两条通道可以互为“命令控制台”和“AT 链路”，由 MCU 转发：

- `usb to uart`（默认）：PC 走 USB Device CDC 控制台，MCU 通过 UART4 控制 PowerWriter。
- `uart to usb`：PC 走 UART4 控制台，MCU 通过 USB Host CDC 控制 PowerWriter。

## STM32F407 示例

> **定位**：STM32F407 示例是**参考演示工程**，用于说明 AT 核心可以在单片机上实现。已完成静态代码审查与编译/链接检查；未进行硬件在环测试或芯片级 USB 仿真。USB 枚举、VBUS 极性和实际时序需按示例 README 的评估矩阵在目标板上确认，不建议直接作为量产固件。

`powerwriter_at_sample` 是可直接构建的完整示例：STM32F407VGT6 在同一个 USB OTG FS 上按模式切换 Device CDC 与 Host CDC，配合 UART4 组成双向转发器，USART2 作为恢复控制台；命令覆盖信息读取、目标连接、芯片 ID、内存读写擦除、OptionByte、离线项目、条码启动、广播与工厂测试固件。

拓扑图、接线表、模式切换流程、评估矩阵与命令表见 [powerwriter_at_sample/README.md](powerwriter_at_sample/README.md)。

## 移植步骤

1. 实现串口数据收发：发送使用 `ATCmdStreamOut` 回调，接收调用 `powerwriter_at_datain`；
2. 提供 `GetSystemTick`、`ATSleep`、`GetCrc32` 以及 `PowerWriterATMemoryAllocate` / `PowerWriterATMemoryFree`，或使用 `powerwriter_at_core/powerwriter_at_porting.c` 的默认实现；工程信息对象按实际固件数量和名称长度动态分配，无固定数量/大小上限，嵌入式平台可按自身堆实现分配钩子；
3. 使用硬件 CRC32 时定义 `POWERWRITER_AT_HW_CRC_ENABLE` 并实现 `GetCrc32`；
4. 按目标编译器选择 `powerwriter_at_config.h` 中的加密开关与日志开关。

协议核心、帧解析、CRC32 与超时逻辑无需修改。

## 相关文档

- [AT 协议](../../doc/AT_PROTOCOL.md)
- [构建指南](../../doc/BUILDING.md)
