# PowerWriter AT Command 嵌入式示例（STM32F407）

> **定位与验证边界**
>
> 本目录是 STM32F407 上的**参考演示工程**，用于说明 `powerwriter_at_core` 可以在单片机上运行并控制 PowerWriter。它已完成**静态代码审查与编译/链接检查**，但**没有进行硬件在环测试，也没有进行 STM32 USB OTG 的芯片级仿真**。USB Device/Host 枚举、PA10/VBUS 极性、9600/115200 链路时序和长期稳定性必须按“评估方法”在目标板上确认。
>
> 请把它作为移植参考和评估起点，不要直接当作量产固件。

> [!IMPORTANT]
> PowerWriter AT 功能默认关闭。使用本工具前，请先打开 PowerWriter 客户端软件，进入 **设置 → 设备首选项** 开启 AT 功能。未开启时，电脑可能无法发现设备，或无法建立 AT 串口连接。

本示例把 STM32F407VGT6 做成一台可切换方向的 **AT 命令转发器**：PC 从一侧输入命令，MCU 用 `powerwriter_at_core` 组帧后从另一侧发给 PowerWriter。两条 AT 物理通道分别是 USB OTG FS（CDC 虚拟串口）和 UART4（控制台 115200，AT 链路 9600），同一时刻只有一条承担 AT 链路，另一条作为命令控制台。USART2 始终保留为恢复控制台。

工程由 STM32CubeMX 生成（`powerwriter_at_sample.ioc`），时钟 168 MHz，HSE 25 MHz。USB Device 协议栈因为原始 `.ioc` 只配置了 USB Host，已按 STM32F4 CDC 模板手工集成，源文件在 `USB_DEVICE/` 与 `Middlewares/ST/STM32_USB_Device_Library/`。

## 双角色工作模式

| 模式                    | 命令控制台（PC 侧）               | AT 链路（PowerWriter 侧） | 说明                                        |
| ----------------------- | --------------------------------- | ------------------------- | ------------------------------------------- |
| `usb to uart`（默认） | USB Device CDC，PC 枚举为虚拟串口 | UART4 9600 8N1            | PC 插 MCU 的 OTG 口，PowerWriter 接 PA0/PA1 |
| `uart to usb`         | UART4 115200 8N1                  | USB Host CDC              | PC 接 PA0/PA1，PowerWriter 插 MCU 的 OTG 口 |

两种模式互斥：OTG FS 只有一个，Device 与 Host 不能同时工作；切换模式会重新初始化 USB 角色，PC 端会看到串口消失/重新枚举。默认上电进入 `usb to uart`。

### 拓扑

```mermaid
flowchart LR
    subgraph USB_TO_UART["usb to uart（默认）"]
        PC1["PC<br/>USB 虚拟串口"] -- "USB Device CDC" --> MCU1["STM32F407<br/>AT 转发"]
        MCU1 -- "UART4 PA0/PA1<br/>9600 8N1" --> PW1["PowerWriter<br/>UART 接口"]
    end
    subgraph UART_TO_USB["uart to usb"]
        PC2["PC<br/>USB-TTL 115200"] -- "UART4 PA0/PA1" --> MCU2["STM32F407<br/>AT 转发"]
        MCU2 -- "USB Host CDC" --> PW2["PowerWriter<br/>USB 接口"]
    end
    USART2["USART2 PA2/PA3<br/>115200 恢复控制台"] -.-> MCU1
    USART2 -.-> MCU2
```

```text
usb to uart（默认）
  ┌────────┐   USB CDC    ┌──────────────┐   UART4 9600   ┌─────────────┐
  │   PC   │─────────────▶│  STM32F407   │───────────────▶│ PowerWriter │
  │ 虚拟串口│◀─────────────│  命令 → AT 帧 │◀───────────────│  UART 接口  │
  └────────┘              └──────┬───────┘                └─────────────┘
                                 │ USART2 115200（恢复控制台）
                                 ▼
                              USB-TTL → PC

uart to usb
  ┌────────┐  UART4 115200 ┌──────────────┐   USB Host CDC  ┌─────────────┐
  │   PC   │──────────────▶│  STM32F407   │────────────────▶│ PowerWriter │
  │ USB-TTL│◀──────────────│  命令 → AT 帧 │◀────────────────│  USB 接口   │
  └────────┘               └──────┬───────┘                 └─────────────┘
                                  │ USART2 115200（恢复控制台）
                                  ▼
                               USB-TTL → PC
```

