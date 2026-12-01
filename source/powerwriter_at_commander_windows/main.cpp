/**
 * @file    main.cpp
 * @brief   Platform entry point for the native CLI.
 * @author  cshsoft (csh@icworkshop.com)
 * @copyright MIT License (commercial use permitted)
 *
 * SPDX-License-Identifier: MIT
 *
 * Windows supplies argv in the active ANSI code page. The shared CLI contract
 * is defined in UTF-8, so this entry point converts the wide command line with
 * CommandLineToArgvW and passes UTF-8 arguments to the common implementation.
 */
#include "cli_common.h"

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>
#pragma comment(lib, "shell32.lib")

#include <string>
#include <vector>
#endif

int main()
{
#if defined(_WIN32)
    int wide_count = 0;
    LPWSTR* wide_arguments = CommandLineToArgvW(GetCommandLineW(), &wide_count);
    std::vector<std::string> storage;
    std::vector<char*> arguments;
    if (wide_arguments) {
        storage.reserve((size_t)wide_count);
        for (int index = 0; index < wide_count; ++index) {
            int length = WideCharToMultiByte(CP_UTF8, 0, wide_arguments[index], -1,
                                             nullptr, 0, nullptr, nullptr);
            std::string value(length > 0 ? (size_t)length - 1 : 0, '\0');
            if (length > 0) {
                WideCharToMultiByte(CP_UTF8, 0, wide_arguments[index], -1,
                                    &value[0], length, nullptr, nullptr);
            }
            storage.push_back(std::move(value));
        }
        LocalFree(wide_arguments);
        arguments.reserve(storage.size());
        for (auto& value : storage) {
            arguments.push_back(&value[0]);
        }
    }
    return powerwriter_cli_main((int)arguments.size(), arguments.data());
#else
    return 0;
#endif
}
