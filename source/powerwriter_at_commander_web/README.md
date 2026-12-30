# PowerWriter AT Web

PowerWriter AT 的浏览器客户端。它使用 **Web Serial API** 直接连接 PowerWriter® 的 USB-CDC AT 口，不依赖本地服务，也不需要 Python/Node 运行时。

> [!IMPORTANT]
> PowerWriter AT 功能默认关闭。使用本工具前，请先打开 PowerWriter 客户端软件，进入 **设置 → 设备首选项** 开启 AT 功能。未开启时，电脑可能无法发现设备，或无法建立 AT 串口连接。

> [!WARNING]
> I2C 透传为扩展命令，仅特定定制固件与特定定制芯片可用，不保证所有芯片/设备都支持，使用前请与技术支持确认。
>
> 目标校验值读取为扩展命令，仅特定定制固件与特定定制芯片可用，不保证所有芯片/设备都支持，使用前请与技术支持确认。
>
> 目标动作（PowerOnReset / EnterTestMode / BusRecover）为扩展命令，仅特定定制固件与特定定制芯片可用，不保证所有芯片/设备都支持，使用前请与技术支持确认。

在线版：<https://docs.powerwriter.com/at-web/>（在线版可能不是最新版本，最新版本请从仓库源码构建）

## 界面预览

| 浅色主题 | 深色主题 |
| --- | --- |
| ![浅色主题](docs/images/web-ui.png) | ![深色主题](docs/images/web-ui-dark.png) |

## 支持范围

| 浏览器 | 支持情况 |
| --- | --- |
| Chrome 桌面版 89+ | 支持 |
| Edge 桌面版 89+ | 支持 |
| Opera 桌面版 75+ | 支持 |
| Firefox | 不支持 Web Serial |
| Safari / iOS / iPadOS | 不支持 |

页面必须通过 **HTTPS 或 localhost** 打开。第一次连接必须由用户点击“扫描并授权设备”并在浏览器弹窗中选择设备；授权后可以在后续页面加载时自动重连。页面关闭或刷新后，正在执行的任务会停止。

## 功能

- 设备信息、设备配置、AT 波特率
- 顶部连接栏常见波特率下拉，支持从默认 9600 建立通信后切换到目标波特率
- 在线连接、状态、芯片 ID、读写、擦除、OptionByte、复位
- 扩展（扩展 / Extensions 分类，定制与扩展功能专区）：左侧一个 **Extensions** 页，右侧顶部提供四个子 Tab：
  - **I2C Pass-through**（I2C 透传，深链 `?tab=extensions&ext=i2c`，兼容 `?tab=i2c`）：统一读写界面、十六进制数据输入与转储、
    与 Python GUI 一致的只读 **Write buffer** 滑动窗（地址 / 十六进制 / ASCII，每页 256 字节，左右按钮或滑块翻页）、
    二进制文件加载/保存、设备侧索引（Index，仅传给 PowerWriter 固件，不发送到 I2C 从机）；
    从文件写入时按 256 字节页依次发送，最后一页按实际剩余长度发送；仅特定芯片/设备固件支持，页面带扩展警告条
  - **Target Checksum**（目标校验值，深链 `?tab=extensions&ext=checksum`，兼容 `?tab=checksum`）：读取目标芯片 4 字节校验值
    （8 位十六进制与小端 4 字节显示）；Timeout 默认 3000 ms、最大 120000 ms，Index 默认 0（0..0xFFFFFFFF，仅传给设备固件）；
    支持失败/超时/不支持等状态显示；仅特定芯片/设备固件支持，页面带扩展警告条
  - **Extension Actions**（扩展动作，深链 `?tab=extensions&ext=actions`）：板级 **PowerOnReset**、**Enter Test Mode**（Mode 默认 0）
    与 **Bus Recover**（Bus 默认 0 = I2C，SCL pulses 默认 9）；共享 Timeout 默认 3000 ms、最大 120000 ms 与 Index 默认 0
    （0..0xFFFFFFFF，仅传给设备固件）；支持失败/超时/不支持等状态显示；仅特定芯片/设备固件支持（505..510），页面带扩展警告条
  - **Barcode Start**（条码启动，深链 `?tab=extensions&ext=barcode`）：从原 **Offline Programming** 页移入，
    提供条码内容/图片解码、条码类型、烧录方式、地址（必填）、对齐设置、图片预览、启动按钮与离线状态/进度显示