### 评估要点导图

```mermaid
mindmap
  root((双角色评估))
    默认模式
      USB Device CDC 控制台
      UART4 9600 AT 链路
    切换
      switch usb to uart
      switch uart to usb
      重新枚举与重连
    命令
      信息与配置
      目标读写擦
      OptionByte 与复位
      离线项目与条码
      广播与工厂固件
    恢复
      USART2 115200
      重新执行 switch
      检查 VBUS 与接线
```

### 切换流程

```mermaid
sequenceDiagram
    participant PC as PC 控制台
    participant MCU as STM32F407
    participant PW as PowerWriter
    PC->>MCU: switch usb to uart
    MCU->>MCU: 停止 USB Host，启动 USB Device CDC
    MCU->>MCU: UART4 切到 9600 8N1（AT 链路）
    MCU-->>PC: 旧控制台断开，PC 改连 USB 虚拟串口
    PC->>MCU: info / connect / read ...
    MCU->>PW: AT 帧（UART4）
    PW-->>MCU: AT 响应
    MCU-->>PC: 控制台输出
```

`switch uart to usb` 方向相反：UART4 变为 115200 控制台，USB 切到 Host 并等待 PowerWriter 枚举。

### 接线

| 功能          | 引脚                   | 参数                 | 连接                                  |
| ------------- | ---------------------- | -------------------- | ------------------------------------- |
| USB OTG FS    | PA11 DM / PA12 DP      | 全速                 | 模式决定接 PC 还是 PowerWriter        |
| USB VBUS 控制 | PA10                   | 推挽输出，高电平使能 | 仅 Host 模式打开；Device 模式保持关闭 |
| UART4         | PA0 TX / PA1 RX        | 9600 或 115200 8N1   | 交叉连接对端 TX/RX，共地              |
| 恢复控制台    | USART2 PA2 TX / PA3 RX | 115200 8N1           | USB 转串口接 PC                       |
| 外部晶振      | HSE                    | 25 MHz               | 与开发板一致                          |

注意事项：

- **OTG 口只有一个**：`usb to uart` 时它接 PC，`uart to usb` 时它接 PowerWriter，不能同时接两者。
- **VBUS**：Host 模式由 PA10 控制板载 VBUS 开关/电荷泵（按本工程约定高电平使能）；如果 PowerWriter 自带供电，请确认不会与 Host VBUS 冲突。Device 模式下 PA10 被拉低，避免向 PC 反灌。若你的板卡使能极性相反，请调整 `MX_DriverVbusFS()` 并在 Device 模式下保持 VBUS 关闭。
- **电平**：UART4 为 3.3 V TTL，接 PowerWriter 串口时请确认电平兼容。
- **UART4 接收为逐字节中断**：115200 控制台模式下高吞吐输入可能丢字节，评估时建议逐条粘贴命令；量产移植请改用 DMA + 空闲中断。
- 控制台不做本地回显，请在串口工具中开启 local echo。

## 构建

需要 `arm-none-eabi-gcc`、CMake 3.22 以上和 Ninja：

```bash
cmake --preset Debug
cmake --build --preset Debug
```

产物为 `build/Debug/powerwriter_at_sample.elf`。也可以用 STM32CubeIDE 打开工程目录构建。

没有 Ninja 时，可用等价的直接编译流程：按 `CMakeLists.txt` 中的源文件与包含路径，用 `arm-none-eabi-gcc -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard -DUSE_HAL_DRIVER -DSTM32F407xx -DPOWERWRITER_AT_LOGGER_DISABLE` 编译后链接 `STM32F407xx_FLASH.ld`。

核心源文件通过 `POWERWRITER_AT_CORE_DIR`（`../../powerwriter_at_core`）引入。USB Device 相关源文件与 PCD HAL 驱动在 `CMakeLists.txt` 中单独列出，因为 `.ioc` 只生成了 USB Host 配置。

