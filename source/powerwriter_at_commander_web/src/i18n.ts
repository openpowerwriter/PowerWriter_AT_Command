/**
 * Small, dependency-free i18n layer.
 *
 * English strings are the source keys (the same convention as the Python GUI
 * JSON resources), so an untranslated key remains readable instead of showing
 * a blank label. The Python GUI language JSON files are copied to
 * public/i18n/ and loaded on demand. The curated zhCN dictionary and the
 * per-language overlays under public/i18n/web/ cover web-only strings.
 */

import { LANGUAGES, type Language } from "./languages";

export { LANGUAGES };
export type { Language };

const zhCN: Record<string, string> = {
  "PowerWriter AT Web": "PowerWriter AT Web",
  "Open AT Web Console": "Open AT Web 控制台",
  "Web Serial": "Web Serial",
  "Connect": "连接",
  "Disconnect": "断开",
  "Scan and authorize device": "扫描并授权设备",
  "Authorized ports": "已授权端口",
  "Refresh": "刷新",
  "Baud rate": "波特率",
  "AES128-CBC encryption": "加密通信",
  "Encryption settings": "加密设置",
  "AES128-CBC key (32 hex digits)": "AES128-CBC 密钥（32 位十六进制）",
  "AES128-CBC IV (32 hex digits)": "AES128-CBC 初始向量（32 位十六进制）",
  "The key and IV must match the PowerWriter device settings.":
    "密钥和初始向量必须与 PowerWriter 设备设置一致。",
  "Generate": "生成",
  "Show": "显示",
  "OK": "确定",
  "Cancel": "取消",
  "Not connected": "未连接",
  "Connected": "已连接",
  "Connected to device": "已连接设备",
  "Disconnected": "已断开",
  "Ready": "就绪",
  "Working...": "正在处理...",
  "Device Info": "设备信息",
  "Device Config": "设备配置",
  "Online Operations": "在线操作",
  "Offline Programming": "离线烧录",
  "Broadcast": "广播",
  "Sample Workflow": "示例流程",
  "Log": "日志",
  "Connection": "连接",
  "Model": "型号",
  "Serial number SN": "序列号 SN",
  "Hardware version": "硬件版本",
  "Bootloader": "Bootloader",
  "Interface firmware": "接口固件",
  "Bound library": "协议核心",
  "AT encryption": "AT 加密",
  "Enabled": "已启用",
  "Disabled": "已关闭",
  "Refresh info": "刷新信息",
  "About": "关于",
  "Target info (read-only)": "目标信息（只读）",
  "Vendor": "厂商",
  "Series": "系列",
  "Model name": "型号名称",
  "Basic Settings": "基础设置",
  "Erase mode": "擦除模式",
  "Output VEXT": "输出电压",
  "Target clock": "目标时钟",
  "OptionByte update": "OptionByte 更新",
  "Buzzer": "蜂鸣器",
  "On": "开",
  "Off": "关",
  "Offline Settings": "离线设置",
  "Count limit": "次数限制",
  "Remaining count": "剩余次数",
  "Auto target detect": "自动检测目标",
  "Insertion debounce (ms)": "插入消抖（ms）",
  "Removal debounce (ms)": "移除消抖（ms）",
  "Output Control": "输出控制",
  "Power off after write": "烧录完成后断电",
  "Run after write": "烧录完成后运行",
  "Power-on debounce (ms)": "上电消抖（ms）",
  "Power-off debounce (ms)": "断电消抖（ms）",
  "Reset pin control": "复位引脚控制",
  "Same 0-7 reset modes as Online Operations.":
    "与在线操作相同的 0-7 复位模式。",
  "AT Interface": "AT 接口",
  "AT baud rate": "AT 波特率",
  "Set baud rate": "设置波特率",
  "The device replies at the old baud rate first; the host serial port then switches automatically.":
    "设备先按旧波特率应答，随后主机串口自动切换。",
  "Read config": "读取配置",
  "Apply config": "应用配置",
  "Connect and ID": "连接与 ID",
  "Connect target": "连接目标",
  "Query status": "查询状态",
  "Read ID": "读取 ID",
  "Status": "状态",
  "Chip ID": "芯片 ID",
  "Reset": "复位",
  "Erase": "擦除",
  "Chip erase": "全片擦除",
  "Sector": "扇区",
  "Erase sector": "擦除扇区",
  "Read Target Memory": "读取目标内存",
  "Address": "地址",
  "Length": "长度",
  "Read": "读取",
  "Save": "保存",
  "Write Target Memory": "写入目标内存",
  "File": "文件",
  "Browse": "浏览",
  "Verify after write": "写入后校验",
  "Send write prepare command": "发送写入准备命令",
  "Write": "写入",
  "Send prepare only": "仅发送准备命令",
  "OptionByte": "OptionByte",
  "Read OB": "读取 OptionByte",
  "Write vendor default OB": "写入厂商默认 OptionByte",
  "Write user OB": "写入用户 OptionByte",
  "Factory Test": "工厂测试",
  "Run factory SRAM firmware": "运行工厂 SRAM 固件",
  "Run factory Flash firmware": "运行工厂 Flash 固件",
  "Project Info": "工程信息",
  "Project status": "工程状态",
  "Size": "大小",
  "CRC32": "CRC32",
  "Load project": "加载工程",
  "Project name": "工程名称",
  "Project readback": "工程回读",
  "Enabled (password excluded)": "允许（不含密码）",
  "Option byte checksum": "选项字节校验值",
  "Firmware count": "固件数量",
  "Checksum": "校验值",
  "Total checksum": "固件总校验值",
  "Password": "密码",
  "File name encoding": "文件名编码",
  "Load to writer": "加载到烧录器",
  "Disable Project": "禁用工程",
  "Offline Write": "离线烧录",
  "Start offline write": "开始离线烧录",
  "Offline programming started": "离线烧录已启动",
  "Barcode programming started": "条码烧录已启动",
  "Stop polling": "停止轮询",
  "Switch Project (PWX1)": "切换工程（PWX1）",
  "Reload": "重新加载",
  "Switch": "切换",
  "Start with Barcode": "使用条码启动",
  "Barcode value": "条码内容",
  "Barcode type": "条码类型",
  "Programming": "烧录方式",
  "Address (required)": "地址（必填）",
  "Enable alignment": "启用对齐",
  "Align to bytes": "对齐字节数",
  "Padding byte": "填充字节",
  "Image preview": "图片预览",
  "No image selected": "未选择图片",
  "Start with barcode": "使用条码启动",
  "Direction": "方向",
  "Hex input": "十六进制输入",
  "Keep full AT frame": "保留完整 AT 帧",
  "Wait for response": "等待响应",
  "Send": "发送",
  "Send data": "发送数据",
  "Response": "响应",
  "Broadcast sent": "广播已发送",
  "API call order and dependencies": "API 调用顺序与依赖",
  "Run Sample": "运行示例",
  "Run safe workflow": "运行安全流程",
  "Run full workflow (destructive)": "运行完整流程（破坏性）",
  "Stop": "停止",
  "Batch test settings": "批量测试设置",
  "Not running": "未运行",
  "Not started": "未开始",
  "Show communication frames": "显示通信帧",
  "Clear": "清空",
  "Save log": "保存日志",
  "Language": "语言",
  "PowerWriter only": "仅 PowerWriter",
  "Current browser is not supported": "当前浏览器不受支持",
  "This page requires the Web Serial API. Use a Chromium-based desktop browser.":
    "此页面需要 Web Serial API，请使用 Chromium 内核的桌面浏览器。",
  "Detected browser": "检测到的浏览器",
  "Recommended": "推荐",
  "Open in Chrome": "在 Chrome 中打开",
  "Open in Edge": "在 Edge 中打开",
  "Copy URL": "复制地址",
  "Secure context required. Open this page over HTTPS or localhost.":
    "需要安全上下文，请通过 HTTPS 或 localhost 打开此页面。",
  "The device is connected but the page is not in a secure context.":
    "设备已连接，但当前页面不是安全上下文。",
  "No authorized device. Click “Scan and authorize device”.":
    "没有已授权设备，请点击“扫描并授权设备”。",
  "Select a device": "选择设备",
  "Connecting...": "正在连接...",
  "Connection failed": "连接失败",
  "Operation failed": "操作失败",
  "Operation completed": "操作完成",
  "Invalid value": "参数无效",
  "Confirm": "确认",
  "Are you sure?": "确定执行吗？",
  "This operation may change the device or target state.":
    "此操作可能改变设备或目标芯片状态。",
  "Continue": "继续",
  "Canceled": "已取消",
  "Unknown": "未知",
  "Valid": "有效",
  "Invalid": "无效",
  "Active": "有效",
  "Inactive": "无效",
  "Unknown error": "未知错误",
  "Bytes": "字节",
  "ms": "毫秒",
  "s": "秒",
  "B": "字节",
  "Address is required": "地址必填",
  "Password must be at most 16 bytes": "密码最多 16 字节",
  "Barcode address is required": "条码地址必填",
  "Never use 0x08000000 (interrupt vector table).":
    "不要使用 0x08000000（中断向量表）。",
  "Decode barcode image": "解码条码图片",
  "Decoding...": "正在解码...",
  "No barcode found in image": "图片中未找到条码",
  "Barcode image decoding is not available in this browser; enter the value manually.":
    "当前浏览器不支持条码图片解码，请手动输入内容。",
    "Write data is empty": "写入数据为空",
  "Connect to a device first": "请先连接设备",
  "Disconnecting will stop the current operation.":
    "断开连接会停止当前操作。",
  "Device not connected": "设备未连接",
  "Unexpected response": "响应类型异常",
  "CRC check failed": "CRC 校验失败",
  "Timeout waiting for device response": "等待设备响应超时",
  "Serial port is not open": "串口未打开",
  "Serial port is already in use": "串口已被占用",
  "No serial port available": "没有可用串口",
  "This browser does not support Web Serial.": "当前浏览器不支持 Web Serial。",
  "If your browser is unsupported, use Chrome or Edge desktop 89+.":
    "如果浏览器不受支持，请使用 Chrome 或 Edge 桌面版 89 及以上版本。",
  "The page must be served over HTTPS or localhost.":
    "页面必须通过 HTTPS 或 localhost 提供。",
  "Device operations require explicit authorization.":
    "设备操作需要用户明确授权。",
  "Scanning opens the browser’s serial-device chooser.":
    "扫描会打开浏览器的串口设备选择器。",
  "Authorized devices are remembered by this browser.":
    "已授权设备会被当前浏览器记住。",
  "Only authorized ports are listed. Authorize each new device once with Scan and authorize device.":
    "浏览器仅显示已授权串口；每台新设备需使用“扫描并授权设备”授权一次。",
  "Previous connection was encrypted. Re-enter the Key/IV before connecting.":
    "上次为加密连接，请重新输入 Key/IV 后再连接。",
  "No authorized ports found.": "未找到已授权端口。",
  "No PowerWriter ports.": "未找到 PowerWriter 端口。",
  "No PowerWriter port detected; showing all authorized serial ports.":
    "未检测到 PowerWriter 端口，已显示全部已授权串口。",
  "Connect a PowerWriter and click refresh.": "连接 PowerWriter 后点击刷新。",
  "Device": "设备",
  "Serial": "串口",
  "Select": "选择",
  "Reconnect": "重新连接",
  "Disconnect device": "断开设备",
  "Connected (encrypted)": "已连接（加密）",
  "Connected (plaintext)": "已连接（明文）",
  "Target status": "目标状态",
  "Target connected": "目标已连接",
  "Target not connected": "目标未连接",
  "Connect command sent": "已发送连接命令",
  "Reading...": "读取中...",
  "Writing...": "写入中...",
  "Erasing...": "擦除中...",
  "Loading...": "加载中...",
  "Programming...": "烧录中...",
  "Completed": "已完成",
  "Failed": "失败",
  "Progress": "进度",
  "Result": "结果",
  "Log is empty.": "日志为空。",
  "Download": "下载",
  "Clear log": "清空日志",
  "Workflow is running.": "流程正在运行。",
  "Workflow stopped.": "流程已停止。",
  "Full workflow completed.": "完整流程已完成。",
  "Safe workflow completed.": "安全流程已完成。",
  "Full workflow": "完整流程",
  "Safe workflow": "安全流程",
  "Read range": "读取范围",
  "Target": "目标",
  "PowerWriter": "PowerWriter",
  "Firmware": "固件",
  "Project": "工程",
  "Device configuration": "设备配置",
  "Generated project": "生成的工程",
  "Copied": "已复制",
  "Actions": "操作",
  "Auto reconnect": "自动重连",
  "Stopped by user": "已由用户停止",
  "Offline programming failed": "离线烧录失败",
  "Device disconnected": "设备已断开",
  "About text": "PowerWriter AT Web 是 PowerWriter 开放 AT 接口的浏览器客户端，使用 Web Serial API 和 TypeScript 协议实现。支持的浏览器：Chrome、Edge、Opera 桌面版；不支持 Firefox 和 Safari。",
  "Protocol reference": "协议参考",
  "Invalid hexadecimal data": "十六进制数据无效",
  "Demo mode": "演示模式",
  "Switch theme": "切换主题",
  "Light theme": "浅色主题",
  "Dark theme": "深色主题",
  "Invalid AES key or IV": "AES 密钥或初始向量无效",
  "Navigation": "导航",
  "Browser": "浏览器",
  "Protocol": "协议",
  "AT Command": "AT 命令",
  "AT Command reference": "AT 命令接口",
  "AT CLI guide": "AT CLI 使用说明",
  "Documentation and repositories": "官方文档与开源仓库",
  "No file selected": "未选择文件",
  "Not read yet": "尚未读取",
  "Retry": "重试",
  "Web Serial unavailable": "Web Serial 不可用",
  "Workspace": "工作区",
  "Barcode value is empty": "条码内容为空",
  "Broadcast data is empty": "广播数据为空",
  "The full workflow erases/writes Flash, writes OptionByte and loads an offline project.": "完整流程会擦除/写入 Flash、写 OptionByte 并加载离线工程。",
  "Verify failed: readback does not match": "校验失败：回读数据不一致",
  "Hold hardware reset low": "按住硬件复位（低电平）",
  "Hardware reset high-Z (no reset)": "硬件复位高阻（不复位）",
  "Hardware reset": "硬件复位",
  "Hardware reset + core reset": "硬件复位 + 内核复位",
  "Software core reset": "软件内核复位",
  "Software vector reset": "软件向量复位",
  "Power-on reset only": "仅上电复位",
  "Power-on reset and release ports": "上电复位并释放端口",
  "No erase": "不擦除",
  "Full-chip erase": "全片擦除",
  "Sector erase": "扇区擦除",
  "External supply": "外部供电",
  "20 MHz (high speed)": "20 MHz（高速）",
  "10 MHz (default)": "10 MHz（默认）",
  "No action": "不操作",
  "Write user OptionByte after programming": "烧录后写入用户 OptionByte",
  "Restore default OptionByte before programming": "烧录前恢复默认 OptionByte",
  "Restore default before programming, write user OptionByte after": "烧录前恢复默认，烧录后写入用户 OptionByte",
  "String (little endian)": "字符串（小端）",
  "String (big endian)": "字符串（大端）",
  "BCD8421 compressed (little endian)": "BCD8421 压缩（小端）",
  "BCD8421 compressed (big endian)": "BCD8421 压缩（大端）",
  "BCD8421 uncompressed (little endian)": "BCD8421 非压缩（小端）",
  "BCD8421 uncompressed (big endian)": "BCD8421 非压缩（大端）",
  "Decimal (little endian)": "十进制（小端）",
  "Decimal (big endian)": "十进制（大端）",
  "Hexadecimal (little endian)": "十六进制（小端）",
  "Hexadecimal (big endian)": "十六进制（大端）",
  "Four-character string (big endian)": "四字符字符串（大端）",
  "Program barcode only": "仅写入条码",
  "Program barcode during offline programming": "离线烧录时写入条码",
  "USB-CDC → UART": "USB-CDC → UART",
  "UART → USB-CDC": "UART → USB-CDC",
    "This Chromium browser does not expose Web Serial. Update to Chrome or Edge desktop 89 or later.": "当前 Chromium 浏览器未提供 Web Serial，请升级到 Chrome 或 Edge 桌面版 89 及以上版本。",
  "This browser does not support Web Serial. Use Chrome or Edge desktop 89 or later.": "当前浏览器不支持 Web Serial，请使用 Chrome 或 Edge 桌面版 89 及以上版本。",
  "Web Serial requires Chrome or Edge 89 or later.": "Web Serial 需要 Chrome 或 Edge 89 及以上版本。",
  "Web Serial requires Opera 75 or later.": "Web Serial 需要 Opera 75 及以上版本。",
    "No error": "无错误",
  "Data CRC check failed": "数据 CRC 校验失败",
  "Product type mismatch": "产品类型不匹配",
  "Device busy": "设备忙",
  "Device is in use": "设备正在使用中",
  "Configuration error": "设备配置错误",
  "Target chip OptionByte configuration error": "目标芯片 OptionByte 配置错误",
  "Target chip not connected": "目标芯片未连接",
  "Target chip erase failed": "目标芯片擦除失败",
  "Target chip write failed": "目标芯片写入失败",
  "Target chip read failed": "目标芯片读取失败",
  "Timed out waiting for device response": "等待设备响应超时",
  "Invalid packet length": "数据包长度错误",
  "Invalid target chip type": "目标芯片类型错误",
  "Failed to read target chip ID": "读取目标芯片 ID 失败",
  "The writer update firmware failed": "设备固件升级失败",
  "Target chip read protection is enabled": "目标芯片读保护已开启",
  "Failed to write Flash data": "写入 Flash 失败",
  "Failed to write OptionByte": "写入 OptionByte 失败",
  "Writer SN is invalid or mismatched": "烧录器 SN 无效或不匹配",
  "Offline programming count exhausted": "离线烧录次数已用尽",
  "Invalid offline project version": "离线工程版本错误",
  "Invalid offline project OEM": "离线工程 OEM 不匹配",
  "Invalid offline project Magic tag": "离线工程 Magic 标记错误",
  "Offline project data is corrupted": "离线工程数据损坏",
  "Offline project is disabled": "离线工程已禁用",
  "Invalid data length": "数据长度错误",
  "Communication port error": "串口通信错误",
  "Communication packet error": "通信数据包错误",
  "Unsupported command or invalid response type": "命令不支持或响应类型错误",
  "Parameter is empty": "参数为空",
  "Authentication password is incorrect": "认证密码错误",
  "Factory test is not enabled": "工厂测试未开启",
  "Factory test has no SRAM firmware": "工厂测试没有 SRAM 固件",
  "Factory test has no flash firmware": "工厂测试没有 Flash 固件",
  "AT UART feature is not enabled": "AT UART 功能未开启",
  "Factory test failed": "AT 工厂测试失败",
  "AT command initialization failed": "AT 命令初始化失败",
  "Firmware count exceeds the limit": "固件数量超出限制",
  "Project file is empty": "工程文件为空",
  "Write complete": "写入完成",
  "Connection closed": "连接已关闭",
  "Receive parse failed": "接收解析失败",
  "Received an unmatched response frame": "收到未匹配的响应帧",
  "Device returned 0 bytes of data": "设备返回 0 字节数据",
    "Project password must be at most 16 bytes": "工程密码最多 16 字节",
  "I2C Pass-through": "I2C 透传",
  "Extension command for specific chips only. I2C pass-through is available only on PowerWriter devices with specific custom firmware for specific custom chips; confirm support with technical support before use. It is not guaranteed on all devices.":
    "扩展命令，仅适用于特定芯片。I2C 透传仅在具备特定定制固件并面向特定定制芯片的 PowerWriter 设备上可用；使用前请与技术支持确认是否支持，并非所有设备都保证支持。",
  "Bus parameters": "总线参数",
  "Slave address": "从机地址",
  "7-bit 0x00..0x7F; 10-bit 0x000..0x3FF": "7 位 0x00..0x7F；10 位 0x000..0x3FF",
  "Address width": "地址位宽",
  "10-bit address": "10 位地址",
  "Access address": "访问地址",
  "MSB first; only the low access-address-length bytes are sent": "高位在前；仅发送访问地址长度指定的低位字节",
  "Access address length": "访问地址长度",
  "0..4; 0 sends no access address prefix": "0..4；0 表示不发送访问地址前缀",
  "Clock (kHz)": "时钟（kHz）",
  "0 = default 100 kHz": "0 = 默认 100 kHz",
  "Timeout (ms)": "超时（ms）",
  "0 = default 1000 ms": "0 = 默认 1000 ms",
  "Index": "索引",
  "Passed to PowerWriter only (e.g. channel index); not sent to the I2C slave": "仅传递给 PowerWriter（例如通道索引），不会发送到 I2C 从机",
  "Index must be 0..0xFFFFFFFF": "索引必须为 0..0xFFFFFFFF",
  "Read phase": "读取阶段",
  "Repeated START is ignored for direct reads": "直接读取时忽略重复起始",
  "Repeated START (read)": "重复起始（读取）",
  "Clock 0 selects": "时钟 0 表示",
  "Timeout 0 selects": "超时 0 表示",
  "Write data (hex)": "写入数据（十六进制）",
  "Hex bytes separated by spaces, commas, colons, dashes or 0x prefixes": "十六进制字节，可用空格、逗号、冒号、短横线或 0x 前缀分隔",
  "Parsed bytes": "解析字节数",
  "Write buffer:": "写入缓冲区：",
  "Page %d / %d": "第 %d / %d 页",
  "Previous page": "上一页",
  "Next page": "下一页",
  "Write buffer page": "写入缓冲区页",
  "No data": "无数据",
  "Loaded files are sent in 256-byte pages with the same I2C parameters; the last page uses the actual remaining length.": "加载的文件按 256 字节分页发送，每页使用相同 I2C 参数；最后一页按实际剩余长度发送。",
  "Optional (0..%d); empty writes all loaded bytes; sent in 256-byte pages": "可选（0..%d）；留空则写入全部加载字节，并按 256 字节分页发送",
  "Write length must be 0..%d": "写入长度必须为 0..%d",
  "Load data from file": "从文件加载数据",
  "Clear file": "清除文件",
  "Write length": "写入长度",
  "Optional (0..256); empty writes all input bytes": "可选（0..256）；留空则写入全部输入字节",
  "Read length": "读取长度",
  "1..256": "1..256",
  "Save read data to file": "保存读取数据到文件",
  "Read output": "读取输出",
  "7-bit slave address must be 0x00..0x7F": "7 位从机地址必须为 0x00..0x7F",
  "10-bit slave address must be 0x000..0x3FF": "10 位从机地址必须为 0x000..0x3FF",
  "Access address length must be 0..4": "访问地址长度必须为 0..4",
  "Access address does not fit in the selected access address length": "访问地址超出所选访问地址长度的范围",
  "Clock must be 0..3400 kHz": "时钟必须为 0..3400 kHz",
  "Timeout must be 0..60000 ms": "超时必须为 0..60000 ms",
  "Write length must be 0..256": "写入长度必须为 0..256",
  "Write length exceeds the available data": "写入长度超过可用数据长度",
  "Write data exceeds 256 bytes; set a write length of 0..256": "写入数据超过 256 字节；请设置 0..256 的写入长度",
  "Read length must be 1..256": "读取长度必须为 1..256",
  "I2C status": "I2C 状态",
  "I2C write completed: %d byte(s) acknowledged": "I2C 写入完成：已应答 %d 字节",
  "I2C read completed: %d byte(s)": "I2C 读取完成：%d 字节",
  "Invalid I2C transfer parameter": "I2C 传输参数无效",
  "I2C slave address was not acknowledged (NACK)": "I2C 从机地址未被应答（NACK）",
  "I2C access address was not acknowledged (NACK)": "I2C 访问地址未被应答（NACK）",
  "I2C write data was not acknowledged (NACK)": "I2C 写入数据未被应答（NACK）",
  "I2C bus error": "I2C 总线错误",
  "I2C arbitration lost": "I2C 仲裁丢失",
  "I2C pass-through is not supported by this device/firmware or the requested mode/clock is unsupported": "当前设备/固件不支持 I2C 透传，或请求的模式/时钟不受支持",
  "Target Checksum": "目标校验值",
  "Extension command for specific chips only. Target checksum reading is available only on PowerWriter devices with specific custom firmware for specific custom chips; confirm support with technical support before use. It is not guaranteed on all devices.":
    "扩展命令，仅适用于特定芯片。目标校验值读取仅在具备特定定制固件并面向特定定制芯片的 PowerWriter 设备上可用；使用前请与技术支持确认是否支持，并非所有设备都保证支持。",
  "Checksum parameters": "校验值参数",
  "Default 3000 ms, max 120000 ms; 0 selects the device default":
    "默认 3000 ms，最大 120000 ms；填 0 使用设备默认值",
  "Timeout must be 0..120000 ms": "超时必须为 0..120000 ms",
  "Passed to PowerWriter only (e.g. channel index); not sent to the target chip":
    "仅传递给 PowerWriter（例如通道索引）；不会发送到目标芯片",
  "Read Target Checksum": "读取目标校验值",
  "Target checksum status": "目标校验值状态",
  "Target checksum complete: 0x{checksum} (timeout={timeout} ms, index={index})":
    "目标校验值读取完成：0x{checksum}（超时={timeout} ms，Index={index}）",
  "Target checksum read failed": "目标校验值读取失败",
  "Checksum result": "校验值结果",
  "Checksum value": "校验值",
  "4-byte value (little-endian)": "4 字节值（小端序）",
  "Extensions": "扩展",
  "Barcode Start": "条码启动",
  "Extension Actions": "扩展动作",
  "Action parameters": "动作参数",
  "Action result": "动作结果",
  "PowerOnReset": "PowerOnReset",
  "Execute one board-level PowerOnReset sequence.": "执行一次板级 PowerOnReset 时序。",
  "Enter Test Mode": "进入测试模式",
  "Mode": "模式",
  "Mode must be 0..0xFFFFFFFF": "模式必须为 0..0xFFFFFFFF",
  "0 = default test mode": "0 = 默认测试模式",
  "Bus Recover": "总线恢复",
  "Recover Bus": "恢复总线",
  "Bus": "总线",
  "Bus must be 0..0xFFFFFFFF": "总线必须为 0..0xFFFFFFFF",
  "0 = I2C": "0 = I2C",
  "SCL pulses": "SCL 脉冲数",
  "SCL pulses must be 0..255": "SCL 脉冲数必须为 0..255",
  "0 = default 9; range 1..255": "0 = 默认 9；范围 1..255",
  "Extension command for specific chips only. Target action commands are available only on PowerWriter devices with specific custom firmware for specific custom chips; confirm support with technical support before use. It is not guaranteed on all devices.":
    "扩展命令，仅适用于特定芯片。目标动作命令仅在具备特定定制固件并面向特定定制芯片的 PowerWriter 设备上可用；使用前请与技术支持确认是否支持，并非所有设备都保证支持。",
  "Target action status": "目标动作状态",
  "Invalid target action request parameter": "目标动作请求参数无效",
  "Target action command is not supported by this device/firmware or the requested mode/bus is unsupported":
    "当前设备/固件不支持目标动作命令，或请求的模式/总线不受支持",
  "Target action execution failed": "目标动作执行失败",
  "PowerOnReset complete (timeout={timeout} ms, index={index})":
    "PowerOnReset 完成（超时={timeout} ms，Index={index}）",
  "PowerOnReset failed": "PowerOnReset 失败",
  "Enter test mode complete: mode={mode} (timeout={timeout} ms, index={index})":
    "进入测试模式完成：mode={mode}（超时={timeout} ms，Index={index}）",
  "Enter test mode failed": "进入测试模式失败",
  "Bus recover complete: bus={bus}, scl-pulses={sclPulses} (timeout={timeout} ms, index={index})":
    "总线恢复完成：bus={bus}，scl-pulses={sclPulses}（超时={timeout} ms，Index={index}）",
  "Bus recover failed": "总线恢复失败",
};