- 离线工程加载、禁用、切换、启动、状态轮询
- 条码启动与图片解码（BarcodeDetector 或 ZXing）位于 **Extensions → Barcode Start** 子页
- 广播、工厂 SRAM/Flash 固件测试
- 加密通信会话（AES128-CBC）
- Safe/Full Sample Workflow
- 多语言 UI：语言列表与 Python GUI 对齐（48 种），复用其 JSON 资源，Web 专属文案由 `public/i18n/web/` 补齐，切换后自动刷新，缺失项回退英文
- 深色/浅色双主题：左侧菜单栏底部切换，记住用户选择，首次访问跟随系统配色
- 统一自绘下拉框与滚动条：支持键盘操作、长列表滚动、深浅色主题
- PowerWriter 端口过滤：优先按 `0D28:0204` 与 `0483:574E` 筛选，未知型号回退显示全部已授权串口
- 固定日志栏：位于右侧内容区底部，按级别着色并自动滚动，始终显示当前操作结果
- 浏览器能力检测和不支持浏览器引导
- URL 深链：`?tab=<页面 id>` 直接打开指定页面；扩展子页为 `?tab=extensions&ext=i2c|checksum|actions|barcode`，
  旧链接 `?tab=i2c`、`?tab=checksum` 继续兼容；`?demo=1` 使用内置模拟设备
  （演示/模拟模式只验证界面与协议流程，真实 I2C 总线行为、目标校验值与目标动作需在支持扩展的真机上验证）

## 开发

```bash
cd source/powerwriter_at_commander_web
npm install
npm run dev
```

生产构建：

```bash
npm run build
npm run preview
```

测试：

```bash
npm test
npm run typecheck
```

## 协议实现

`src/core/` 是独立的 TypeScript AT 协议实现，覆盖：

- `PWAT` 帧编解码
- CRC32（poly `0x04C11DB7`）
- AES-128-CBC（与 C 核心相同的零填充/16 字节对齐）
- 命令属性结构、状态响应、流式解析、超时与串行命令队列
- 256 字节读写/工程分块
- I2C 透传扩展命令 501/502 结构（`S_ATCmdI2cTransfer` 变长 36+N 字节：9 个 uint32 头共 36 字节，含设备侧 `m_index`，固定结构 292 字节；`S_ATCmdRspI2cTransfer` 固定 268 字节）、
  `E_ATI2cStatus` 状态与 `E_ATCmdError` I2C 错误码；详见 [PROTOCOL_PORT.md](docs/PROTOCOL_PORT.md) 与
  [I2C 透传扩展设备端开发指南](../../doc/I2C_PASSTHROUGH_DEVICE.md)
- 目标校验值读取扩展命令 503/504 结构（`S_ATCmdReadTargetChecksum` 固定 8 字节：`m_timeoutMs` + 设备侧 `m_index`；
  `S_ATCmdRspTargetChecksum` 固定 8 字节：`m_status` + `m_checksum`）、`E_ATTargetChecksumStatus` 状态与
  `E_ATCmdError` 目标校验值错误码；详见 [PROTOCOL_PORT.md](docs/PROTOCOL_PORT.md) 与
  [目标校验值读取扩展设备端开发指南](../../doc/TARGET_CHECKSUM_DEVICE.md)
- 目标动作扩展命令 505..510 结构（`S_ATCmdTargetPowerOnReset` 固定 8 字节、`S_ATCmdTargetEnterTestMode` 固定 12 字节、
  `S_ATCmdBusRecover` 固定 16 字节；响应 `m_status` + `m_reserved` 固定 8 字节）、`E_ATTargetActionStatus` 状态与
  `E_ATCmdError` 目标动作错误码（3014..3016，独立扩展区间 3000 起）；详见 [PROTOCOL_PORT.md](docs/PROTOCOL_PORT.md) 与
  [目标动作扩展设备端开发指南](../../doc/TARGET_ACTION_DEVICE.md)

测试中包含从真实设备抓取的 golden frames，用来校验帧字节与 C 核心一致。Web 端不调用 C 动态库，因此可以在任意支持 Web Serial 的桌面浏览器运行。

## 目录

```text
src/
  core/              TypeScript AT 协议与客户端
  transport/         Web Serial、MockDevice 传输
  components/        GUI 页面
  App.tsx            页面框架、浏览器检测
  i18n.ts            语言切换与 Python GUI 翻译资源加载
tests/               协议、客户端、编码回归测试
docs/                用户手册、浏览器支持、协议说明
```

## 安全说明

- 设备访问需要用户授权；页面不会自动扫描未授权端口。
- 本地静态页面不需要后端；如部署到 HTTPS 站点，设备数据不会离开浏览器。
- 生产环境建议将页面部署在受控 HTTPS 域名，并在使用后通过浏览器站点设置撤销串口权限。
- 擦除、写入、OptionByte、工程加载和离线启动都会改变设备/目标状态，操作前请确认。
- I2C 写操作会立即作用于目标 I2C 总线；仅在确认设备固件支持扩展命令后使用。
- 目标校验值读取依赖设备固件与目标芯片能力，仅在确认设备固件支持扩展命令 503/504 后使用。
- 目标动作（PowerOnReset、Enter Test Mode、Bus Recover）会改变目标供电/复位/总线状态，仅在确认设备固件支持扩展命令 505..510 后使用，并确认板级安全条件。
- 不要同时用原生 GUI/CLI 和 Web 页面占用同一个串口。

## 许可

与仓库其他部分一致，MIT License。