资源占用会随编译选项变化：最近一次 Debug、`-O0` 构建为 FLASH 88424 B、RAM 92896 B（含 64 KB 离线项目缓冲区、8 KB 栈、2 KB 堆）。`project-begin` 最多缓存 64 KB 项目数据；更大的项目请用桌面 CLI 或改用外部存储方案。

## 运行

上电后进入 `usb to uart` 模式。USART2 输出启动信息和命令列表；PC 打开 USB 虚拟串口（VID:PID `0483:5740`，产品名 `PowerWriter AT Bridge`）后输入 `help`。

模式命令：

```text
switch                      查看当前模式
switch usb to uart          切到 USB 控制台 + UART4 AT 链路（默认）
switch uart to usb          切到 UART4 控制台 + USB Host AT 链路
```

AT 命令（与桌面 CLI 同源，参数使用空格分隔）：

| 命令                                                                                           | 说明                                                                                    |
| ---------------------------------------------------------------------------------------------- | --------------------------------------------------------------------------------------- |
| `help`                                                                                       | 显示帮助                                                                                |
| `demo`                                                                                       | 执行安全示例流程：info、config、connect、status、id、read、project-info、offline-status |
| `info` / `config`                                                                          | 读取 PowerWriter 信息 / 配置                                                            |
| `config-set <field> <value>`                                                                 | 修改单项配置，字段见下                                                                  |
| `connect` / `status` / `id`                                                              | 连接目标、查询状态、读取芯片 ID                                                         |
| `read <addr> <size>`                                                                         | 读取目标内存（十六进制行，单次 1..1 MiB）                                                |
| `write <addr> <hex> -y`                                                                      | 准备并写入一个数据块（≤256 字节）                                                      |
| `write-begin <total> -y`                                                                     | 开始流式写入                                                                            |
| `write-data <addr> <hex>`                                                                    | 流式写入一个数据块                                                                      |
| `write-end`                                                                                  | 结束流式写入                                                                            |
| `erase [-t ms] -y`                                                                           | 全片擦除                                                                                |
| `erase-sector <addr> <size> [-t ms] -y`                                                      | 扇区擦除                                                                                |
| `ob-read`                                                                                    | 读取目标 OptionByte                                                                     |
| `ob-write-vendor [-t ms] -y`                                                                 | 写入厂商默认 OptionByte                                                                 |
| `ob-write-user [-t ms] -y`                                                                   | 写入用户 OptionByte                                                                     |
| `reset [type]`                                                                               | 复位目标，类型 0..7，默认 3（HWCoreReset）                                              |
| `project-info`                                                                               | 离线项目信息                                                                            |
| `project-disable -y`                                                                         | 禁用离线项目                                                                            |
| `project-switch <name> [-password P] [-reload]`                                              | 切换离线项目                                                                            |
| `project-begin <name> [-password P]`                                                         | 开始从控制台上传项目                                                                    |
| `project-data <hex>`                                                                         | 追加项目数据                                                                            |
| `project-end -y`                                                                             | 加载已上传项目                                                                          |
| `offline-start -y`                                                                           | 启动离线编程                                                                            |
| `offline-status`                                                                             | 查询离线编程状态                                                                        |
| `barcode-start <code> -addr A [-type N] [-program N] [-align] [-align-to N] [-padding N] -y` | 条码启动离线编程                                                                        |
| `broadcast <text> [-hex] [-wait-rsp] [-timeout ms] [-dir cdc2uart\|uart2cdc] [-keep]`         | 广播数据（`-dir` 默认 `cdc2uart`）                                                  |
| `factory-sram [-t ms]` / `factory-flash [-t ms]`                                           | 运行工厂测试固件                                                                        |
| `set-baud <baudrate>`                                                                        | 修改 PowerWriter AT 串口波特率                                                          |

`config-set` 字段：`erase-type`（none/chip/sector）、`vext`（1.8/3.3/5.0/external）、`clock`（20/10/5/2/1）、`buzzer`、`auto`、`disable-power-ap`、`run-ap`（0/1/on/off）、`ob-update`（0..3）、`in-debounce`、`out-debounce`、`power-on-debounce`、`power-off-debounce`（毫秒）、`reset-pin`（0..7）。

