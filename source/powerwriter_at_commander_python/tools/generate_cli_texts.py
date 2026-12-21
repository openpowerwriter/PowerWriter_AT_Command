#!/usr/bin/env python3
# -*- coding: utf-8 -*-
##
# @file    generate_cli_texts.py
# @brief   Generate the C++ and C# CLI help text tables from the command definitions.
# @author  cshsoft (csh@icworkshop.com)
# @copyright MIT License (commercial use permitted)
#
# SPDX-License-Identifier: MIT
#
"""Regenerate the embedded help texts for the native C++ and C# CLIs.

The command definitions in powerwriter_at_cli.py are the single source of the
help contract. Run this script after changing a command, option or help string:

    python tools/generate_cli_texts.py

It rewrites:
    ../powerwriter_at_commander_common/src/cli_help_texts.inc
    ../powerwriter_at_commander_common/src/cli_texts.inc
    ../powerwriter_at_commander_common/src/cli_error_table.inc
    ../powerwriter_at_commander_csharp/powerwriter_at_cli/HelpTexts.cs
    ../powerwriter_at_commander_csharp/powerwriter_at_cli/Texts.cs
    ../powerwriter_at_commander_csharp/powerwriter_at_cli/ErrorTable.cs
"""

from __future__ import annotations

import os
import sys
from pathlib import Path

# argparse wraps help output at the terminal width; always pin it.
os.environ["COLUMNS"] = "80"

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))

import powerwriter_at_cli as cli  # noqa: E402
from powerwriter_at.constants import ATError, ERROR_MESSAGES  # noqa: E402
from powerwriter_at.demo import GUIDE_TEXT, INTRODUCTION  # noqa: E402

ORDER = [
    "",
    "list",
    "doctor",
    "about",
    "guide",
    "info",
    "config-get",
    "config-set",
    "set-baud",
    "connect",
    "status",
    "id",
    "read",
    "write",
    "i2c-write",
    "i2c-read",
    "target-checksum",
    "power-on-reset",
    "enter-test-mode",
    "bus-recover",
    "write-prepare",
    "erase",
    "erase-sector",
    "ob-read",
    "ob-write-vendor",
    "ob-write-user",
    "reset",
    "project-info",
    "project-load",
    "project-disable",
    "offline-start",
    "offline-start-with-barcode",
    "offline-status",
    "project-switch",
    "broadcast",
    "factory-sram",
    "factory-flash",
    "benchmark",
    "barcode-start",
    "extension",
]

CPP_HELP_TABLE = (
    ROOT.parent / "powerwriter_at_commander_common" / "src" / "cli_help_texts.inc"
)
CPP_TEXTS = ROOT.parent / "powerwriter_at_commander_common" / "src" / "cli_texts.inc"
CPP_ERROR_TABLE = (
    ROOT.parent / "powerwriter_at_commander_common" / "src" / "cli_error_table.inc"
)
CSHARP_HELP = (
    ROOT.parent / "powerwriter_at_commander_csharp" / "powerwriter_at_cli" / "HelpTexts.cs"
)
CSHARP_TEXTS = (
    ROOT.parent / "powerwriter_at_commander_csharp" / "powerwriter_at_cli" / "Texts.cs"
)
CSHARP_ERROR_TABLE = (
    ROOT.parent / "powerwriter_at_commander_csharp" / "powerwriter_at_cli" / "ErrorTable.cs"
)


def c_file_header(filename: str, description: str) -> str:
    """Return the common Doxygen/SPDX header for generated C/C++ files."""
    return (
        "/**\n"
        " * @file    %s\n"
        " * @brief   %s\n"
        " * @author  cshsoft (csh@icworkshop.com)\n"
        " * @copyright MIT License (commercial use permitted)\n"
        " *\n"
        " * SPDX-License-Identifier: MIT\n"
        " */\n"
        "// Generated from the shared CLI sources. Do not edit by hand.\n"
        % (filename, description)
    )


def command_help(command: str) -> str:
    if command == "extension":
        return cli.EXTENSION_HELP
    parser = cli.build_parser()
    if command == "":
        return parser.format_help()
    choices = parser._subparsers._group_actions[0].choices
    return choices[command].format_help()


def cpp_help_table() -> str:
    lines = [
        c_file_header("cli_help_texts.inc", "Embedded command help texts."),
        "struct PowerWriterHelpEntry { const char* command; const char* text; };",
        "static const PowerWriterHelpEntry g_powerwriter_help_table[] = {",
    ]
    for command in ORDER:
        lines.append('    {"%s", R"POWERWRITER_AT(%s)POWERWRITER_AT"},' % (command, command_help(command)))
    lines.append("};")
    lines.append(
        'static const char g_powerwriter_cpp_help[] = R"POWERWRITER_AT(%s\n)POWERWRITER_AT";' % cli.CPP_HELP
    )
    lines.append(
        'static const char g_powerwriter_version[] = "PowerWriter AT Commander %s";'
        % cli.__version__
    )
    return "\n".join(lines) + "\n"


