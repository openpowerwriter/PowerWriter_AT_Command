# 发布自动化

发布流程由两个 GitHub Actions 工作流组成：

| 工作流 | 作用 |
| --- | --- |
| `powerwriter_at_python.yml` | 在 Windows / Linux / macOS 构建 C 库与独立可执行文件，并创建或更新 Release |
| `sync_release_assets.yml` | 从已有 Actions 运行重建平台 ZIP，并同步到 GitHub Release 与 Gitee |

## 自动发布

`powerwriter_at_python.yml` 在推送到 `main` 时：

1. 三平台分别构建 Python bridge、Python CLI/GUI、C++ CLI 与 C# 自包含 CLI；
2. 每个平台的 ZIP 同时包含：
   - `powerwriter_at_cli`（C++）
   - `powerwriter_at_cli_csharp`（C#，自包含单文件）
   - `powerwriter_at_cli_python`（Python CLI）
   - `powerwriter_at_gui_python`（Python GUI）
3. 生成三个平台 ZIP（包含可执行文件与对应运行时库）；发布包只包含构建产物，
   不包含 `source/_device_test_internal/` 与 STM32 示例；
4. 创建标签 `v<version>-build.<run_number>` 的 Release，上传 ZIP，并标记为 Latest。

手动发布 GitHub Release 时，工作流会把同样的 ZIP 上传到该 Release，而不是新建。

## Gitee 100 MB 限制

Gitee 单个 Release 附件上限为 100 MB。`sync_gitee_release.py` 会自动把超限 ZIP
切成 45 MB 分卷，并额外上传 `GITEE_PARTS_README.txt` 说明重组方式与 SHA-256。
分卷名称形如 `powerwriter-at-linux.zip.part-00`，在 Linux/macOS 用：

```bash
cat powerwriter-at-linux.zip.part-* > powerwriter-at-linux.zip
```

Windows 使用 `copy /b` 或 Git Bash 的 `cat` 重组。GitHub Release 仍保留完整 ZIP。

## Gitee 镜像

配置 Gitee 个人访问令牌（需要 `projects` 权限），在 GitHub 仓库中添加 Actions
Secret：

```text
GitHub 仓库 -> Settings -> Secrets and variables -> Actions
名称: GITEE_TOKEN
```

工作流默认目标为 `openpowerwriter/PowerWriter_AT_Command`，Gitee Release 使用与
GitHub 相同的标签、名称、描述与预发布标记。标签不存在时从 `main` 创建，可通过
`GITEE_TARGET_COMMITISH` 调整。

未配置 `GITEE_TOKEN` 时，Gitee 步骤记录警告并跳过，GitHub Release 仍正常发布。
Gitee Go 仅提供 Linux 构建镜像，因此 Windows 与 macOS 二进制在 GitHub 构建后镜像
上传。Gitee 上传为串行操作，单文件默认超时 60 分钟（`GITEE_UPLOAD_TIMEOUT=3600`），
必要时可调大；手动修复工作流最长允许 5 小时。

## 修复已有发布

`sync_release_assets.yml` 支持从已有 Actions 运行重建三个平台 ZIP 并上传到 GitHub
Release，同时镜像到 Gitee。手动运行参数：

- `tag`：Release 标签，例如 `V1.0.0`；
- `run_id`：可选，包含 `powerwriter-at-*` 三个产物的 Actions 运行 ID。

`run_id` 留空时，直接镜像已附加到 GitHub Release 的 ZIP 文件。