写入、擦除、OptionByte、离线启动、项目加载等会改变器件或目标芯片数据的命令必须带 `-y`，否则只提示不执行。

项目名请使用 ASCII 字符：桌面 CLI 会按器件型号把中文名转换为 GBK 或 UTF-8，本示例的控制台不做过码转换，直接使用终端输入的字节。需要中文项目名时请用桌面 CLI。

地址和长度支持十进制与 `0x` 前缀十六进制。十六进制数据需连续书写，例如 `write 0x08000000 00112233445566AA -y`。`broadcast` 的文本参数不能包含空格且不超过 256 字节，含空格、二进制或更长数据时请用 `-hex` 分批发送。

参数顺序固定，`-y` 放在末尾。地址、长度、超时和条码选项都会严格校验：非法数字、缺值或把 `-y` 当成参数值会直接报错，不会回退到地址 0 或默认值。`-t` 上限为 `0x7FFFFFFF` 毫秒；`set-baud` 会记住新速率，之后在 `usb to uart` 模式切换时继续使用该速率，PowerWriter 复位后请重新设置。

> 本示例的命令台不包含 I2C 透传扩展命令（501/502）：该扩展属于特定 PowerWriter 设备固件能力，不是本 AT 转发示例的功能。I2C 透传为扩展命令，仅特定定制固件与特定定制芯片可用，不保证所有芯片/设备都支持，使用前请与技术支持确认。设备端实现见 [I2C 透传扩展设备端开发指南](../../../doc/I2C_PASSTHROUGH_DEVICE.md)。若在其他固件中实现该扩展，请注意请求结构体 `S_ATCmdI2cTransfer` 含设备侧辅助字段 `m_index`（偏移 32，0..0xFFFFFFFF，默认 0；例如多通道烧录器的通道号）：仅用于设备侧逻辑，不得发送到 I2C 从机，响应结构保持 268 字节不变。
>
> 本示例的命令台同样不包含目标校验值读取扩展命令（503/504）：该扩展属于特定 PowerWriter 设备固件能力。目标校验值读取为扩展命令，仅特定定制固件与特定定制芯片可用，不保证所有芯片/设备都支持，使用前请与技术支持确认。设备端实现见 [目标校验值读取扩展设备端开发指南](../../../doc/TARGET_CHECKSUM_DEVICE.md)。
>
> 本示例的命令台同样不包含目标动作扩展命令（505..510：PowerOnReset、EnterTestMode、BusRecover）：该扩展属于特定 PowerWriter 设备固件能力。目标动作为扩展命令，仅特定定制固件与特定定制芯片可用，不保证所有芯片/设备都支持，使用前请与技术支持确认。设备端实现见 [目标动作扩展设备端开发指南](../../../doc/TARGET_ACTION_DEVICE.md)。
>
> 桌面 CLI 将 I2C 透传、目标校验值读取、目标动作和条码启动统一归入 `extension` 扩展命令集（例如 `extension offline-start-with-barcode`、`extension target-checksum`、`extension power-on-reset`、`extension enter-test-mode`、`extension bus-recover`、`extension i2c-write`），旧的顶层写法与 C++ 扁平参数继续兼容；本示例控制台仍使用自身的 `barcode-start` 命令，不受桌面 CLI 分组影响。

## 评估方法

以下矩阵是上板验证步骤，不代表本仓库已经执行：本示例只完成静态审查与编译/链接检查。

建议按以下矩阵逐项验证，每项记录控制台输出和 PowerWriter 的实际反应：