def cpp_texts() -> str:
    return (
        c_file_header("cli_texts.inc", "Embedded introduction and guide texts.")
        + 'static const char g_powerwriter_introduction[] = R"POWERWRITER_AT(%s)POWERWRITER_AT";\n\n'
        'static const char g_powerwriter_guide_text[] = R"POWERWRITER_AT(%s)POWERWRITER_AT";\n'
        % (INTRODUCTION, GUIDE_TEXT)
    )


def c_string(text: str) -> str:
    return '"' + text.replace("\\", "\\\\").replace('"', '\\"') + '"'


def error_name(member: str) -> str:
    return "ATError" + "".join(part.capitalize() for part in member.split("_"))


def cpp_error_table() -> str:
    lines = [
        c_file_header("cli_error_table.inc", "Embedded error name and description table."),
        "// {value, name, description-or-nullptr}",
        "static const PowerWriterErrorEntry g_powerwriter_error_table[] = {",
    ]
    for error in ATError:
        lines.append(
            "    {%d, %s, %s},"
            % (int(error), c_string(error_name(error.name)),
               c_string(ERROR_MESSAGES.get(error, error.name)))
        )
    lines.append("};")
    return "\n".join(lines) + "\n"


def csharp_string(text: str) -> str:
    escaped = (
        text.replace("\\", "\\\\")
        .replace('"', '\\"')
        .replace("\r", "\\r")
        .replace("\n", "\\n")
        .replace("\t", "\\t")
    )
    return '"' + escaped + '"'


def csharp_help_table() -> str:
    lines = [
        "/// <summary>",
        "/// Generated command help texts.",
        "/// </summary>",
        "/// <remarks>",
        "/// Author: cshsoft (csh@icworkshop.com)",
        "/// License: MIT (commercial use permitted)",
        "/// SPDX-License-Identifier: MIT",
        "/// </remarks>",
        "// Generated from the shared CLI command definitions. Do not edit by hand.",
        "namespace PowerWriterAT.Cli",
        "{",
        "    internal static class HelpTexts",
        "    {",
        "        public static readonly System.Collections.Generic.Dictionary<string, string> Commands = new()",
        "        {",
    ]
    for command in ORDER:
        lines.append(
            '            ["%s"] = %s,' % (command, csharp_string(command_help(command)))
        )
    lines.append("        };")
    lines.append(
        "        public const string CppHelp = %s;"
        % csharp_string(cli.CPP_HELP + "\n")
    )
    lines.append(
        '        public const string Version = "PowerWriter AT Commander %s";'
        % cli.__version__
    )
    lines.append("    }")
    lines.append("}")
    return "\n".join(lines) + "\n"


def csharp_error_table() -> str:
    lines = [
        "/// <summary>",
        "/// Generated error name and description table.",
        "/// </summary>",
        "/// <remarks>",
        "/// Author: cshsoft (csh@icworkshop.com)",
        "/// License: MIT (commercial use permitted)",
        "/// SPDX-License-Identifier: MIT",
        "/// </remarks>",
        "// Generated from the shared error definitions. Do not edit by hand.",
        "namespace PowerWriterAT.Cli",
        "{",
        "    internal readonly record struct ErrorEntry(string Name, string? Message);",
        "",
        "    internal static class ErrorTable",
        "    {",
        "        public static readonly System.Collections.Generic.Dictionary<int, ErrorEntry> Entries = new()",
        "        {",
    ]
    for error in ATError:
        lines.append(
            "            [%d] = new ErrorEntry(%s, %s),"
            % (int(error), csharp_string(error_name(error.name)),
               csharp_string(ERROR_MESSAGES.get(error, error.name)))
        )
    lines.extend(["        };", "    }", "}"])
    return "\n".join(lines) + "\n"


def csharp_texts() -> str:
    return (
        "/// <summary>\n"
        "/// About and guide texts.\n"
        "/// </summary>\n"
        "/// <remarks>\n"
        "/// Author: cshsoft (csh@icworkshop.com)\n"
        "/// License: MIT (commercial use permitted)\n"
        "/// SPDX-License-Identifier: MIT\n"
        "/// </remarks>\n"
        "// Generated from the shared CLI texts. Do not edit by hand.\n"
        "namespace PowerWriterAT.Cli\n"
        "{\n"
        "    internal static class Texts\n"
        "    {\n"
        "        public const string Introduction = %s;\n\n"
        "        public const string Guide = %s;\n"
        "    }\n"
        "}\n" % (csharp_string(INTRODUCTION), csharp_string(GUIDE_TEXT))
    )


def write(path: Path, text: str) -> None:
    with path.open("w", encoding="utf-8", newline="\n") as stream:
        stream.write(text)
    print("wrote", path)


def main() -> int:
    write(CPP_HELP_TABLE, cpp_help_table())
    write(CPP_TEXTS, cpp_texts())
    write(CPP_ERROR_TABLE, cpp_error_table())
    write(CSHARP_HELP, csharp_help_table())
    write(CSHARP_TEXTS, csharp_texts())
    write(CSHARP_ERROR_TABLE, csharp_error_table())
    return 0


if __name__ == "__main__":
    sys.exit(main())
