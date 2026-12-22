# 构建指南

本文给出协议核心与各语言 CLI 的构建方式。所有实现共享同一份协议核心，构建产物互不依赖。

## 依赖

| 依赖 | 用途 | 最低版本 |
| --- | --- | --- |
| CMake | C / C++ 构建 | 3.15（CLI）/ 3.21（协议核心静态库） |
| C 编译器 | 协议核心与 bridge | C11 |
| C++ 编译器 | 共享 C++ CLI | C++11 |
| .NET SDK | C# CLI | 7.0 |
| Python | 模拟器、对拍与 Python CLI | 3.8 |
| Node.js / npm | Web GUI 构建与测试 | Node 20.19+ / 22 |
| cryptography（Python 包） | 加密会话测试 | 任意近期版本 |

## 协议核心

协议核心是纯 C 源码，由各实现按需编译：

- `source/powerwriter_at_core/powerwriter_at_api.c`：组帧、CRC、超时、响应校验
- `source/powerwriter_at_core/powerwriter_at_api.h`：公开 API
- `source/powerwriter_at_core/powerwriter_at_type.h`：帧与命令结构
- `source/powerwriter_at_core/3rd/aes`、`3rd/crc`：AES128-CBC 与 CRC32

`powerwriter_at_core/CMakeLists.txt` 可将核心编译为静态库（要求 CMake 3.21）；Python 与共享 C++ CLI 的构建脚本会直接引用这些源文件（CLI 工程要求 CMake 3.15）。

## Python

```bash
cd source/powerwriter_at_commander_python
./build_linux.sh      # Linux
./build_macos.sh      # macOS
build_windows.bat     # Windows
```

产物：

| 平台 | 路径 |
| --- | --- |
| Windows | `lib/windows/x64/powerwriter_at.dll` |
| Linux | `lib/linux/x64/libpowerwriter_at.so` |
| macOS | `lib/macos/<arch>/libpowerwriter_at.dylib` |

可选：使用 PyInstaller 打包独立可执行文件：

```bash
pip install -r requirements-build.txt
python build_exe.py
```

## Windows C++ CLI

```bat
cd source\powerwriter_at_commander_windows
cmake -S . -B build -A x64
cmake --build build --config Release
```

产物：`build\Release\powerwriter_at_cli.exe`

## Linux / macOS C++ CLI

```bash
cd source/powerwriter_at_commander_linux      # 或 powerwriter_at_commander_macos
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j4
```

产物：`build/powerwriter_at_cli`

## Web GUI

Web GUI 位于 `source/powerwriter_at_commander_web`，使用 Web Serial 直接访问设备，不依赖本地服务。

```bash
cd source/powerwriter_at_commander_web
npm install
npm run dev       # 本地开发
npm test          # 协议与客户端回归测试
npm run build     # 生成静态 dist/
npm run preview   # 预览生产构建
```

浏览器要求：Chrome / Edge 桌面版 89+，Opera 75+。页面必须通过 HTTPS 或 localhost 提供；首次连接需要用户点击授权串口。Firefox 和 Safari 不支持 Web Serial。

## C# CLI

先构建 Python 的 bridge 动态库（见上），再构建 C# 项目：

```bash
cd source/powerwriter_at_commander_csharp/powerwriter_at_cli
dotnet build -c Release
```

产物：`bin/Release/net7.0/powerwriter_at_cli_csharp`（Windows 为 `.exe`）。
项目目标框架为 `net7.0`。发布包使用自包含单文件发布：

```bash
dotnet publish -c Release -r <RID> --self-contained true \n  -p:PublishSingleFile=true -p:IncludeNativeLibrariesForSelfExtract=true
```


## 构建选项说明

- C++ CLI 启用 `POWERWRITER_AT_ENCRYPT_ENABLE`，与 bridge 动态库一致，支持 AES128-CBC 会话。
- C# 通过 P/Invoke 使用 bridge 动态库；构建时会把对应平台的库复制到输出目录。
- 所有构建目录、`bin/`、`obj/` 与 Python `dist/` 均已加入 `.gitignore`，不会进入仓库。
