/**
 * @file    cli_output.cpp
 * @brief   Error table, hexdump, configuration formatting and file helpers.
 * @author  cshsoft (csh@icworkshop.com)
 * @copyright MIT License (commercial use permitted)
 *
 * SPDX-License-Identifier: MIT
 */
#include "cli_common.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <sys/stat.h>

#include "cli_error_table.inc"

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

#if defined(_WIN32)
std::wstring powerwriter_utf8_path(const std::string& path)
{
    int length = MultiByteToWideChar(CP_UTF8, 0, path.c_str(), -1, nullptr, 0);
    if (length <= 0) {
        return std::wstring();
    }
    std::wstring wide((size_t)length - 1, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, path.c_str(), -1, &wide[0], length);
    return wide;
}
#endif

static const PowerWriterErrorEntry* find_entry(int code)
{
    for (const auto& entry : g_powerwriter_error_table) {
        if (entry.value == code) {
            return &entry;
        }
    }
    return nullptr;
}

std::string powerwriter_error_name(int code)
{
    const PowerWriterErrorEntry* entry = find_entry(code);
    return entry ? entry->name : "Unknown";
}

std::string powerwriter_describe_error(int code)
{
    const PowerWriterErrorEntry* entry = find_entry(code);
    if (!entry) {
        char buffer[64];
        snprintf(buffer, sizeof(buffer), "Unknown error (0x%08X)", (unsigned int)code);
        return buffer;
    }
    return entry->message ? entry->message : entry->name;
}

std::string powerwriter_format_error(int code)
{
    char code_text[16];
    snprintf(code_text, sizeof(code_text), "[%04X]", (unsigned int)code & 0xFFFFFFFFu);
    return std::string(code_text) + " \xEF\xBC\x9A " + powerwriter_describe_error(code);
}

std::string powerwriter_hexdump(const uint8_t* data, size_t size, uint32_t base)
{
    std::string output;
    char line[160];
    for (size_t offset = 0; offset < size; offset += 16) {
        size_t chunk = std::min<size_t>(16, size - offset);
        std::string hex;
        std::string ascii;
        for (size_t index = 0; index < chunk; ++index) {
            char byte[8];
            snprintf(byte, sizeof(byte), "%02X", data[offset + index]);
            if (!hex.empty()) {
                hex += ' ';
            }
            hex += byte;
            unsigned char value = data[offset + index];
            ascii += (value >= 32 && value < 127) ? (char)value : '.';
        }
        hex.resize(47, ' ');
        snprintf(line, sizeof(line), "%08X  %s  |%s|", (unsigned int)(base + offset),
                 hex.c_str(), ascii.c_str());
        if (!output.empty()) {
            output += '\n';
        }
        output += line;
    }
    return output;
}

std::string powerwriter_fixed_string(const uint8_t* data, size_t size)
{
    size_t length = 0;
    while (length < size && data[length] != 0) {
        ++length;
    }
    return std::string(reinterpret_cast<const char*>(data), length);
}

static const char* erase_label(uint8_t value)
{
    switch (value) {
    case 0: return "No erase";
    case 1: return "Full-chip erase";
    case 2: return "Sector erase";
    default: return nullptr;
    }
}

static const char* vext_label(uint8_t value)
{
    switch (value) {
    case 0: return "1.8V";
    case 1: return "3.3V";
    case 2: return "5.0V";
    case 3: return "External supply";
    default: return nullptr;
    }
}

static const char* clock_label(uint8_t value)
{
    switch (value) {
    case 0: return "20MHz (high speed)";
    case 1: return "10MHz (default)";
    case 2: return "5MHz";
    case 3: return "2MHz";
    case 4: return "1MHz";
    default: return nullptr;
    }
}

static const char* ob_update_label(uint8_t value)
{
    switch (value) {
    case 0: return "No action";
    case 1: return "Write user OptionByte after programming";
    case 2: return "Restore default OptionByte before programming";
    case 3: return "Restore default before programming, write user OptionByte after";
    default: return nullptr;
    }
}