const remoteDictionaries: Record<string, Record<string, string>> = {};
const normalizedDictionaries: Record<string, Record<string, string>> = {};
const languageStorageKey = "powerwriter-at-web-language";
const listeners = new Set<(language: Language) => void>();
let currentLanguage: Language = detectLanguage();

function normalizeKey(text: string): string {
  return text.toLowerCase().replace(/[^a-z0-9一-鿿]+/g, "");
}

function dictionaryFor(language: Language): Record<string, string> {
  if (language === "zh-CN") {
    return { ...(remoteDictionaries[language] ?? {}), ...zhCN };
  }
  return remoteDictionaries[language] ?? {};
}

export function detectLanguage(): Language {
  try {
    const saved = localStorage.getItem(languageStorageKey);
    if (saved && LANGUAGES.some((item) => item.code === saved)) return saved as Language;
    const browser = navigator.language;
    const exact = LANGUAGES.find((item) => item.code.toLowerCase() === browser.toLowerCase());
    if (exact) return exact.code;
    const base = browser.split("-")[0].toLowerCase();
    const byBase = LANGUAGES.find((item) => item.code.toLowerCase() === base);
    if (byBase) return byBase.code;
    return browser.toLowerCase().startsWith("zh") ? "zh-CN" : "en";
  } catch {
    return "en";
  }
}

