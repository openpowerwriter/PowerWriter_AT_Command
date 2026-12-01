# PowerWriter AT Commander（Windows）

Windows 原生 C++ CLI。协议层复用 `powerwriter_at_core`，
命令、参数、输出与退出码遵循统一命令契约。

## 能力

- 完整命令集：信息与配置、在线读写擦除、OptionByte、复位、离线工程、条码启动、
  广播、工厂测试、`benchmark`、`about`/`guide`/`doctor`/`list`。
- 支持 `-info`、`-read -addr ... -s ...` 等 C++ 扁平参数风格。
- 支持 `--encrypt` / `--encrypt-key` / `--encrypt-iv` 加密会话。
- 支持 `tcp://host:port` 测试传输（设备模拟器）。

## 环境要求

- CMake 3.15+
- Visual Studio 2019/2022 Build Tools（MSVC）
- Windows 10 及以上

## 构建

```bat
cd source\powerwriter_at_commander_windows
cmake -S . -B build -A x64
cmake --build build --config Release
```

产物：`build\Release\powerwriter_at_commander.exe`

## 运行

```bat
build\Release\powerwriter_at_commander.exe list
build\Release\powerwriter_at_commander.exe --port COM23 info --config
build\Release\powerwriter_at_commander.exe --port COM23 read 0x08000000 64
build\Release\powerwriter_at_commander.exe --port COM23 -read -addr 0x08000000 -s 16
```

## 测试

```bash
cd source/powerwriter_at_commander_python
python tools/compare_cli.py --candidate ../powerwriter_at_commander_windows/build/Release/powerwriter_at_commander.exe
```

对拍比较退出码、规范化输出、模拟器命令序列与 `-o` 输出文件。

## 目录结构

```text
powerwriter_at_commander_windows/
  CMakeLists.txt     构建入口
  main.cpp           平台入口（调用共享 CLI）
  build/             构建产物（已忽略）
```

共享实现位于 `source/powerwriter_at_commander_common`。

## 相关文档

- [CLI 参考](../../doc/CLI_REFERENCE.md)
- [构建指南](../../doc/BUILDING.md)
- [测试指南](../../doc/TESTING.md)
