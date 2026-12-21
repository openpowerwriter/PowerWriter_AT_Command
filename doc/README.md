# 文档索引

> [!IMPORTANT]
> PowerWriter AT 功能默认关闭。使用本工具前，请先打开 PowerWriter 客户端软件，进入 **设置 → 设备首选项** 开启 AT 功能。未开启时，电脑可能无法发现设备，或无法建立 AT 串口连接。

本目录提供与具体语言实现无关的公共文档。

| 文档 | 说明 |
| --- | --- |
| [AT_PROTOCOL.md](AT_PROTOCOL.md) | AT 命令帧结构、命令分类、字段定义与返回状态 |
| [I2C_PASSTHROUGH_DEVICE.md](I2C_PASSTHROUGH_DEVICE.md) | I2C 透传扩展（501/502）设备端开发指南：协议、状态/错误码、固件转发流程、STM32 参考与验收 |
| [TARGET_CHECKSUM_DEVICE.md](TARGET_CHECKSUM_DEVICE.md) | 目标校验值读取扩展（503/504）设备端开发指南：协议、状态/错误码、超时/index、固件流程与验收 |
| [TARGET_ACTION_DEVICE.md](TARGET_ACTION_DEVICE.md) | 目标动作扩展（505..510）设备端开发指南：PowerOnReset、进入测试模式、总线恢复的协议、状态/错误码、超时/index、固件流程与验收 |
| [INTEGRATION.md](INTEGRATION.md) | C/C++、Python、C# 与脚本集成指南（含 I2C 透传、目标校验值与目标动作 API 与错误处理） |
| [CLI_REFERENCE.md](CLI_REFERENCE.md) | 四端统一命令行参考：全局选项、子命令、`extension` 扩展命令集、C++ 扁平参数、退出码 |
| [BUILDING.md](BUILDING.md) | 构建矩阵（自行编译时参考） |
| [TESTING.md](TESTING.md) | 测试与验证方式（维护者参考） |

各实现的专项说明：

| 实现 | 文档 |
| --- | --- |
| Python | [source/powerwriter_at_commander_python/README.md](../source/powerwriter_at_commander_python/README.md) |
| Python 用户手册（中文） | [USER_MANUAL_zh-CN.md](../source/powerwriter_at_commander_python/docs/USER_MANUAL_zh-CN.md) |
| Python 用户手册（English） | [USER_MANUAL_en.md](../source/powerwriter_at_commander_python/docs/USER_MANUAL_en.md) |
| 共享 C++ CLI | [source/powerwriter_at_commander_common/README.md](../source/powerwriter_at_commander_common/README.md) |
| Windows C++ CLI | [source/powerwriter_at_commander_windows/README.md](../source/powerwriter_at_commander_windows/README.md) |
| Linux C++ CLI | [source/powerwriter_at_commander_linux/README.md](../source/powerwriter_at_commander_linux/README.md) |
| macOS C++ CLI | [source/powerwriter_at_commander_macos/README.md](../source/powerwriter_at_commander_macos/README.md) |
| C# CLI | [source/powerwriter_at_commander_csharp/README.md](../source/powerwriter_at_commander_csharp/README.md) |
| 发布自动化 | [.github/RELEASE_AUTOMATION.md](../.github/RELEASE_AUTOMATION.md) |

外部资源：

- PowerWriter 文档中心：<https://docs.powerwriter.com>
- AT 命令接口页面：<https://docs.powerwriter.com/docs/powerwriter_for_arm/reference/ATCommand>