| 编号 | 场景             | 操作                                                             | 预期结果                                        |
| ---- | ---------------- | ---------------------------------------------------------------- | ----------------------------------------------- |
| 1    | 默认模式启动     | 上电，USART2 接 PC                                               | 输出启动信息，模式为 `usb to uart`            |
| 2    | USB 控制台       | PC 连接 OTG 口并打开虚拟串口                                     | 出现 CDC 串口，`help` 有输出                  |
| 3    | UART AT 链路     | PowerWriter 串口接 PA0/PA1，执行 `info`                        | 读到型号、SN、版本                              |
| 4    | 目标操作         | `connect`、`status`、`id`、`read 0x08000000 16`          | 依次返回连接、状态、ID、16 字节数据             |
| 5    | 切到 UART 控制台 | 执行 `switch uart to usb`，PC 改接 PA0/PA1（115200）           | USB 虚拟串口消失，UART4 控制台可用              |
| 6    | USB Host AT 链路 | PowerWriter 插 OTG 口                                            | 输出枚举与 `USB CDC ready`，`info` 正常     |
| 7    | 切回默认         | 执行 `switch usb to uart`                                      | UART4 变成 9600 AT 链路，PC 重新连 USB 虚拟串口 |
| 8    | 恢复控制台       | 任意模式，USART2 输入 `switch`                                 | 返回当前模式，命令可用                          |
| 9    | 破坏性命令保护   | 执行 `erase` 不带 `-y`                                       | 提示需要 `-y`，不发送                         |
| 10   | 离线项目         | `project-info`、`offline-status`                             | 返回项目有效性与编程状态                        |
| 11   | 项目上传         | `project-begin` → 多条 `project-data` → `project-end -y` | 进度输出，最终提示加载结果                      |
| 12   | 异常路径         | AT 链路未接 PowerWriter 时执行 `info`                          | 在超时后返回错误码，不崩溃                      |

模式切换测试要点：

- 切换瞬间 PC 串口会断开，这是 USB 角色重枚举导致的正常现象。
- 先接好目标侧的物理连接，再切换模式，避免在错误的控制台上等待。
- 如果 USB 角色启动失败，USART2 仍然可用；另一条控制台是否存在取决于当前模式（`usb to uart` 时 UART4 是 AT 链路，`uart to usb` 时 UART4 是控制台）。可用 `switch` 重试。

## 代码结构

| 文件                              | 说明                                                                              |
| --------------------------------- | --------------------------------------------------------------------------------- |
| `Core/Src/powerwriter_at_app.c` | 三路控制台、模式切换、AT 路由、USB 角色管理、全部命令                             |
| `Core/Inc/powerwriter_at_app.h` | 应用接口与模式/控制台枚举                                                         |
| `Core/Src/main.c`               | CubeMX 主循环，调用 `powerwriter_at_app_init()` / `powerwriter_at_app_poll()` |
| `Core/Src/stm32f4xx_it.c`       | `OTG_FS_IRQHandler` 按当前角色分发给 PCD 或 HCD                                 |
| `USB_HOST/App/usb_host.c`       | USB Host 启动/停止、CDC 类注册、状态回调                                          |
| `USB_HOST/Target/usbh_conf.c`   | HCD 底层、PA11/PA12、OTG 中断                                                     |
| `USB_DEVICE/App/usb_device.c`   | USB Device CDC 启动/停止                                                          |
| `USB_DEVICE/App/usbd_desc.c`    | VID/PID 与字符串描述符                                                            |
| `USB_DEVICE/App/usbd_cdc_if.c`  | Device CDC 收发、控制台注入、分块发送                                             |
| `USB_DEVICE/Target/usbd_conf.c` | PCD 底层，仅配置 PA11/PA12，关闭 VBUS sensing                                     |
| `CMakeLists.txt`                | 核心、Device 栈、PCD HAL 的源文件与包含路径                                       |

数据流：

- 控制台字节由 USART2/UART4 中断或 USB Device CDC 回调送入行缓冲，主循环解析命令。
- AT 帧由 `ATCmdStreamOut` 回调发出：`usb to uart` 写 UART4，`uart to usb` 走 `USBH_CDC_Transmit`。
- 接收方向：UART4 字节或 USB Host CDC 回调送入 `powerwriter_at_datain()`。
- USB Host 为协作式状态机：核心等待响应时 `ATSleep` 推进 `MX_USB_HOST_Process()`，主循环也会轮询。

## 与 CubeMX 工程的关系

`.ioc` 配置了 USB Host、UART4 和 PA10；USART2（PA2/PA3）由 `powerwriter_at_app.c` 的 `powerwriter_console_uart_init()` 手工初始化，不在 `.ioc` 中。USB Device 部分同样为手工集成：