static std::string label_or_value(const char* label, uint8_t value)
{
    if (label) {
        return label;
    }
    return std::to_string((int)value);
}

std::string powerwriter_describe_config(const S_ATCmdRspWriterCfg& config)
{
    std::string vendor = powerwriter_fixed_string(config.m_targetName.m_targetVendor,
                                                 sizeof(config.m_targetName.m_targetVendor));
    std::string series = powerwriter_fixed_string(config.m_targetName.m_targetSeries,
                                                 sizeof(config.m_targetName.m_targetSeries));
    std::string model = powerwriter_fixed_string(config.m_targetName.m_targetModel,
                                                sizeof(config.m_targetName.m_targetModel));

    std::string output;
    output += "Target chip: " + (vendor.empty() ? std::string("-") : vendor) + " / " +
              (series.empty() ? std::string("-") : series) + " / " +
              (model.empty() ? std::string("-") : model) + "\n";
    output += "Erase mode: " + label_or_value(erase_label(config.m_baseCfg.m_eraseType),
                                             config.m_baseCfg.m_eraseType) + "\n";
    output += "Output VEXT: " + label_or_value(vext_label(config.m_baseCfg.m_outputVEXTType),
                                              config.m_baseCfg.m_outputVEXTType) + "\n";
    output += "Clock: " + label_or_value(clock_label(config.m_baseCfg.m_clockType),
                                         config.m_baseCfg.m_clockType) + "\n";
    output += "Buzzer: " + std::string(config.m_baseCfg.m_buzzerEnable ? "On" : "Off") + "\n";
    output += "OptionByte update: " + label_or_value(ob_update_label(config.m_baseCfg.m_obUpdateType),
                                                     config.m_baseCfg.m_obUpdateType) + "\n";
    output += "Offline programming limit: " +
              std::string(config.m_offlineCfg.m_limitOfNumberEnable ? "On" : "Off") +
              " (remaining " + std::to_string((unsigned)config.m_offlineCfg.m_limitOfNumber) + ")\n";
    output += "Target auto-detection: " +
              std::string(config.m_offlineCfg.m_targetAutoEnable ? "On" : "Off") +
              " (insert debounce " +
              std::to_string((unsigned)config.m_offlineCfg.m_targetAutoInDebounce) +
              "ms / removal " +
              std::to_string((unsigned)config.m_offlineCfg.m_targetAutoOutDebounce) + "ms)\n";
    output += "Power off after programming: " +
              std::string(config.m_outputCtrlCfg.m_disablePowerAP ? "Yes" : "No") + "\n";
    output += "Run after programming: " +
              std::string(config.m_outputCtrlCfg.m_runAP ? "Yes" : "No") + "\n";
    output += "Power-on/off debounce: " +
              std::to_string((unsigned)config.m_outputCtrlCfg.m_powerOnDebounce) + "ms / " +
              std::to_string((unsigned)config.m_outputCtrlCfg.m_powerOffDebounce) + "ms\n";
    output += "Reset pin control: " +
              std::to_string((unsigned)config.m_outputCtrlCfg.m_resetType) + "\n";
    return output;
}

bool powerwriter_parse_integer(const std::string& text, uint32_t& value)
{
    if (text.empty()) {
        return false;
    }
    char* end = nullptr;
    unsigned long long parsed = strtoull(text.c_str(), &end, 0);
    if (end == text.c_str() || (end && *end != '\0')) {
        return false;
    }
    value = (uint32_t)parsed;
    return true;
}

