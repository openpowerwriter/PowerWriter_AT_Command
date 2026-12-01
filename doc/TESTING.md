# 测试指南

测试体系分为四层：Python 单元测试、真机 golden 校验、设备模拟器注入、四端 CLI 对拍。

## 1. Python 单元测试

```bash
cd source/powerwriter_at_commander_python
python -m unittest discover -s tests
```

覆盖：C bridge、帧解析、CLI 参数、GUI 模拟、Intel HEX、串口后端等。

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
离线启动/状态、条码启动、`config-set`、`set-baud`、工厂测试、`benchmark`
（安全与破坏性）、帮助文本、版本、参数错误，以及错误注入与加密会话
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