export function getLanguage(): Language {
  return currentLanguage;
}

async function loadWebExtra(language: Language): Promise<Record<string, string>> {
  try {
    const url = new URL(`i18n/web/${language}.json`, document.baseURI);
    const response = await fetch(url);
    if (!response.ok) return {};
    const data = await response.json() as { strings?: Record<string, string> };
    return data.strings ?? {};
  } catch {
    return {};
  }
}

async function loadLanguage(language: Language): Promise<void> {
  if (language === "en" || remoteDictionaries[language]) return;
  if (typeof fetch !== "function" || typeof document === "undefined") return;
  try {
    const url = new URL(`i18n/${language}.json`, document.baseURI);
    const [response, webExtra] = await Promise.all([
      fetch(url),
      language === "zh-CN" ? Promise.resolve<Record<string, string>>({}) : loadWebExtra(language),
    ]);
    if (!response.ok) return;
    const data = await response.json() as { strings?: Record<string, string> };
    if (!data.strings) return;
    // Python GUI strings win on shared keys; the web overlay only fills in
    // strings that exist solely in the browser console.
    const strings = { ...webExtra, ...data.strings };
    remoteDictionaries[language] = strings;
    const normalized: Record<string, string> = {};
    for (const [key, value] of Object.entries(strings)) normalized[normalizeKey(key)] = value;
    normalizedDictionaries[language] = normalized;
    if (currentLanguage === language) {
      for (const listener of listeners) listener(language);
    }
  } catch {
    // A missing translation file falls back to English source strings.
  }
}

export function setLanguage(language: Language): void {
  if (language === currentLanguage) {
    void loadLanguage(language);
    return;
  }
  currentLanguage = language;
  try {
    localStorage.setItem(languageStorageKey, language);
    document.documentElement.lang = language;
  } catch {
    /* ignore storage/SSR errors */
  }
  for (const listener of listeners) listener(language);
  void loadLanguage(language);
}

export function subscribeLanguage(listener: (language: Language) => void): () => void {
  listeners.add(listener);
  return () => listeners.delete(listener);
}

export function t(text: string, params?: Record<string, string | number>): string {
  const dictionary = dictionaryFor(currentLanguage);
  let result = dictionary[text];
  if (result === undefined) {
    result = normalizedDictionaries[currentLanguage]?.[normalizeKey(text)];
  }
  result ??= text;
  if (params) {
    for (const [key, value] of Object.entries(params)) {
      result = result.replaceAll(`{${key}}`, String(value));
    }
  }
  return result;
}

void loadLanguage(currentLanguage);
