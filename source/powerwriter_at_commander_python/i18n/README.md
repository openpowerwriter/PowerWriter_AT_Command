# GUI 语言资源

`i18n/` 下的每个 JSON 文件对应一种界面语言：

```json
{
  "_meta": {"code": "de", "name": "Deutsch"},
  "strings": {
    "Connection": "Verbindung",
    "Language:": "Sprache:"
  }
}
```

## 规则

- 查找键为 `powerwriter_at_gui.py` 中使用的英文原文。
- 缺失键回退到英文。
- `%s`、`%d`、`%%` 占位符必须与英文原文一致；占位符不匹配时该条回退到英文。
- 新增语言：复制 `en.json`，翻译值，并在 `powerwriter_at/i18n.py` 的 `LANGUAGES` 中登记
  语言代码与本地名称。

## 现状

仓库包含 48 个语言文件。中文是术语参考；其他语言基于简体中文语义机器翻译，
并已校验键覆盖与占位符完整性。`PowerWriter AT`、`Flash`、`HEX`、
`CRC32` 等技术名称与所有 `%` 占位符保持英文。从右到左及印度语系文字由系统字体
渲染，窗口布局方向保持从左到右。