bool powerwriter_parse_aes_material(const std::string& text, uint8_t output[16])
{
    std::string cleaned;
    for (size_t index = 0; index < text.size();) {
        if (index + 1 < text.size() && text[index] == '0' &&
            (text[index + 1] == 'x' || text[index + 1] == 'X')) {
            index += 2;
            continue;
        }
        char value = text[index];
        if (value == ' ' || value == ':' || value == ',' || value == '-' ||
            isspace((unsigned char)value)) {
            ++index;
            continue;
        }
        if (!isxdigit((unsigned char)value)) {
            return false;
        }
        cleaned += value;
        ++index;
    }
    if (cleaned.size() != 32) {
        return false;
    }
    for (size_t index = 0; index < 16; ++index) {
        unsigned value = 0;
        if (sscanf(cleaned.c_str() + index * 2, "%2x", &value) != 1) {
            return false;
        }
        output[index] = (uint8_t)value;
    }
    return true;
}

bool powerwriter_read_file(const std::string& path, std::vector<uint8_t>& data)
{
#if defined(_WIN32)
    std::ifstream stream(powerwriter_utf8_path(path).c_str(), std::ios::binary);
#else
    std::ifstream stream(path, std::ios::binary);
#endif
    if (!stream) {
        return false;
    }
    stream.seekg(0, std::ios::end);
    std::streamoff size = stream.tellg();
    stream.seekg(0, std::ios::beg);
    if (size < 0) {
        return false;
    }
    data.resize((size_t)size);
    if (size > 0) {
        stream.read(reinterpret_cast<char*>(data.data()), size);
    }
    return stream.good() || stream.eof();
}

bool powerwriter_write_file(const std::string& path, const uint8_t* data, size_t size)
{
#if defined(_WIN32)
    std::ofstream stream(powerwriter_utf8_path(path).c_str(), std::ios::binary);
#else
    std::ofstream stream(path, std::ios::binary);
#endif
    if (!stream) {
        return false;
    }
    if (size > 0) {
        stream.write(reinterpret_cast<const char*>(data), (std::streamsize)size);
    }
    return stream.good();
}

bool powerwriter_is_regular_file(const std::string& path)
{
#if defined(_WIN32)
    std::wstring wide = powerwriter_utf8_path(path);
    if (wide.empty()) {
        return false;
    }
    struct _stat64 information;
    return _wstat64(wide.c_str(), &information) == 0 &&
           (information.st_mode & _S_IFMT) == _S_IFREG;
#else
    struct stat information;
    return stat(path.c_str(), &information) == 0 &&
           S_ISREG(information.st_mode);
#endif
}

/** @brief Return the value of one ASCII hexadecimal digit, or -1. */
static int powerwriter_hex_value(char ch)
{
    if (ch >= '0' && ch <= '9') {
        return ch - '0';
    }
    if (ch >= 'a' && ch <= 'f') {
        return ch - 'a' + 10;
    }
    if (ch >= 'A' && ch <= 'F') {
        return ch - 'A' + 10;
    }
    return -1;
}

bool powerwriter_parse_hex_bytes(const std::string& text, std::vector<uint8_t>& data,
                                 std::string& error)
{
    data.clear();
    error.clear();
    std::string cleaned;
    cleaned.reserve(text.size());
    for (size_t index = 0; index < text.size();) {
        if (index + 1 < text.size() && text[index] == '0' &&
            (text[index + 1] == 'x' || text[index + 1] == 'X')) {
            index += 2;
            continue;
        }
        char ch = text[index++];
        if (ch == ',' || ch == ':' || ch == '-' ||
            isspace((unsigned char)ch)) {
            continue;
        }
        cleaned += ch;
    }
    if (cleaned.size() % 2 != 0) {
        error = "hexadecimal data has an odd number of digits";
        return false;
    }
    for (char ch : cleaned) {
        if (powerwriter_hex_value(ch) < 0) {
            error = "hexadecimal data contains invalid characters";
            return false;
        }
    }
    data.reserve(cleaned.size() / 2);
    for (size_t index = 0; index < cleaned.size(); index += 2) {
        int high = powerwriter_hex_value(cleaned[index]);
        int low = powerwriter_hex_value(cleaned[index + 1]);
        data.push_back((uint8_t)((high << 4) | low));
    }
    return true;
}