- `stm32f4xx_hal_conf.h` 已启用 `HAL_PCD_MODULE_ENABLED`；顶层 `CMakeLists.txt` 也把它作为编译定义，降低重新生成后丢失该开关的风险；
- `USB_DEVICE/` 与 `Middlewares/ST/STM32_USB_Device_Library/` 由 STM32F4 CDC 模板裁剪而来；
- `stm32f4xx_it.c` 的 `OTG_FS_IRQHandler` 按 `powerwriter_at_app_usb_is_host()` 分流；
- `main.c` 不再直接初始化 USB，统一由 `powerwriter_at_app_init()` 选择角色；
- `usb_host.c` 的角色管理函数放在 `USER CODE` 块内；`MX_USB_HOST_Init()` 为空操作，`MX_USB_HOST_Process()` 检查 HCD 是否已初始化，避免重新生成后 Host 抢占默认 Device 角色；
- `.ioc` 的堆/栈已改为 `0x800`/`0x2000`，与链接脚本一致。

如果之后用 CubeMX 重新生成工程，请保留上述手工修改，或在 `.ioc` 中同时启用 USB_OTG_FS Device（CDC）与 Host，再按本目录的 `USB_DEVICE` 文件重新对接。重新生成仍可能重写 `stm32f4xx_hal_conf.h`、`main.c` 的生成区和链接脚本；CubeMX 也可能清理项目内的 `Middlewares/` 目录，USB Device 库需要从 STM32CubeF4 包或本版本库恢复。生成后请对照本节检查一遍再构建。

## 验证边界

| 项目 | 状态 |
| --- | --- |
| 应用逻辑、命令解析、缓冲区边界静态审查 | 已完成（5 个独立视角；确认项经对抗复核） |
| `powerwriter_at_core` API/参数语义对拍 | 已完成（静态对照） |
| `arm-none-eabi-gcc` 编译与链接 | 已完成 |
| `-Wall -Wextra -Wshadow -Wformat=2` 编译 | 已完成 |
| 硬件在环、USB CDC 枚举、VBUS 极性、实际时序 | 未进行 |
| 芯片级 USB OTG 仿真 | 未进行 |

因此，本示例适合作为“单片机可以控制 PowerWriter”的演示和移植参考；量产前请按评估矩阵完成硬件验证。`broadcast` 单次最多发送一帧 256 字节，更长内容需要分多次发送；桌面 CLI 的自动分包不在本示例范围内。

## 移植到其它平台

1. 实现 `GetSystemTick()`、`ATSleep()`、`GetCrc32()`、`PowerWriterATMemoryAllocate()` 与 `PowerWriterATMemoryFree()`，或使用 `powerwriter_at_core/powerwriter_at_porting.c` 的默认实现。工程信息对象按实际固件数量和名称长度动态分配（没有固定数量/大小上限），嵌入式平台可按自身堆大小实现这两个分配函数；示例使用 `malloc/free`，对象超过 linker 配置的 `_Min_Heap_Size` 时会返回 `ATErrorStorageLess` 而不是崩溃。
2. 发送方向实现 `ATCmdStreamOut` 回调，把帧写入所选 AT 通道。
3. 接收方向把收到的字节送入 `powerwriter_at_datain()`。
4. 控制台与 AT 链路可以是任意两条物理通道；双角色切换逻辑集中在 `powerwriter_at_app.c` 的 `powerwriter_mode_select()`。重新初始化通道前先调用 `powerwriter_at_deinit()` 释放旧的工程信息动态缓存。
5. 按需定义 `POWERWRITER_AT_ENCRYPT_ENABLE` 启用 AES128-CBC。本示例固定使用软件 CRC32；如需硬件 CRC32，请把 `GetCrc32()` 改为调用 HAL CRC 外设，并补充对应的 MSP 初始化。

## 相关文档

- [嵌入式移植说明](../README.md)
- [AT 协议](../../../doc/AT_PROTOCOL.md)
- [I2C 透传扩展设备端开发指南](../../../doc/I2C_PASSTHROUGH_DEVICE.md)
- [目标校验值读取扩展设备端开发指南](../../../doc/TARGET_CHECKSUM_DEVICE.md)
- [目标动作扩展设备端开发指南](../../../doc/TARGET_ACTION_DEVICE.md)
- [构建指南](../../../doc/BUILDING.md)
