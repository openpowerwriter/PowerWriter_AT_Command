/**
 * @file    cli_commands.cpp
 * @brief   Command-line parsing, dispatch and command implementations.
 * @author  cshsoft (csh@icworkshop.com)
 * @copyright MIT License (commercial use permitted)
 *
 * SPDX-License-Identifier: MIT
 */
#include "cli_common.h"
#include "powerwriter_at_crypto.h"
#include "cli_texts.inc"
#include "cli_help_texts.inc"

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <functional>
#include <iostream>
#include <random>
#include <string>
#include <thread>
#include <vector>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <iconv.h>
#endif

#if defined(_WIN32)
#include <io.h>
#define POWERWRITER_ISATTY _isatty
#define POWERWRITER_FILENO _fileno
#else
#include <unistd.h>
#define POWERWRITER_ISATTY isatty
#define POWERWRITER_FILENO fileno
#endif

#if defined(__APPLE__)
#include <mach-o/dyld.h>
#endif

PowerWriterDevice* g_powerwriter_device = nullptr;

static const int kPackageSize = PW_PACKAGE_SIZE;

static void powerwriter_log(const CliOptions& options, const char* level,
                            const std::string& message);

// ---------------------------------------------------------------------------
// Device
// ---------------------------------------------------------------------------
static bool powerwriter_stream_out(S_ATCmdFrame* frame, int /*timeout*/)
{
    if (!g_powerwriter_device || !g_powerwriter_device->transport) {
        return false;
    }
    if (g_powerwriter_device->debug) {
        fprintf(stderr, "[Debug] TX AT frame %d bytes (cmd=0x%08X)\n",
                (int)frame->m_frameLength,
                (unsigned int)frame->m_payload.m_cmdType & 0xFFFFFFFFu);
    }
    return g_powerwriter_device->transport->write(
        reinterpret_cast<const uint8_t*>(frame), frame->m_frameLength);
}

static void powerwriter_event_out(void* /*object*/, S_ATCmdEvent event)
{
    if (!g_powerwriter_device || !g_powerwriter_device->debug) {
        return;
    }
    switch (event) {
    case ATEventError:
        fprintf(stderr, "[Debug] AT event: communication error\n");
        break;
    case ATEventCmd:
        fprintf(stderr, "[Debug] AT event: command received\n");
        break;
    default:
        fprintf(stderr, "[Debug] AT event: %d\n", (int)event);
        break;
    }
}

bool PowerWriterDevice::open(const CliOptions& options, std::string& error)
{
    close();
    uint8_t key[16];
    uint8_t iv[16];
    if (!options.encrypt_key.empty() || !options.encrypt_iv.empty()) {
        if (!options.encrypt) {
            error = "AES key/IV require encrypted communication to be enabled";
            return false;
        }
        if (options.encrypt_key.empty() || options.encrypt_iv.empty()) {
            error = "AES key and IV must be provided together";
            return false;
        }
        if (!powerwriter_parse_aes_material(options.encrypt_key, key)) {
            error = "AES key must contain exactly 32 hexadecimal digits (16 bytes)";
            return false;
        }
        if (!powerwriter_parse_aes_material(options.encrypt_iv, iv)) {
            error = "AES IV must contain exactly 32 hexadecimal digits (16 bytes)";
            return false;
        }
        powerwriter_at_crypto_set_key_iv(key, iv);
    }

    std::string port = options.port;
    if (port.empty()) {
        auto ports = powerwriter_list_ports();
        std::vector<SerialPortItem> matched;
        for (const auto& item : ports) {
            if (item.is_powerwriter) {
                matched.push_back(item);
            }
        }
        if (matched.size() == 1) {
            port = matched[0].device;
        } else if (matched.empty() && ports.size() == 1) {
            port = ports[0].device;
        } else {
            error = matched.size() > 1
                        ? "Multiple PowerWriter devices found; specify one with --port"
                        : "No serial port available; connect a device and specify one with --port";
            return false;
        }
    }

    try {
        auto receiver = [](const uint8_t* data, size_t size) {
            if (g_powerwriter_device && g_powerwriter_device->initialized) {
                powerwriter_at_datain(&g_powerwriter_device->channel, (void*)data, size);
            }
        };
        if (port.rfind("tcp://", 0) == 0) {
            transport = powerwriter_open_tcp_transport(port.substr(6), receiver);
        } else {
            transport = powerwriter_open_serial_transport(port, options.baudrate, receiver);
        }
    } catch (const std::exception& exception) {
        error = exception.what();
        return false;
    }

    g_powerwriter_device = this;
    if (!powerwriter_at_init(&channel, options.encrypt, powerwriter_stream_out,
                             powerwriter_event_out)) {
        error = "Initial PowerWriter AT commander failed";
        close();
        return false;
    }
    initialized = true;
    encrypt = options.encrypt;
    debug = options.debug;
    quiet = options.quiet;
    this->port = port;
    baudrate = options.baudrate;
    return true;
}

void PowerWriterDevice::close()
{
    const bool had_channel = initialized;
    initialized = false;
    if (transport) {
        transport->close();
        delete transport;
        transport = nullptr;
    }
    if (had_channel) {
        powerwriter_at_deinit(&channel);
    }
    if (g_powerwriter_device == this) {
        g_powerwriter_device = nullptr;
    }
}

int PowerWriterDevice::last_error() const
{
    return (int)powerwriter_at_last_error(const_cast<S_ATChannel*>(&channel));
}

std::string PowerWriterDevice::last_error_text() const
{
    return powerwriter_format_error(last_error());
}

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------
static bool powerwriter_confirm(const CliOptions& options, const std::string& message)
{
    if (options.assume_yes) {
        return true;
    }
    if (!POWERWRITER_ISATTY(POWERWRITER_FILENO(stdin))) {
        fprintf(stderr,
                "This operation modifies device or target chip data; add --yes to confirm\n");
        return false;
    }
    printf("%s [y/N]: ", message.c_str());
    fflush(stdout);
    std::string answer;
    std::getline(std::cin, answer);
    std::transform(answer.begin(), answer.end(), answer.begin(),
                   [](unsigned char value) { return (char)tolower(value); });
    if (answer != "y" && answer != "yes") {
        fprintf(stderr, "Cancelled\n");
        return false;
    }
    return true;
}

static int powerwriter_fail(const PowerWriterDevice& device,
                            const std::string& action = std::string())
{
    int code = device.last_error();
    if (code == 0) {
        code = 43; // ATErrorCmd, matching the Python binding.
    }
    std::string message = powerwriter_format_error(code);
    if (!action.empty()) {
        message += " (" + action + " failed)";
    }
    fprintf(stderr, "[Error] %s\n", message.c_str());
    return 1;
}

// ---------------------------------------------------------------------------
// Help and argument contract
// ---------------------------------------------------------------------------
static std::string powerwriter_help_text(const std::string& command)
{
    for (const auto& entry : g_powerwriter_help_table) {
        if (command == entry.command) {
            return entry.text;
        }
    }
    return std::string();
}

static std::string powerwriter_usage_text(const std::string& command)
{
    std::string text = powerwriter_help_text(command);
    size_t start = text.find("usage:");
    if (start == std::string::npos) {
        return std::string();
    }
    size_t end = text.find("\n\n", start);
    return end == std::string::npos ? text.substr(start)
                                    : text.substr(start, end - start);
}

static int powerwriter_argument_error(const std::string& command,
                                      const std::string& message)
{
    std::string usage = powerwriter_usage_text(command);
    if (!usage.empty()) {
        fprintf(stderr, "%s\n", usage.c_str());
    }
    if (command.empty()) {
        fprintf(stderr, "powerwriter_at_commander: error: %s\n", message.c_str());
    } else {
        fprintf(stderr, "powerwriter_at_commander %s: error: %s\n", command.c_str(),
                message.c_str());
    }
    return 2;
}

static bool powerwriter_is_choice(const std::string& value,
                                  std::initializer_list<const char*> choices)
{
    for (const char* choice : choices) {
        if (value == choice) {
            return true;
        }
    }
    return false;
}

static std::string powerwriter_invalid_choice(const std::string& option,
                                              const std::string& value,
                                              std::initializer_list<const char*> choices)
{
    std::string text = "argument " + option + ": invalid choice: '" + value +
                       "' (choose from ";
    bool first = true;
    for (const char* choice : choices) {
        if (!first) {
            text += ", ";
        }
        text += std::string("'") + choice + "'";
        first = false;
    }
    text += ")";
    return text;
}

static std::string powerwriter_invalid_choice_int(const std::string& option,
                                                  const std::string& value,
                                                  int first_choice, int last_choice)
{
    std::string text = "argument " + option + ": invalid choice: '" + value +
                       "' (choose from ";
    for (int choice = first_choice; choice <= last_choice; ++choice) {
        if (choice != first_choice) {
            text += ", ";
        }
        text += std::to_string(choice);
    }
    text += ")";
    return text;
}

static std::string powerwriter_encode_project_name(const std::string& name,
                                                   const std::string& encoding)
{
    if (encoding.empty() || encoding == "auto" || encoding == "utf-8") {
        return name;
    }
    if (encoding != "gbk" && encoding != "gb2312" && encoding != "gb18030") {
        return name;
    }
#if defined(_WIN32)
    int wide_length = MultiByteToWideChar(CP_UTF8, 0, name.c_str(), -1, nullptr, 0);
    if (wide_length <= 0) {
        return name;
    }
    std::vector<wchar_t> wide((size_t)wide_length);
    MultiByteToWideChar(CP_UTF8, 0, name.c_str(), -1, wide.data(), wide_length);
    int narrow_length = WideCharToMultiByte(936, 0, wide.data(), -1, nullptr, 0, nullptr,
                                            nullptr);
    if (narrow_length <= 0) {
        return name;
    }
    std::vector<char> narrow((size_t)narrow_length);
    WideCharToMultiByte(936, 0, wide.data(), -1, narrow.data(), narrow_length, nullptr,
                        nullptr);
    return std::string(narrow.data());
#else
    iconv_t converter = iconv_open("GB18030", "UTF-8");
    if (converter == (iconv_t)-1) {
        return name;
    }
    std::vector<char> input(name.begin(), name.end());
    input.push_back('\0');
    size_t input_left = name.size();
    std::vector<char> output(input_left * 4 + 16);
    char* input_pointer = input.data();
    char* output_pointer = output.data();
    size_t output_left = output.size();
    size_t result = iconv(converter, &input_pointer, &input_left, &output_pointer,
                          &output_left);
    iconv_close(converter);
    if (result == (size_t)-1) {
        return name;
    }
    return std::string(output.data(), output.size() - output_left);
#endif
}

/** @brief Validate strict UTF-8 byte sequences (used for name auto-detection). */
static bool powerwriter_is_valid_utf8(const std::string& text)
{
    size_t index = 0;
    while (index < text.size()) {
        unsigned char lead = (unsigned char)text[index];
        if (lead < 0x80U) {
            ++index;
            continue;
        }
        size_t extra = 0;
        unsigned code = 0;
        if ((lead & 0xE0U) == 0xC0U) {
            if (lead < 0xC2U) return false;
            extra = 1;
            code = lead & 0x1FU;
        } else if ((lead & 0xF0U) == 0xE0U) {
            extra = 2;
            code = lead & 0x0FU;
        } else if ((lead & 0xF8U) == 0xF0U) {
            if (lead > 0xF4U) return false;
            extra = 3;
            code = lead & 0x07U;
        } else {
            return false;
        }
        if (index + extra >= text.size()) return false;
        for (size_t offset = 1; offset <= extra; ++offset) {
            unsigned char next = (unsigned char)text[index + offset];
            if ((next & 0xC0U) != 0x80U) return false;
            code = (code << 6) | (next & 0x3FU);
        }
        if ((extra == 2 && code < 0x800U) ||
            (extra == 3 && (code < 0x10000U || code > 0x10FFFFU)) ||
            (code >= 0xD800U && code <= 0xDFFFU)) {
            return false;
        }
        index += extra + 1;
    }
    return true;
}

/** @brief Decode project/firmware name bytes to UTF-8 (UTF-8 first, GB18030 fallback). */
static std::string powerwriter_decode_project_name(const char* raw)
{
    if (!raw || *raw == '\0') {
        return std::string();
    }
    std::string text(raw);
    if (powerwriter_is_valid_utf8(text)) {
        return text;
    }
#if defined(_WIN32)
    int wide_length = MultiByteToWideChar(936, 0, raw, -1, nullptr, 0);
    if (wide_length <= 0) {
        return text;
    }
    std::vector<wchar_t> wide((size_t)wide_length);
    MultiByteToWideChar(936, 0, raw, -1, wide.data(), wide_length);
    int utf8_length = WideCharToMultiByte(CP_UTF8, 0, wide.data(), -1, nullptr, 0,
                                          nullptr, nullptr);
    if (utf8_length <= 0) {
        return text;
    }
    std::vector<char> utf8((size_t)utf8_length);
    WideCharToMultiByte(CP_UTF8, 0, wide.data(), -1, utf8.data(), utf8_length,
                        nullptr, nullptr);
    return std::string(utf8.data());
#else
    iconv_t converter = iconv_open("UTF-8", "GB18030");
    if (converter == (iconv_t)-1) {
        return text;
    }
    std::vector<char> input(text.begin(), text.end());
    size_t input_left = text.size();
    char* input_pointer = input.data();
    std::vector<char> output(input_left * 4 + 16);
    char* output_pointer = output.data();
    size_t output_left = output.size();
    size_t result = iconv(converter, &input_pointer, &input_left, &output_pointer,
                          &output_left);
    iconv_close(converter);
    if (result == (size_t)-1) {
        return text;
    }
    return std::string(output.data(), output.size() - output_left);
#endif
}

static bool powerwriter_value_bool(const CliOptions& options, const std::string& key,
                                   bool fallback)
{
    auto found = options.values.find(key);
    if (found == options.values.end()) {
        return fallback;
    }
    std::string value = found->second;
    std::transform(value.begin(), value.end(), value.begin(),
                   [](unsigned char ch) { return (char)tolower(ch); });
    return value == "1" || value == "on" || value == "true" || value == "yes";
}

static std::string powerwriter_value(const CliOptions& options, const std::string& key,
                                     const std::string& fallback = std::string())
{
    auto found = options.values.find(key);
    return found == options.values.end() ? fallback : found->second;
}

static bool powerwriter_value_int(const CliOptions& options, const std::string& key,
                                  uint32_t& value)
{
    auto found = options.values.find(key);
    if (found == options.values.end()) {
        return false;
    }
    return powerwriter_parse_integer(found->second, value);
}

/** @brief Parse a signed 64-bit value with Python int(text, 0) syntax. */
static bool powerwriter_parse_int64(const std::string& text, int64_t& value)
{
    if (text.empty()) {
        return false;
    }
    errno = 0;
    char* end = nullptr;
    long long parsed = strtoll(text.c_str(), &end, 0);
    if (end == text.c_str() || (end && *end != '\0') || errno == ERANGE) {
        return false;
    }
    value = (int64_t)parsed;
    return true;
}

static bool powerwriter_value_int64(const CliOptions& options, const std::string& key,
                                    int64_t& value)
{
    auto found = options.values.find(key);
    if (found == options.values.end()) {
        return false;
    }
    return powerwriter_parse_int64(found->second, value);
}

static std::string powerwriter_basename(const std::string& path)
{
    size_t slash = path.find_last_of("/\\");
    return slash == std::string::npos ? path : path.substr(slash + 1);
}

static void powerwriter_progress_line(const char* label, uint32_t processed, uint32_t total,
                                      int advanced_percent)
{
    if (total == 0) {
        return;
    }
    int percent = (int)((uint64_t)processed * 100 / total);
    if (percent <= advanced_percent || (percent % 5 != 0 && percent != 100)) {
        return;
    }
    fprintf(stderr, "\r%s: %3d%% (%u/%u)", label, percent, processed, total);
    fflush(stderr);
    if (percent >= 100) {
        fprintf(stderr, "\n");
    }
}

static bool powerwriter_parse_reset_type(const std::string& text, int& value)
{
    static const struct {
        const char* name;
        int value;
    } names[] = {
        {"hw-keep-low", 0}, {"hw-none-reset", 1}, {"hw-reset", 2},
        {"hw-core-reset", 3}, {"core-reset", 4}, {"vector-reset", 5},
        {"por-only", 6}, {"por-and-release", 7},
    };
    for (const auto& entry : names) {
        if (text == entry.name) {
            value = entry.value;
            return true;
        }
    }
    uint32_t parsed = 0;
    if (powerwriter_parse_integer(text, parsed) && parsed <= 7) {
        value = (int)parsed;
        return true;
    }
    return false;
}

// ---------------------------------------------------------------------------
// Commands
// ---------------------------------------------------------------------------
/** @brief Format the [Info] writer information line. */
static std::string powerwriter_writer_info_line(const S_ATCmdRspWriterInfo& info)
{
    return "Writer info: Model: " +
           powerwriter_fixed_string(info.m_oem, sizeof(info.m_oem)) +
           " | SN: " + powerwriter_fixed_string(info.m_sn, sizeof(info.m_sn)) +
           " | Hardware: " +
           powerwriter_fixed_string(info.m_hardwareVersion,
                                    sizeof(info.m_hardwareVersion)) +
           " | Bootloader: " +
           powerwriter_fixed_string(info.m_bootloaderVersion,
                                    sizeof(info.m_bootloaderVersion)) +
           " | Interface firmware: " +
           powerwriter_fixed_string(info.m_interfaceVersion,
                                    sizeof(info.m_interfaceVersion));
}

/** @brief Read and print writer information. */
static int command_info(const CliOptions& options, PowerWriterDevice& device)
{
    S_ATCmdRspWriterInfo info{};
    if (!powerwriter_at_get_writer_info(&device.channel, &info)) {
        return powerwriter_fail(device, "read writer info");
    }
    std::string model = powerwriter_fixed_string(info.m_oem, sizeof(info.m_oem));
    std::string sn = powerwriter_fixed_string(info.m_sn, sizeof(info.m_sn));
    std::string hardware = powerwriter_fixed_string(info.m_hardwareVersion,
                                                    sizeof(info.m_hardwareVersion));
    std::string bootloader = powerwriter_fixed_string(info.m_bootloaderVersion,
                                                      sizeof(info.m_bootloaderVersion));
    std::string interface = powerwriter_fixed_string(info.m_interfaceVersion,
                                                     sizeof(info.m_interfaceVersion));
    powerwriter_log(options, "info", powerwriter_writer_info_line(info));
    printf("Model       : %s\n", model.empty() ? "-" : model.c_str());
    printf("SN          : %s\n", sn.empty() ? "-" : sn.c_str());
    printf("Hardware    : %s\n", hardware.empty() ? "-" : hardware.c_str());
    printf("Bootloader  : %s\n", bootloader.empty() ? "-" : bootloader.c_str());
    printf("Interface FW: %s\n", interface.empty() ? "-" : interface.c_str());
    if (powerwriter_value_bool(options, "config", false)) {
        S_ATCmdRspWriterCfg config{};
        if (!powerwriter_at_get_writer_config(&device.channel, &config)) {
            return powerwriter_fail(device, "read writer info");
        }
        powerwriter_log(options, "info", "Read writer configuration");
        printf("\n%s", powerwriter_describe_config(config).c_str());
    }
    return 0;
}

/** @brief Read and print writer configuration. */
static int command_config_get(const CliOptions& options, PowerWriterDevice& device)
{
    S_ATCmdRspWriterCfg config{};
    if (!powerwriter_at_get_writer_config(&device.channel, &config)) {
        return powerwriter_fail(device, "read writer configuration");
    }
    powerwriter_log(options, "info", "Read writer configuration");
    printf("%s", powerwriter_describe_config(config).c_str());
    return 0;
}

static bool powerwriter_parse_bool_text(const std::string& text, int& value)
{
    std::string lowered = text;
    std::transform(lowered.begin(), lowered.end(), lowered.begin(),
                   [](unsigned char ch) { return (char)tolower(ch); });
    if (lowered == "on" || lowered == "1") {
        value = 1;
        return true;
    }
    if (lowered == "off" || lowered == "0") {
        value = 0;
        return true;
    }
    return false;
}

/** @brief Modify writer configuration from command-line options. */
static int command_config_set(const CliOptions& options, PowerWriterDevice& device)
{
    struct ChoiceRule {
        const char* option;
        std::initializer_list<const char*> choices;
    };
    static const ChoiceRule string_rules[] = {
        {"--erase-type", {"chip", "none", "sector"}},
        {"--vext", {"1.8", "3.3", "5.0", "external"}},
        {"--clock", {"1", "10", "2", "20", "5"}},
        {"--buzzer", {"0", "1", "off", "on"}},
        {"--auto", {"0", "1", "off", "on"}},
        {"--disable-power-ap", {"0", "1", "off", "on"}},
        {"--run-ap", {"0", "1", "off", "on"}},
    };
    for (const auto& rule : string_rules) {
        std::string key = rule.option + 2;
        auto found = options.values.find(key);
        if (found != options.values.end() &&
            !powerwriter_is_choice(found->second, rule.choices)) {
            return powerwriter_argument_error(
                "config-set",
                powerwriter_invalid_choice(rule.option, found->second, rule.choices));
        }
    }
    if (options.values.count("ob-update")) {
        const std::string& value = options.values.at("ob-update");
        if (!powerwriter_is_choice(value, {"0", "1", "2", "3"})) {
            return powerwriter_argument_error(
                "config-set", powerwriter_invalid_choice_int("--ob-update", value, 0, 3));
        }
    }
    if (options.values.count("reset-pin")) {
        const std::string& value = options.values.at("reset-pin");
        if (!powerwriter_is_choice(value, {"0", "1", "2", "3", "4", "5", "6", "7"})) {
            return powerwriter_argument_error(
                "config-set", powerwriter_invalid_choice_int("--reset-pin", value, 0, 7));
        }
    }

    S_ATCmdRspWriterCfg config{};
    if (!powerwriter_at_get_writer_config(&device.channel, &config)) {
        return powerwriter_fail(device, "read writer configuration");
    }
    auto apply_int = [&](const std::string& key, uint8_t& field) {
        uint32_t value = 0;
        if (powerwriter_value_int(options, key, value)) {
            field = (uint8_t)value;
        }
    };
    auto apply_u16 = [&](const std::string& key, uint16_t& field) {
        uint32_t value = 0;
        if (powerwriter_value_int(options, key, value)) {
            field = (uint16_t)value;
        }
    };
    auto apply_bool = [&](const std::string& key, uint8_t& field) {
        auto found = options.values.find(key);
        if (found == options.values.end()) {
            return;
        }
        int value = 0;
        if (powerwriter_parse_bool_text(found->second, value)) {
            field = (uint8_t)value;
        }
    };

    auto erase = options.values.find("erase-type");
    if (erase != options.values.end()) {
        if (erase->second == "none") config.m_baseCfg.m_eraseType = 0;
        else if (erase->second == "chip") config.m_baseCfg.m_eraseType = 1;
        else if (erase->second == "sector") config.m_baseCfg.m_eraseType = 2;
    }
    auto vext = options.values.find("vext");
    if (vext != options.values.end()) {
        if (vext->second == "1.8") config.m_baseCfg.m_outputVEXTType = 0;
        else if (vext->second == "3.3") config.m_baseCfg.m_outputVEXTType = 1;
        else if (vext->second == "5.0") config.m_baseCfg.m_outputVEXTType = 2;
        else if (vext->second == "external") config.m_baseCfg.m_outputVEXTType = 3;
    }
    auto clock = options.values.find("clock");
    if (clock != options.values.end()) {
        if (clock->second == "20") config.m_baseCfg.m_clockType = 0;
        else if (clock->second == "10") config.m_baseCfg.m_clockType = 1;
        else if (clock->second == "5") config.m_baseCfg.m_clockType = 2;
        else if (clock->second == "2") config.m_baseCfg.m_clockType = 3;
        else if (clock->second == "1") config.m_baseCfg.m_clockType = 4;
    }
    apply_bool("buzzer", config.m_baseCfg.m_buzzerEnable);
    apply_int("ob-update", config.m_baseCfg.m_obUpdateType);
    apply_bool("auto", config.m_offlineCfg.m_targetAutoEnable);
    apply_u16("in-debounce", config.m_offlineCfg.m_targetAutoInDebounce);
    apply_u16("out-debounce", config.m_offlineCfg.m_targetAutoOutDebounce);
    apply_bool("disable-power-ap", config.m_outputCtrlCfg.m_disablePowerAP);
    apply_bool("run-ap", config.m_outputCtrlCfg.m_runAP);
    apply_u16("power-on-debounce", config.m_outputCtrlCfg.m_powerOnDebounce);
    apply_u16("power-off-debounce", config.m_outputCtrlCfg.m_powerOffDebounce);
    apply_int("reset-pin", config.m_outputCtrlCfg.m_resetType);

    if (!powerwriter_at_set_writer_config(&device.channel, &config)) {
        return powerwriter_fail(device, "write writer configuration");
    }
    printf("Configuration updated:\n%s", powerwriter_describe_config(config).c_str());
    return 0;
}

/** @brief Change the AT baud rate. */
static int command_set_baud(const CliOptions& options, PowerWriterDevice& device)
{
    uint32_t baudrate = 0;
    if (options.positional.empty() ||
        !powerwriter_parse_integer(options.positional[0], baudrate)) {
        return powerwriter_argument_error(
            "set-baud", "the following arguments are required: baudrate");
    }
    if (!powerwriter_at_set_baudrate(&device.channel, (int)baudrate)) {
        return powerwriter_fail(device, "set AT baud rate");
    }
    if (device.transport) {
        device.transport->set_baudrate((int)baudrate);
    }
    powerwriter_log(options, "info",
                    "AT baud rate switched to " + std::to_string(baudrate));
    printf("AT baud rate set to %u (the device replies at the old baud rate first; "
           "the host serial port has switched over)\n",
           baudrate);
    return 0;
}

/** @brief Send the target connect command. */
static int command_connect(const CliOptions& options, PowerWriterDevice& device)
{
    if (!powerwriter_at_target_connect(&device.channel)) {
        return powerwriter_fail(device, "connect target chip");
    }
    powerwriter_log(options, "info", "Sent target chip connect command");
    printf("Target chip connect command sent\n");
    printf("To check the connection status, run: status\n");
    return 0;
}

/** @brief Poll and print target connection status. */
static int command_status(const CliOptions&, PowerWriterDevice& device)
{
    auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
    while (std::chrono::steady_clock::now() < deadline) {
        if (powerwriter_at_target_status(&device.channel)) {
            printf("Target chip connected\n");
            return 0;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    printf("Target chip not connected (error: %s)\n", device.last_error_text().c_str());
    return 1;
}

/** @brief Read and print the target chip ID. */
static int command_id(const CliOptions& options, PowerWriterDevice& device)
{
    S_ATCmdRspTargetChipID chip{};
    if (!powerwriter_at_target_id(&device.channel, &chip)) {
        return powerwriter_fail(device, "read target chip ID");
    }
    size_t size = chip.m_CIDSize;
    if (size > sizeof(chip.m_CIDData)) {
        size = sizeof(chip.m_CIDData);
    }
    std::string hex;
    std::string value_hex;
    for (size_t index = 0; index < size; ++index) {
        char byte[8];
        snprintf(byte, sizeof(byte), "%02X", chip.m_CIDData[index]);
        if (!hex.empty()) {
            hex += ' ';
        }
        hex += byte;
        value_hex += byte;
    }
    powerwriter_log(options, "info", "Target chip ID: " + hex);
    size_t first_digit = value_hex.find_first_not_of('0');
    value_hex = first_digit == std::string::npos ? std::string("0")
                                                 : value_hex.substr(first_digit);
    printf("Target chip ID: %s\n", hex.c_str());
    printf("Value       : 0x%s\n", value_hex.c_str());
    return 0;
}

/** @brief Read target memory in 256-byte chunks. */
static int command_read(const CliOptions& options, PowerWriterDevice& device)
{
    if (options.positional.size() < 2) {
        std::string missing = options.positional.empty() ? "address, size" : "size";
        return powerwriter_argument_error(
            "read", "the following arguments are required: " + missing);
    }
    uint32_t address = 0;
    int64_t requested = 0;
    powerwriter_parse_integer(options.positional[0], address);
    powerwriter_parse_int64(options.positional[1], requested);
    if (requested <= 0) {
        fprintf(stderr, "Read length must be greater than 0\n");
        return 1;
    }
    if (requested > (int64_t)UINT32_MAX) {
        fprintf(stderr, "Read length is too large: %s\n",
                options.positional[1].c_str());
        return 1;
    }
    uint32_t size = (uint32_t)requested;
    std::vector<uint8_t> data;
    data.reserve(size);
    int advanced = -1;
    bool progress = size > kPackageSize && POWERWRITER_ISATTY(POWERWRITER_FILENO(stderr));
    uint32_t offset = 0;
    while (offset < size) {
        uint32_t chunk = std::min<uint32_t>(kPackageSize, size - offset);
        S_ATCmdRspTargetMemory* block = nullptr;
        if (!powerwriter_at_target_read(&device.channel, address + offset, chunk, &block) ||
            !block) {
            return powerwriter_fail(device, "read target memory");
        }
        uint32_t received = std::min<uint32_t>(block->m_size, kPackageSize);
        data.insert(data.end(), block->m_buffer, block->m_buffer + received);
        offset += received;
        if (received == 0) {
            break;
        }
        if (progress) {
            powerwriter_progress_line("Read", offset, size, advanced);
            advanced = (int)((uint64_t)offset * 100 / size);
        }
    }
    std::string output = powerwriter_value(options, "output");
    if (!output.empty()) {
        if (!powerwriter_write_file(output, data.data(), data.size())) {
            fprintf(stderr, "Cannot write %s\n", output.c_str());
            return 1;
        }
        printf("Saved %d bytes to %s\n", (int)data.size(), output.c_str());
    } else {
        printf("%s\n", powerwriter_hexdump(data.data(), data.size(), address).c_str());
    }
    return 0;
}

/** @brief Write a file to target memory with optional verification. */
static int command_write(const CliOptions& options, PowerWriterDevice& device)
{
    if (options.positional.size() < 2) {
        std::string missing = options.positional.empty() ? "address, file" : "file";
        return powerwriter_argument_error(
            "write", "the following arguments are required: " + missing);
    }
    uint32_t address = 0;
    if (!powerwriter_parse_integer(options.positional[0], address)) {
        fprintf(stderr, "Invalid address\n");
        return 1;
    }
    std::vector<uint8_t> data;
    if (!powerwriter_read_file(options.positional[1], data)) {
        fprintf(stderr, "File not found: %s\n", options.positional[1].c_str());
        return 1;
    }
    if (data.empty()) {
        fprintf(stderr, "File is empty: %s\n", options.positional[1].c_str());
        return 1;
    }
    bool prepare = !powerwriter_value_bool(options, "no-prepare", false);
    if (prepare && !powerwriter_at_target_write_prepare(&device.channel, (uint32_t)data.size())) {
        return powerwriter_fail(device, "prepare to write target memory");
    }
    size_t offset = 0;
    int advanced = -1;
    while (offset < data.size()) {
        size_t chunk = std::min<size_t>(kPackageSize, data.size() - offset);
        if (!powerwriter_at_target_write(&device.channel, address + (uint32_t)offset,
                                         data.data() + offset, chunk)) {
            return powerwriter_fail(device, "write target memory");
        }
        offset += chunk;
        powerwriter_progress_line("Write", (uint32_t)offset, (uint32_t)data.size(), advanced);
        advanced = (int)((uint64_t)offset * 100 / data.size());
    }
    {
        char log_text[96];
        snprintf(log_text, sizeof(log_text), "Write complete: 0x%08X, %d bytes",
                 (unsigned int)address, (int)data.size());
        powerwriter_log(options, "info", log_text);
    }
    printf("Write complete: %d bytes @ 0x%08X\n", (int)data.size(), address);
    if (powerwriter_value_bool(options, "verify", false)) {
        fprintf(stderr, "Verifying...\n");
        std::vector<uint8_t> readback;
        size_t read_offset = 0;
        while (read_offset < data.size()) {
            uint32_t chunk = (uint32_t)std::min<size_t>(kPackageSize, data.size() - read_offset);
            S_ATCmdRspTargetMemory* block = nullptr;
            if (!powerwriter_at_target_read(&device.channel, address + (uint32_t)read_offset,
                                            chunk, &block) ||
                !block) {
                return powerwriter_fail(device, "read target memory");
            }
            readback.insert(readback.end(), block->m_buffer, block->m_buffer + chunk);
            read_offset += chunk;
        }
        for (size_t index = 0; index < data.size(); ++index) {
            if (index >= readback.size() || readback[index] != data[index]) {
                fprintf(stderr,
                        "Verification failed: offset 0x%X expected 0x%02X got 0x%02X\n",
                        (unsigned)index, data[index],
                        index < readback.size() ? readback[index] : 0);
                return 1;
            }
        }
        printf("Verification passed\n");
    }
    return 0;
}

/** @brief Send the write prepare command. */
static int command_write_prepare(const CliOptions& options, PowerWriterDevice& device)
{
    if (options.positional.empty()) {
        return powerwriter_argument_error(
            "write-prepare", "the following arguments are required: total");
    }
    uint32_t total = 0;
    if (!powerwriter_parse_integer(options.positional[0], total)) {
        return powerwriter_argument_error(
            "write-prepare",
            "argument total: invalid parse_int value: '" + options.positional[0] + "'");
    }
    if (!powerwriter_at_target_write_prepare(&device.channel, total)) {
        return powerwriter_fail(device, "prepare to write target memory");
    }
    printf("Write prepare command sent: total length %u bytes\n", total);
    return 0;
}

/** @brief Erase the whole target chip. */
static int command_erase(const CliOptions& options, PowerWriterDevice& device)
{
    uint32_t timeout = 10000;
    powerwriter_value_int(options, "timeout", timeout);
    if (!powerwriter_at_target_erase(&device.channel, (int)timeout)) {
        return powerwriter_fail(device, "erase target chip");
    }
    powerwriter_log(options, "info", "Target chip erase complete");
    printf("Full-chip erase complete\n");
    return 0;
}

/** @brief Erase target sectors. */
static int command_erase_sector(const CliOptions& options, PowerWriterDevice& device)
{
    if (options.positional.size() < 2) {
        std::string missing = options.positional.empty() ? "address, size" : "size";
        return powerwriter_argument_error(
            "erase-sector", "the following arguments are required: " + missing);
    }
    uint32_t address = 0;
    uint32_t size = 0;
    powerwriter_parse_integer(options.positional[0], address);
    powerwriter_parse_integer(options.positional[1], size);
    uint32_t timeout = 10000;
    powerwriter_value_int(options, "timeout", timeout);
    if (!powerwriter_at_target_erase_sector(&device.channel, address, size, (int)timeout)) {
        return powerwriter_fail(device, "erase target sector");
    }
    {
        char log_text[96];
        snprintf(log_text, sizeof(log_text),
                 "Target sector erase complete: 0x%08X+0x%X", (unsigned int)address,
                 (unsigned int)size);
        powerwriter_log(options, "info", log_text);
    }
    printf("Sector erase complete\n");
    return 0;
}

/** @brief Read and print the target OptionByte. */
static int command_ob_read(const CliOptions& options, PowerWriterDevice& device)
{
    S_ATCmdRspTargetOptionByte* option_byte = nullptr;
    if (!powerwriter_at_target_read_ob(&device.channel, &option_byte) || !option_byte) {
        return powerwriter_fail(device, "read target OptionByte");
    }
    uint32_t size = option_byte->m_OBsize;
    if (size > sizeof(option_byte->m_OBData)) {
        size = sizeof(option_byte->m_OBData);
    }
    powerwriter_log(options, "info",
                    "Read target OptionByte (" + std::to_string(size) + " bytes)");
    std::string output = powerwriter_value(options, "output");
    if (!output.empty()) {
        if (!powerwriter_write_file(output, option_byte->m_OBData, size)) {
            fprintf(stderr, "Cannot write %s\n", output.c_str());
            return 1;
        }
        printf("Saved %u bytes to %s\n", size, output.c_str());
    } else {
        printf("OptionByte (%u bytes):\n", size);
        printf("%s\n", powerwriter_hexdump(option_byte->m_OBData, size).c_str());
    }
    return 0;
}

/** @brief Write the vendor default OptionByte. */
static int command_ob_write_vendor(const CliOptions& options, PowerWriterDevice& device)
{
    uint32_t timeout = 5000;
    powerwriter_value_int(options, "timeout", timeout);
    if (!powerwriter_at_target_write_vendor_ob(&device.channel, (int)timeout)) {
        return powerwriter_fail(device, "write vendor default OptionByte");
    }
    powerwriter_log(options, "info", "Wrote vendor default OptionByte");
    printf("Vendor default OptionByte written\n");
    return 0;
}

/** @brief Write the user OptionByte. */
static int command_ob_write_user(const CliOptions& options, PowerWriterDevice& device)
{
    uint32_t timeout = 5000;
    powerwriter_value_int(options, "timeout", timeout);
    if (!powerwriter_at_target_write_user_ob(&device.channel, (int)timeout)) {
        return powerwriter_fail(device, "write user OptionByte");
    }
    powerwriter_log(options, "info", "Wrote user OptionByte");
    printf("User OptionByte written\n");
    return 0;
}

/** @brief Reset the target chip. */
static int command_reset(const CliOptions& options, PowerWriterDevice& device)
{
    std::string text = powerwriter_value(options, "type", "hw-core-reset");
    int reset_type = 3;
    if (!powerwriter_parse_reset_type(text, reset_type)) {
        fprintf(stderr, "Invalid reset type: %s\n", text.c_str());
        return 1;
    }
    if (!powerwriter_at_target_reset(&device.channel, (E_resetType)reset_type)) {
        return powerwriter_fail(device, "reset target chip");
    }
    powerwriter_log(options, "info",
                    "Sent target reset command (type=" + std::to_string(reset_type) + ")");
    printf("Reset command sent (type=%d)\n", reset_type);
    return 0;
}

/** @brief Print offline project information. */
static int command_project_info(const CliOptions& options, PowerWriterDevice& device)
{
    S_ATCmdRspProjectInfoObject* info = nullptr;
    if (!powerwriter_at_project_info(&device.channel, &info) || !info) {
        return powerwriter_fail(device, "read offline project info");
    }
    char log_text[96];
    snprintf(log_text, sizeof(log_text), "Offline project: %s, %u bytes, CRC32=0x%08X",
             info->m_activate ? "active" : "inactive", info->m_projectSize,
             info->m_projectCrc32);
    powerwriter_log(options, "info", log_text);
    printf("Project status: %s\n", info->m_activate ? "valid" : "invalid");
    printf("Project size: %u bytes\n", info->m_projectSize);
    printf("CRC32   : 0x%08X\n", info->m_projectCrc32);
    if (info->m_projectName == nullptr) {
        return 0;
    }
    std::string project_name = powerwriter_decode_project_name(info->m_projectName);
    printf("Project name: %s\n", project_name.empty() ? "-" : project_name.c_str());
    printf("Project readback: %s\n",
           info->m_disableReadable ? "enabled (password excluded)" : "disabled");
    printf("Option byte checksum: 0x%08X\n", info->m_option_byte_checksum);
    printf("Firmware count: %u\n", info->m_firmwares_count);
    printf("Total checksum: 0x%016llX\n",
           (unsigned long long)info->m_totalchecksum);
    for (uint32_t index = 0; index < info->m_firmwares_count; ++index) {
        if (!info->m_firmwares_info) {
            break;
        }
        const S_ATCmdRspProjectFirmwareInfo* firmware =
            &info->m_firmwares_info[index];
        std::string firmware_name = powerwriter_decode_project_name(
            firmware->m_firmwareName ? firmware->m_firmwareName : "");
        printf("Firmware[%u]: %s | addr=0x%08X | size=%u | CRC32=0x%08X | "
               "checksum=0x%016llX\n",
               index, firmware_name.empty() ? "-" : firmware_name.c_str(),
               firmware->flashAddr, firmware->flashSize,
               firmware->m_origin_data_crc32,
               (unsigned long long)firmware->m_origin_data_checksum);
    }
    return 0;
}

static int g_powerwriter_project_percent = -1;

static void powerwriter_project_progress(S_ATCmdStatusProgress* progress)
{
    if (progress) {
        powerwriter_progress_line("Loading project", progress->m_processed,
                                  progress->m_total,
                                  g_powerwriter_project_percent);
        if (progress->m_total > 0) {
            g_powerwriter_project_percent =
                (int)((uint64_t)progress->m_processed * 100 / progress->m_total);
        }
    }
}

/** @brief Load an offline project into the writer. */
static int command_project_load(const CliOptions& options, PowerWriterDevice& device)
{
    if (options.positional.empty()) {
        return powerwriter_argument_error(
            "project-load", "the following arguments are required: file");
    }
    std::vector<uint8_t> data;
    if (!powerwriter_read_file(options.positional[0], data)) {
        fprintf(stderr, "File not found: %s\n", options.positional[0].c_str());
        return 1;
    }
    if (data.empty()) {
        fprintf(stderr, "[Error] %s\n",
                (powerwriter_format_error(ATErrorSize) + " (Project file is empty)").c_str());
        return 1;
    }
    std::string name = powerwriter_value(options, "name");
    if (name.empty()) {
        name = powerwriter_basename(options.positional[0]);
    }
    std::string password = powerwriter_value(options, "password");
    std::string name_encoding = powerwriter_value(options, "name-encoding", "auto");
    // The reference implementation reads writer info only when the encoding is auto.
    std::string encoding = name_encoding;
    if (encoding == "auto") {
        S_ATCmdRspWriterInfo writer{};
        if (powerwriter_at_get_writer_info(&device.channel, &writer)) {
            powerwriter_log(options, "info", powerwriter_writer_info_line(writer));
        }
        std::string oem = powerwriter_fixed_string(writer.m_oem, sizeof(writer.m_oem));
        std::transform(oem.begin(), oem.end(), oem.begin(),
                       [](unsigned char ch) { return (char)toupper(ch); });
        encoding = oem.rfind("PWX1", 0) == 0 ? "utf-8" : "gbk";
    }
    std::string encoded_name = powerwriter_encode_project_name(name, encoding);
    g_powerwriter_project_percent = -1;
    if (!powerwriter_at_project_load(&device.channel, encoded_name.c_str(),
                                     password.c_str(), data.data(), data.size(),
                                     powerwriter_project_progress)) {
        return powerwriter_fail(device, "load offline project");
    }
    {
        char log_text[256];
        snprintf(log_text, sizeof(log_text), "Offline project loaded: %s (%d bytes)",
                 name.c_str(), (int)data.size());
        powerwriter_log(options, "info", log_text);
    }
    printf("Project loaded: %s\n", name.c_str());
    return 0;
}

/** @brief Disable the offline project. */
static int command_project_disable(const CliOptions& options, PowerWriterDevice& device)
{
    if (!powerwriter_at_project_disable(&device.channel)) {
        return powerwriter_fail(device, "disable offline project");
    }
    powerwriter_log(options, "info", "Offline project disabled");
    printf("Offline project disabled\n");
    return 0;
}

/** @brief Start offline programming. */
static int command_offline_start(const CliOptions& options, PowerWriterDevice& device)
{
    if (!powerwriter_at_offline_start(&device.channel)) {
        return powerwriter_fail(device, "start offline write");
    }
    powerwriter_log(options, "info", "Offline write started");
    printf("Offline programming started\n");
    printf("To check progress, run: offline-status\n");
    return 0;
}

/** @brief Start offline programming with barcode data. */
static int command_offline_start_with_barcode(const CliOptions& options,
                                              PowerWriterDevice& device)
{
    std::string code = powerwriter_value(options, "code");
    int64_t address_value = 0;
    if (!powerwriter_parse_int64(powerwriter_value(options, "address"), address_value) ||
        address_value < 0 || address_value > 0xFFFFFFFFLL) {
        fprintf(stderr, "[Error] %s\n",
                (powerwriter_format_error(ATErrorSize) +
                 " (write_address must be 0..0xFFFFFFFF)").c_str());
        return 1;
    }
    uint32_t address = (uint32_t)address_value;
    uint32_t value_type = 0;
    powerwriter_value_int(options, "type", value_type);
    uint32_t program_type = 1;
    powerwriter_value_int(options, "program", program_type);
    bool align = powerwriter_value_bool(options, "align", false);
    int64_t align_value = 4;
    if (options.values.count("align-to")) {
        powerwriter_value_int64(options, "align-to", align_value);
    }
    int64_t padding_value = 0xFF;
    if (options.values.count("padding")) {
        powerwriter_value_int64(options, "padding", padding_value);
    }

    if (align_value < 0 || align_value > 0xFFFF) {
        fprintf(stderr, "[Error] %s\n",
                (powerwriter_format_error(ATErrorSize) +
                 " (align_to_bytes must be 0..65535)").c_str());
        return 1;
    }
    if (padding_value < 0 || padding_value > 0xFF) {
        fprintf(stderr, "[Error] %s\n",
                (powerwriter_format_error(ATErrorSize) +
                 " (align_padding_value must be 0..255)").c_str());
        return 1;
    }
    uint32_t align_to = (uint32_t)align_value;
    uint32_t padding = (uint32_t)padding_value;
    if (!powerwriter_at_offline_start_with_barcode(
            &device.channel, code.c_str(), (E_BarcodeValueType)value_type,
            (E_BarcodeProgramType)program_type, address, align, (uint16_t)align_to,
            (uint8_t)padding)) {
        return powerwriter_fail(device, "start offline write with barcode");
    }
    powerwriter_log(options, "info", "Offline write started with barcode: " + code);
    printf("Offline programming started with barcode\n");
    printf("To check progress, run: offline-status\n");
    return 0;
}

/** @brief Query offline programming status once. */
static int command_offline_status(const CliOptions&, PowerWriterDevice& device)
{
    S_ATCmdStatus status{};
    if (!powerwriter_at_offline_status(&device.channel, &status)) {
        int code = device.last_error();
        const S_ATCmdFrame* frame =
            powerwriter_at_received_frame(const_cast<S_ATChannel*>(&device.channel));
        if (code != ATErrorTimeout && code != ATErrorPort && frame &&
            frame->m_payload.m_cmdType == ATCmdStatusError) {
            printf("Offline status query returned error code %d (%s) "
                   "(the device may not be programming)\n",
                   code, powerwriter_format_error(code).c_str());
            return 1;
        }
        if (code == 0) {
            code = 43;
        }
        fprintf(stderr, "[Error] %s\n",
                (powerwriter_format_error(code) +
                 " (Failed to query offline write status)").c_str());
        return 1;
    }
    if (status.m_statusType == ATStatusOk) {
        printf("Offline programming complete\n");
        return 0;
    }
    if (status.m_statusType == ATStatusError) {
        int code = device.last_error();
        printf("Offline status query returned error code %d (%s) "
               "(the device may not be programming)\n",
               code, powerwriter_format_error(code).c_str());
        return 1;
    }
    if (status.m_statusType == ATStatusProgress) {
        uint32_t processed = status.param.m_progress.m_processed;
        uint32_t total = status.param.m_progress.m_total;
        if (processed > total) {
            printf("Offline programming: preparing...\n");
        } else {
            printf("Offline programming: %u/%u\n", processed, total);
        }
        return 0;
    }
    printf("Offline programming status unknown\n");
    return 0;
}

/** @brief Switch the offline project. */
static int command_project_switch(const CliOptions& options, PowerWriterDevice& device)
{
    if (options.positional.empty()) {
        return powerwriter_argument_error(
            "project-switch", "the following arguments are required: name");
    }
    std::string name = options.positional[0];
    std::string password = powerwriter_value(options, "password");
    std::string name_encoding = powerwriter_value(options, "name-encoding", "auto");
    bool reload = powerwriter_value_bool(options, "reload", false);
    // The reference implementation resolves the project-name encoding first.
    std::string encoding = name_encoding;
    if (encoding == "auto") {
        S_ATCmdRspWriterInfo writer{};
        if (powerwriter_at_get_writer_info(&device.channel, &writer)) {
            powerwriter_log(options, "info", powerwriter_writer_info_line(writer));
        }
        std::string oem = powerwriter_fixed_string(writer.m_oem, sizeof(writer.m_oem));
        std::transform(oem.begin(), oem.end(), oem.begin(),
                       [](unsigned char ch) { return (char)toupper(ch); });
        encoding = oem.rfind("PWX1", 0) == 0 ? "utf-8" : "gbk";
    }
    std::string encoded_name = powerwriter_encode_project_name(name, encoding);
    if (!powerwriter_at_project_switch(&device.channel,
                                       reload ? SWITCH_PROJECT_TYPE_RELOAD
                                              : SWITCH_PROJECT_TYPE_RESUME,
                                       encoded_name.c_str(), password.c_str())) {
        return powerwriter_fail(device, "switch offline project");
    }
    powerwriter_log(options, "info", "Switched offline project: " + name);
    printf("Switched project: %s\n", name.c_str());
    return 0;
}

/** @brief Send broadcast data. */
/** @brief Return the value of one hexadecimal digit, or -1. */
static int powerwriter_hex_digit(char ch)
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

/** @brief Parse hexadecimal broadcast text with bytes.fromhex() semantics. */
static bool powerwriter_hex_payload(const std::string& source, std::vector<uint8_t>& data,
                                    std::string& error)
{
    std::string text;
    text.reserve(source.size());
    for (char ch : source) {
        text += ch == ',' ? ' ' : ch;
    }
    std::string cleaned;
    cleaned.reserve(text.size());
    for (size_t index = 0; index < text.size();) {
        if (index + 1 < text.size() && text[index] == '0' && text[index + 1] == 'x') {
            index += 2;
            continue;
        }
        cleaned += text[index++];
    }
    data.clear();
    size_t position = 0;
    while (position < cleaned.size()) {
        while (position < cleaned.size() && isspace((unsigned char)cleaned[position])) {
            ++position;
        }
        size_t start = position;
        while (position < cleaned.size() && !isspace((unsigned char)cleaned[position])) {
            ++position;
        }
        for (size_t index = start; index < position; ++index) {
            if (powerwriter_hex_digit(cleaned[index]) < 0) {
                error = "non-hexadecimal number found in fromhex() arg at position " +
                        std::to_string(index);
                return false;
            }
        }
        if ((position - start) % 2 != 0) {
            error = "non-hexadecimal number found in fromhex() arg at position " +
                    std::to_string(position);
            return false;
        }
        for (size_t index = start; index + 1 < position; index += 2) {
            data.push_back((uint8_t)((powerwriter_hex_digit(cleaned[index]) << 4) |
                                     powerwriter_hex_digit(cleaned[index + 1])));
        }
    }
    return true;
}

static int command_broadcast(const CliOptions& options, PowerWriterDevice& device)
{
    if (options.positional.empty()) {
        return powerwriter_argument_error(
            "broadcast", "the following arguments are required: data");
    }
    std::string direction = powerwriter_value(options, "dir", "cdc2uart");
    std::vector<uint8_t> data;
    const std::string& source = options.positional[0];
    if (powerwriter_value_bool(options, "hex", false)) {
        std::string error;
        if (!powerwriter_hex_payload(source, data, error)) {
            fprintf(stderr, "Invalid hexadecimal data format: %s\n", error.c_str());
            return 1;
        }
    } else {
        data.assign(source.begin(), source.end());
    }
    if (data.empty()) {
        fprintf(stderr, "[Error] %s\n",
                (powerwriter_format_error(ATErrorSize) + " (Broadcast data is empty)").c_str());
        return 1;
    }
    int dir = direction == "uart2cdc" ? DIR_UART2CDC : DIR_CDC2UART;
    bool keep_frame = powerwriter_value_bool(options, "keep-frame", false);
    bool wait_response = powerwriter_value_bool(options, "wait-rsp", false);
    uint32_t timeout = 5000;
    powerwriter_value_int(options, "timeout", timeout);
    S_ATCmdBroadcast response{};
    uint32_t packets = 0;
    for (size_t offset = 0; offset < data.size(); offset += (size_t)kPackageSize) {
        size_t chunk = std::min<size_t>((size_t)kPackageSize, data.size() - offset);
        bool acknowledged = powerwriter_at_broadcast(
            &device.channel, data.data() + offset, chunk, (S_ATCmdBroadcastDir)dir,
            keep_frame, wait_response, wait_response ? &response : nullptr,
            wait_response ? (int)timeout : 0);
        if (!acknowledged) {
            return powerwriter_fail(device, "send broadcast");
        }
        ++packets;
    }
    {
        char log_text[96];
        snprintf(log_text, sizeof(log_text), "Broadcast sent: %d bytes (%u packets)",
                 (int)data.size(), packets);
        powerwriter_log(options, "info", log_text);
    }
    printf("Broadcast sent: %d bytes\n", (int)data.size());
    if (wait_response) {
        uint32_t size = std::min<uint32_t>(response.m_size, PW_PACKAGE_SIZE);
        printf("Response received: %u bytes\n", size);
        printf("%s\n", powerwriter_hexdump(response.m_data, size).c_str());
    }
    return 0;
}

/** @brief Run factory SRAM or Flash firmware. */
/** @brief Read one normalized I2C option as a signed 64-bit integer. */
static bool powerwriter_i2c_read_number(const CliOptions& options, const char* key,
                                        int64_t fallback, int64_t& value)
{
    auto found = options.values.find(key);
    if (found == options.values.end() || found->second.empty()) {
        value = fallback;
        return true;
    }
    return powerwriter_parse_int64(found->second, value);
}

/**
 * @brief Parse and validate the I2C options shared by write and read.
 *
 * Mirrors the Python reference validation order and messages. On success the
 * parsed fields are stored in CliOptions::i2c and the state is left
 * unprepared until the command-specific checks finish.
 *
 * @return -1 on success, or 1 after printing the error to stderr.
 */
static int powerwriter_i2c_prepare_common(CliOptions& options)
{
    int64_t slave = 0;
    int64_t access_address = 0;
    int64_t access_address_length = 1;
    int64_t clock_khz = 0;
    int64_t timeout_ms = 0;
    int64_t index = 0;
    if (!powerwriter_i2c_read_number(options, "slave", 0, slave) ||
        !powerwriter_i2c_read_number(
            options, "access-address",
            (int64_t)POWERWRITER_AT_I2C_DEFAULT_ACCESS_ADDRESS, access_address) ||
        !powerwriter_i2c_read_number(
            options, "access-address-length",
            (int64_t)POWERWRITER_AT_I2C_DEFAULT_ACCESS_ADDRESS_LENGTH,
            access_address_length) ||
        !powerwriter_i2c_read_number(
            options, "clock",
            (int64_t)POWERWRITER_AT_I2C_DEFAULT_CLOCK_KHZ, clock_khz) ||
        !powerwriter_i2c_read_number(
            options, "timeout",
            (int64_t)POWERWRITER_AT_I2C_DEFAULT_TIMEOUT_MS, timeout_ms) ||
        !powerwriter_i2c_read_number(
            options, "index", (int64_t)POWERWRITER_AT_I2C_INDEX_DEFAULT, index)) {
        fprintf(stderr, "Invalid I2C option value\n");
        return 1;
    }
    bool ten_bit = options.values.find("ten-bit") != options.values.end();
    int64_t slave_maximum = ten_bit ? 0x3FF : 0x7F;
    if (slave < 0 || slave > slave_maximum) {
        fprintf(stderr,
                "I2C slave address must be 0x00..0x7F "
                "(or 0x000..0x3FF with --ten-bit)\n");
        return 1;
    }
    if (access_address_length < 0 ||
        access_address_length > POWERWRITER_AT_I2C_ACCESS_ADDRESS_MAX_BYTES) {
        fprintf(stderr, "I2C access address length must be 0..%d\n",
                POWERWRITER_AT_I2C_ACCESS_ADDRESS_MAX_BYTES);
        return 1;
    }
    if (access_address_length > 0) {
        uint64_t access_maximum =
            (1ULL << (8U * (unsigned int)access_address_length)) - 1ULL;
        if (access_address < 0 ||
            (uint64_t)access_address > access_maximum) {
            fprintf(stderr, "I2C access address does not fit in %d byte(s)\n",
                    (int)access_address_length);
            return 1;
        }
    }
    if (clock_khz < 0 || clock_khz > POWERWRITER_AT_I2C_CLOCK_MAX_KHZ) {
        fprintf(stderr, "I2C clock must be 0..%d kHz\n",
                POWERWRITER_AT_I2C_CLOCK_MAX_KHZ);
        return 1;
    }
    if (timeout_ms < 0 || timeout_ms > POWERWRITER_AT_I2C_TIMEOUT_MAX_MS) {
        fprintf(stderr, "I2C timeout must be 0..%d ms\n",
                POWERWRITER_AT_I2C_TIMEOUT_MAX_MS);
        return 1;
    }
    if (index < 0 || index > 0xFFFFFFFFLL) {
        fprintf(stderr, "I2C index must be 0..0xFFFFFFFF\n");
        return 1;
    }
    options.i2c.slave_address = slave;
    options.i2c.access_address = access_address;
    options.i2c.access_address_length = access_address_length;
    options.i2c.clock_khz = clock_khz;
    options.i2c.timeout_ms = timeout_ms;
    options.i2c.index = index;
    options.i2c.ten_bit = ten_bit;
    return -1;
}

/**
 * @brief Validate an i2c-write command and prepare its payload before opening.
 *
 * @return -1 on success, or 1 after printing the error to stderr.
 */
static int powerwriter_i2c_prepare_write(CliOptions& options)
{
    int result = powerwriter_i2c_prepare_common(options);
    if (result >= 0) {
        return result;
    }
    std::vector<uint8_t> input_data;
    auto data_option = options.values.find("data");
    if (data_option != options.values.end()) {
        std::string error;
        if (!powerwriter_parse_hex_bytes(data_option->second, input_data, error)) {
            fprintf(stderr, "Invalid hexadecimal data format: %s\n", error.c_str());
            return 1;
        }
    } else {
        auto file_option = options.values.find("data-file");
        if (file_option != options.values.end()) {
            const std::string& path = file_option->second;
            if (!powerwriter_is_regular_file(path)) {
                fprintf(stderr, "File not found: %s\n", path.c_str());
                return 1;
            }
            if (!powerwriter_read_file(path, input_data)) {
                fprintf(stderr, "Cannot read %s\n", path.c_str());
                return 1;
            }
        }
    }
    size_t write_length = 0;
    auto length_option = options.values.find("length");
    if (length_option != options.values.end()) {
        int64_t length = 0;
        if (!powerwriter_parse_int64(length_option->second, length) ||
            length < 0 || length > POWERWRITER_AT_I2C_PAGE_SIZE) {
            fprintf(stderr, "I2C write length must be 0..%d\n",
                    POWERWRITER_AT_I2C_PAGE_SIZE);
            return 1;
        }
        if ((uint64_t)length > input_data.size()) {
            fprintf(stderr, "I2C write length exceeds input data length\n");
            return 1;
        }
        write_length = (size_t)length;
    } else {
        if (input_data.size() > (size_t)POWERWRITER_AT_I2C_PAGE_SIZE) {
            fprintf(stderr, "I2C write data must be at most %d bytes\n",
                    POWERWRITER_AT_I2C_PAGE_SIZE);
            return 1;
        }
        write_length = input_data.size();
    }
    input_data.resize(write_length);
    options.i2c.write_data.swap(input_data);
    options.i2c.length = (int64_t)options.i2c.write_data.size();
    options.i2c.prepared = true;
    return -1;
}

/**
 * @brief Validate an i2c-read command before opening the device.
 *
 * @return -1 on success, or 1 after printing the error to stderr.
 */
static int powerwriter_i2c_prepare_read(CliOptions& options)
{
    int result = powerwriter_i2c_prepare_common(options);
    if (result >= 0) {
        return result;
    }
    int64_t length = 0;
    if (!powerwriter_i2c_read_number(options, "length", 0, length) ||
        length < 1 || length > POWERWRITER_AT_I2C_PAGE_SIZE) {
        fprintf(stderr, "I2C read length must be 1..%d\n",
                POWERWRITER_AT_I2C_PAGE_SIZE);
        return 1;
    }
    options.i2c.length = length;
    options.i2c.no_repeated_start =
        options.values.find("no-repeated-start") != options.values.end();
    options.i2c.prepared = true;
    return -1;
}

/** @brief Write bytes to an I2C slave through the pass-through extension command. */
static int command_i2c_write(const CliOptions& options, PowerWriterDevice& device)
{
    const PowerWriterI2cState& state = options.i2c;
    uint32_t flags = state.ten_bit
                         ? (uint32_t)ATI2cFlagTenBitAddress
                         : (uint32_t)ATI2cFlagNone;
    uint32_t effective_access_address = state.access_address_length > 0
                                      ? (uint32_t)state.access_address
                                      : 0u;
    const void* write_pointer = state.write_data.empty()
                                    ? nullptr
                                    : static_cast<const void*>(state.write_data.data());
    E_ATI2cStatus status = ATI2cStatusOk;
    if (!powerwriter_at_i2c_write(&device.channel, flags,
                                  (uint32_t)state.slave_address,
                                  effective_access_address,
                                  (uint32_t)state.access_address_length,
                                  write_pointer, state.write_data.size(),
                                  (uint32_t)state.clock_khz,
                                  (uint32_t)state.timeout_ms,
                                  (uint32_t)state.index, &status)) {
        return powerwriter_fail(device, "i2c write");
    }
    char log_text[192];
    snprintf(log_text, sizeof(log_text),
             "I2C write: slave=0x%X access-address=0x%X access-address-length=%d "
             "data=%d byte(s) index=0x%X",
             (unsigned int)state.slave_address, (unsigned int)effective_access_address,
             (int)state.access_address_length, (int)state.write_data.size(),
             (unsigned int)state.index);
    powerwriter_log(options, "info", log_text);
    uint32_t effective_clock =
        state.clock_khz != 0 ? (uint32_t)state.clock_khz
                             : (uint32_t)POWERWRITER_AT_I2C_DEFAULT_CLOCK_KHZ;
    uint32_t effective_timeout =
        state.timeout_ms != 0 ? (uint32_t)state.timeout_ms
                              : (uint32_t)POWERWRITER_AT_I2C_DEFAULT_TIMEOUT_MS;
    printf("I2C write complete: slave=0x%X, access-address=0x%X, access-address-length=%d, "
           "data=%d byte(s), clock=%u kHz, timeout=%u ms, index=%u\n",
           (unsigned int)state.slave_address, (unsigned int)effective_access_address,
           (int)state.access_address_length, (int)state.write_data.size(),
           (unsigned int)effective_clock, (unsigned int)effective_timeout,
           (unsigned int)state.index);
    return 0;
}

/** @brief Read bytes from an I2C slave through the pass-through extension command. */
static int command_i2c_read(const CliOptions& options, PowerWriterDevice& device)
{
    const PowerWriterI2cState& state = options.i2c;
    uint32_t flags = 0u;
    if (state.ten_bit) {
        flags |= (uint32_t)ATI2cFlagTenBitAddress;
    }
    if (!state.no_repeated_start) {
        flags |= (uint32_t)ATI2cFlagRepeatedStart;
    }
    uint32_t effective_access_address = state.access_address_length > 0
                                      ? (uint32_t)state.access_address
                                      : 0u;
    uint32_t requested_length = (uint32_t)state.length;
    std::vector<uint8_t> read_buffer((size_t)requested_length, 0);
    size_t read_length = 0;
    E_ATI2cStatus status = ATI2cStatusOk;
    if (!powerwriter_at_i2c_read(&device.channel, flags,
                                 (uint32_t)state.slave_address,
                                 effective_access_address,
                                 (uint32_t)state.access_address_length,
                                 read_buffer.data(), read_buffer.size(),
                                 requested_length, &read_length,
                                 (uint32_t)state.clock_khz,
                                 (uint32_t)state.timeout_ms,
                                 (uint32_t)state.index, &status)) {
        return powerwriter_fail(device, "i2c read");
    }
    size_t actual_length = std::min(read_length, read_buffer.size());
    read_buffer.resize(actual_length);
    char log_text[192];
    snprintf(log_text, sizeof(log_text),
             "I2C read: slave=0x%X access-address=0x%X access-address-length=%d "
             "read=%d byte(s) index=0x%X",
             (unsigned int)state.slave_address, (unsigned int)effective_access_address,
             (int)state.access_address_length, (int)read_buffer.size(),
             (unsigned int)state.index);
    powerwriter_log(options, "info", log_text);
    std::string output = powerwriter_value(options, "output");
    if (!output.empty()) {
        if (!powerwriter_write_file(output, read_buffer.data(), read_buffer.size())) {
            fprintf(stderr, "Cannot write %s\n", output.c_str());
            return 1;
        }
        printf("Saved %d bytes to %s\n", (int)read_buffer.size(), output.c_str());
    } else {
        printf("%s\n", powerwriter_hexdump(read_buffer.data(), read_buffer.size()).c_str());
    }
    return 0;
}

/**
 * @brief Validate target checksum options before opening the device.
 *
 * @return -1 on success, or 1 after printing the error to stderr.
 */
static int powerwriter_checksum_prepare(CliOptions& options)
{
    int64_t timeout_ms = (int64_t)POWERWRITER_AT_TARGET_CHECKSUM_DEFAULT_TIMEOUT_MS;
    int64_t index = (int64_t)POWERWRITER_AT_TARGET_CHECKSUM_INDEX_DEFAULT;
    if (!powerwriter_i2c_read_number(options, "timeout", timeout_ms, timeout_ms) ||
        !powerwriter_i2c_read_number(options, "index", index, index)) {
        fprintf(stderr, "Invalid target checksum option value\n");
        return 1;
    }
    if (timeout_ms < 0 ||
        timeout_ms > (int64_t)POWERWRITER_AT_TARGET_CHECKSUM_TIMEOUT_MAX_MS) {
        fprintf(stderr, "Target checksum timeout must be 0..%d ms\n",
                POWERWRITER_AT_TARGET_CHECKSUM_TIMEOUT_MAX_MS);
        return 1;
    }
    if (index < 0 || index > 0xFFFFFFFFLL) {
        fprintf(stderr, "Target checksum index must be 0..0xFFFFFFFF\n");
        return 1;
    }
    options.checksum.timeout_ms = timeout_ms;
    options.checksum.index = index;
    options.checksum.prepared = true;
    return -1;
}

/** @brief Read the target chip 4-byte checksum through the extension command. */
static int command_target_checksum(const CliOptions& options,
                                   PowerWriterDevice& device)
{
    const PowerWriterTargetChecksumState& state = options.checksum;
    uint32_t checksum = 0;
    E_ATTargetChecksumStatus status = ATTargetChecksumStatusOk;
    if (!powerwriter_at_target_read_checksum(
            &device.channel, (uint32_t)state.timeout_ms,
            (uint32_t)state.index, &checksum, &status)) {
        return powerwriter_fail(device, "target checksum");
    }
    uint32_t effective_timeout =
        state.timeout_ms != 0 ? (uint32_t)state.timeout_ms
                              : (uint32_t)POWERWRITER_AT_TARGET_CHECKSUM_DEFAULT_TIMEOUT_MS;
    char log_text[160];
    snprintf(log_text, sizeof(log_text),
             "Target checksum: 0x%08X timeout=%u ms index=0x%X",
             (unsigned int)checksum, (unsigned int)effective_timeout,
             (unsigned int)state.index);
    powerwriter_log(options, "info", log_text);
    printf("Target checksum complete: 0x%08X, timeout=%u ms, index=%u\n",
           (unsigned int)checksum, (unsigned int)effective_timeout,
           (unsigned int)state.index);
    return 0;
}

/**
 * @brief Validate target action options before opening the device.
 *
 * @param[in] command Action command name.
 * @param[in,out] options Parsed options; receives the validated action state.
 * @return -1 on success, or 1 after printing the error to stderr.
 */
static int powerwriter_action_prepare(const std::string& command, CliOptions& options)
{
    const char* label = "PowerOnReset";
    if (command == "enter-test-mode") {
        label = "Enter test mode";
    } else if (command == "bus-recover") {
        label = "Bus recover";
    }
    int64_t timeout_ms = (int64_t)POWERWRITER_AT_TARGET_ACTION_DEFAULT_TIMEOUT_MS;
    int64_t index = (int64_t)POWERWRITER_AT_TARGET_ACTION_INDEX_DEFAULT;
    if (!powerwriter_i2c_read_number(options, "timeout", timeout_ms, timeout_ms) ||
        !powerwriter_i2c_read_number(options, "index", index, index)) {
        fprintf(stderr, "Invalid target action option value\n");
        return 1;
    }
    if (timeout_ms < 0 ||
        timeout_ms > (int64_t)POWERWRITER_AT_TARGET_ACTION_TIMEOUT_MAX_MS) {
        fprintf(stderr, "%s timeout must be 0..%d ms\n", label,
                POWERWRITER_AT_TARGET_ACTION_TIMEOUT_MAX_MS);
        return 1;
    }
    if (index < 0 || index > (int64_t)POWERWRITER_AT_TARGET_ACTION_INDEX_MAX) {
        fprintf(stderr, "%s index must be 0..0xFFFFFFFF\n", label);
        return 1;
    }
    int64_t mode = 0;
    int64_t bus = 0;
    int64_t scl_pulses = 0;
    if (command == "enter-test-mode") {
        if (!powerwriter_i2c_read_number(options, "mode", mode, mode)) {
            fprintf(stderr, "Invalid target action option value\n");
            return 1;
        }
        if (mode < 0 || mode > 0xFFFFFFFFLL) {
            fprintf(stderr, "Enter test mode mode must be 0..0xFFFFFFFF\n");
            return 1;
        }
    } else if (command == "bus-recover") {
        int64_t default_pulses =
            (int64_t)POWERWRITER_AT_BUS_RECOVER_DEFAULT_SCL_PULSES;
        if (!powerwriter_i2c_read_number(options, "bus", bus, bus) ||
            !powerwriter_i2c_read_number(options, "scl-pulses", default_pulses,
                                         scl_pulses)) {
            fprintf(stderr, "Invalid target action option value\n");
            return 1;
        }
        if (bus < 0 || bus > 0xFFFFFFFFLL) {
            fprintf(stderr, "Bus recover bus must be 0..0xFFFFFFFF\n");
            return 1;
        }
        if (scl_pulses < 0 ||
            scl_pulses > (int64_t)POWERWRITER_AT_BUS_RECOVER_MAX_SCL_PULSES) {
            fprintf(stderr, "Bus recover SCL pulses must be 0..%d\n",
                    POWERWRITER_AT_BUS_RECOVER_MAX_SCL_PULSES);
            return 1;
        }
    }
    options.action.timeout_ms = timeout_ms;
    options.action.index = index;
    options.action.mode = mode;
    options.action.bus = bus;
    options.action.scl_pulses = scl_pulses;
    options.action.prepared = true;
    return -1;
}

/** @brief Execute a board-level PowerOnReset action. */
static int command_power_on_reset(const CliOptions& options,
                                  PowerWriterDevice& device)
{
    const PowerWriterTargetActionState& state = options.action;
    E_ATTargetActionStatus status = ATTargetActionStatusOk;
    if (!powerwriter_at_target_power_on_reset(
            &device.channel, (uint32_t)state.timeout_ms,
            (uint32_t)state.index, &status)) {
        return powerwriter_fail(device, "power on reset");
    }
    uint32_t effective_timeout =
        state.timeout_ms != 0
            ? (uint32_t)state.timeout_ms
            : (uint32_t)POWERWRITER_AT_TARGET_ACTION_DEFAULT_TIMEOUT_MS;
    char log_text[160];
    snprintf(log_text, sizeof(log_text),
             "PowerOnReset: timeout=%u ms index=0x%X",
             (unsigned int)effective_timeout, (unsigned int)state.index);
    powerwriter_log(options, "info", log_text);
    printf("PowerOnReset complete: timeout=%u ms, index=%u\n",
           (unsigned int)effective_timeout, (unsigned int)state.index);
    return 0;
}

/** @brief Enter the target test mode through the board-level action. */
static int command_enter_test_mode(const CliOptions& options,
                                   PowerWriterDevice& device)
{
    const PowerWriterTargetActionState& state = options.action;
    E_ATTargetActionStatus status = ATTargetActionStatusOk;
    if (!powerwriter_at_target_enter_test_mode(
            &device.channel, (uint32_t)state.timeout_ms,
            (uint32_t)state.index, (uint32_t)state.mode, &status)) {
        return powerwriter_fail(device, "enter test mode");
    }
    uint32_t effective_timeout =
        state.timeout_ms != 0
            ? (uint32_t)state.timeout_ms
            : (uint32_t)POWERWRITER_AT_TARGET_ACTION_DEFAULT_TIMEOUT_MS;
    char log_text[160];
    snprintf(log_text, sizeof(log_text),
             "Enter test mode: mode=%u timeout=%u ms index=0x%X",
             (unsigned int)state.mode, (unsigned int)effective_timeout,
             (unsigned int)state.index);
    powerwriter_log(options, "info", log_text);
    printf("Enter test mode complete: mode=%u, timeout=%u ms, index=%u\n",
           (unsigned int)state.mode, (unsigned int)effective_timeout,
           (unsigned int)state.index);
    return 0;
}

/** @brief Recover the target bus through the board-level action. */
static int command_bus_recover(const CliOptions& options,
                               PowerWriterDevice& device)
{
    const PowerWriterTargetActionState& state = options.action;
    E_ATTargetActionStatus status = ATTargetActionStatusOk;
    if (!powerwriter_at_bus_recover(
            &device.channel, (uint32_t)state.timeout_ms,
            (uint32_t)state.index, (uint32_t)state.bus,
            (uint32_t)state.scl_pulses, &status)) {
        return powerwriter_fail(device, "bus recover");
    }
    uint32_t effective_timeout =
        state.timeout_ms != 0
            ? (uint32_t)state.timeout_ms
            : (uint32_t)POWERWRITER_AT_TARGET_ACTION_DEFAULT_TIMEOUT_MS;
    uint32_t effective_pulses =
        state.scl_pulses != 0
            ? (uint32_t)state.scl_pulses
            : (uint32_t)POWERWRITER_AT_BUS_RECOVER_DEFAULT_SCL_PULSES;
    char log_text[192];
    snprintf(log_text, sizeof(log_text),
             "Bus recover: bus=%u scl-pulses=%u timeout=%u ms index=0x%X",
             (unsigned int)state.bus, (unsigned int)effective_pulses,
             (unsigned int)effective_timeout, (unsigned int)state.index);
    powerwriter_log(options, "info", log_text);
    printf("Bus recover complete: bus=%u, scl-pulses=%u, timeout=%u ms, index=%u\n",
           (unsigned int)state.bus, (unsigned int)effective_pulses,
           (unsigned int)effective_timeout, (unsigned int)state.index);
    return 0;
}

static int command_factory(const CliOptions& options, PowerWriterDevice& device)
{
    std::string which = powerwriter_value(options, "which", "sram");
    uint32_t timeout = 5000;
    powerwriter_value_int(options, "timeout", timeout);
    bool ok = which == "sram"
                  ? powerwriter_at_run_factory_sram_fw(&device.channel, (int)timeout)
                  : powerwriter_at_run_factory_flash_fw(&device.channel, (int)timeout);
    if (!ok) {
        return powerwriter_fail(device, which == "sram" ? "run factory SRAM firmware"
                                                        : "run factory Flash firmware");
    }
    powerwriter_log(options, "info", which == "sram" ? "Ran factory SRAM firmware"
                                                     : "Ran factory Flash firmware");
    std::string upper = which;
    std::transform(upper.begin(), upper.end(), upper.begin(),
                   [](unsigned char ch) { return (char)toupper(ch); });
    printf("Factory %s firmware command executed\n", upper.c_str());
    return 0;
}

/** @brief List serial ports. */
static int command_list(const CliOptions& options)
{
    auto ports = powerwriter_list_ports();
    bool powerwriter_only = powerwriter_value_bool(options, "powerwriter", false);
    std::vector<SerialPortItem> filtered;
    for (const auto& item : ports) {
        if (!powerwriter_only || item.is_powerwriter) {
            filtered.push_back(item);
        }
    }
    if (filtered.empty()) {
        if (powerwriter_only) {
            printf("No PowerWriter device found (identified by VID/PID or description)\n");
        } else {
            printf("No serial port found\n");
        }
        return 0;
    }
    for (const auto& item : filtered) {
        printf("%-12s %s\n", item.device.c_str(),
               item.description.empty() ? "-" : item.description.c_str());
        std::string details;
        if (!item.vid_pid.empty()) {
            details += "VID:PID=" + item.vid_pid;
        }
        if (item.is_powerwriter) {
            if (!details.empty()) details += "  ";
            details += "PowerWriter";
        }
        if (!item.hwid.empty()) {
            if (!details.empty()) details += "  ";
            details += item.hwid;
        }
        if (!details.empty()) {
            printf("  %s\n", details.c_str());
        }
    }
    std::string detected;
    for (const auto& item : filtered) {
        if (item.is_powerwriter) {
            if (!detected.empty()) detected += ", ";
            detected += item.device;
        }
    }
    if (!detected.empty()) {
        printf("\nDetected PowerWriter: %s\n", detected.c_str());
    }
    return 0;
}

// ---------------------------------------------------------------------------
// Informational commands
// ---------------------------------------------------------------------------
/** @brief Print the interface introduction. */
static int command_about(const CliOptions&)
{
    printf("%s\n", g_powerwriter_introduction);
    return 0;
}

/** @brief Print the API call order and dependencies. */
static int command_guide(const CliOptions&)
{
    printf("%s\n", g_powerwriter_guide_text);
    return 0;
}

/** @brief Print environment diagnostics. */
static int command_doctor(const CliOptions&)
{
    printf("PowerWriter AT C++ CLI diagnostics\n");
#if defined(_WIN32)
    printf("  System      : Windows\n");
    printf("  Port backend: Win32 API\n");
#elif defined(__APPLE__)
    printf("  System      : macOS\n");
    printf("  Port backend: termios\n");
#else
    printf("  System      : Linux\n");
    printf("  Port backend: termios\n");
#endif
#if defined(__x86_64__) || defined(_M_X64)
    printf("  Platform    : x64\n");
#elif defined(__aarch64__) || defined(_M_ARM64)
    printf("  Platform    : arm64\n");
#else
    printf("  Platform    : unknown\n");
#endif
    auto ports = powerwriter_list_ports();
    printf("  Serial ports: %d\n", (int)ports.size());
    for (const auto& item : ports) {
        printf("    %s - %s", item.device.c_str(),
               item.description.empty() ? "-" : item.description.c_str());
        if (!item.vid_pid.empty()) {
            printf(" - VID:PID=%s", item.vid_pid.c_str());
        }
        if (item.is_powerwriter) {
            printf(" - [PowerWriter]");
        }
        printf("\n");
    }
    printf("  Core ABI    : 0x00010000\n");
    printf("  Run mode    : native C++ CLI\n");
    return 0;
}

// ---------------------------------------------------------------------------
// Sample workflow (powerwriter_at_samples.c equivalent)
// ---------------------------------------------------------------------------
struct PowerWriterSampleSettings {
    double connect_timeout_seconds = 10.0;
    double reconnect_timeout_seconds = 10.0;
    struct ReadRange {
        uint32_t address;
        uint32_t size;
        const char* label;
    };
    std::vector<ReadRange> read_ranges = {
        {0x20001000, 2, "2-byte SRAM"},
        {0x08001000, 32, "32-byte Flash"},
        {0x20001020, 32, "32-byte SRAM"},
    };
    bool reset_enabled = true;
    int reset_type = 3;
    int reset_delay_ms = 200;
    bool write_vendor_ob_enabled = true;
    int write_vendor_ob_timeout_ms = 5000;
    bool full_erase_enabled = true;
    int full_erase_timeout_ms = 10000;
    bool sector_erase_enabled = true;
    uint32_t sector_erase_address = 0x080015FF;
    uint32_t sector_erase_size = 0x1002;
    int sector_erase_timeout_ms = 10000;
    bool write_enabled = true;
    uint32_t write_address = 0x08000000;
    uint32_t write_size = 0x20000;
    bool read_ob_enabled = true;
    bool write_user_ob_enabled = true;
    int write_user_ob_timeout_ms = 5000;
    bool broadcast_enabled = true;
    std::string broadcast_data = "Hello powerwriter AT\r\n";
    int broadcast_direction = 0;
    bool broadcast_keep_frame = false;
    bool broadcast_wait_rsp = false;
    int broadcast_timeout_ms = 5000;
    bool factory_sram_enabled = true;
    bool factory_flash_enabled = true;
    int factory_timeout_ms = 5000;
    bool load_project_enabled = true;
    bool offline_start_enabled = true;
    int offline_timeout_seconds = 120;
    bool switch_project_enabled = true;
    bool switch_reload = true;
};

struct PowerWriterProgressPrinter {
    int last_percent = -1;
    int step = 5;
    void update(const char* label, uint32_t processed, uint32_t total)
    {
        if (total == 0) {
            return;
        }
        int percent = (int)((uint64_t)processed * 100 / total);
        if (percent != last_percent && (percent % step == 0 || percent == 100)) {
            last_percent = percent;
            fprintf(stderr, "\r%s: %3d%% (%u/%u)", label, percent, processed, total);
            fflush(stderr);
        }
    }
    void finish()
    {
        if (last_percent >= 0) {
            fprintf(stderr, "\n");
            last_percent = -1;
        }
    }
};

static void powerwriter_emit(const char* level, const std::string& message)
{
    if (strcmp(level, "warn") == 0) {
        fprintf(stderr, "[Warning] %s\n", message.c_str());
    } else if (strcmp(level, "error") == 0) {
        fprintf(stderr, "[Error] %s\n", message.c_str());
    } else {
        printf("%s\n", message.c_str());
        fflush(stdout);
    }
}

static std::string powerwriter_error_text(const PowerWriterDevice& device,
                                          const std::string& action)
{
    int code = device.last_error();
    if (code == 0) {
        code = 43;
    }
    return powerwriter_format_error(code) + " (" + action + " failed)";
}

static std::string powerwriter_writer_info_text(const S_ATCmdRspWriterInfo& info)
{
    std::string model = powerwriter_fixed_string(info.m_oem, sizeof(info.m_oem));
    std::string sn = powerwriter_fixed_string(info.m_sn, sizeof(info.m_sn));
    std::string hardware = powerwriter_fixed_string(info.m_hardwareVersion,
                                                    sizeof(info.m_hardwareVersion));
    std::string bootloader = powerwriter_fixed_string(info.m_bootloaderVersion,
                                                      sizeof(info.m_bootloaderVersion));
    std::string interface = powerwriter_fixed_string(info.m_interfaceVersion,
                                                     sizeof(info.m_interfaceVersion));
    return "Model: " + (model.empty() ? std::string("-") : model) + " | SN: " +
           (sn.empty() ? std::string("-") : sn) + " | Hardware: " +
           (hardware.empty() ? std::string("-") : hardware) + " | Bootloader: " +
           (bootloader.empty() ? std::string("-") : bootloader) + " | Interface firmware: " +
           (interface.empty() ? std::string("-") : interface);
}

static std::string powerwriter_hex_bytes(const uint8_t* data, size_t size)
{
    static const char* digits = "0123456789ABCDEF";
    std::string text;
    for (size_t index = 0; index < size; ++index) {
        if (!text.empty()) {
            text += ' ';
        }
        text += digits[data[index] >> 4];
        text += digits[data[index] & 0x0F];
    }
    return text;
}

static bool powerwriter_wait_connected(PowerWriterDevice& device, double seconds)
{
    auto deadline = std::chrono::steady_clock::now() +
                    std::chrono::milliseconds((long long)(seconds * 1000));
    while (std::chrono::steady_clock::now() < deadline) {
        if (powerwriter_at_target_status(&device.channel)) {
            return true;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    return false;
}

static PowerWriterProgressPrinter* g_powerwriter_project_progress = nullptr;

static void powerwriter_project_progress_callback(S_ATCmdStatusProgress* progress)
{
    if (g_powerwriter_project_progress && progress) {
        g_powerwriter_project_progress->update("Load project", progress->m_processed,
                                               progress->m_total);
    }
}

/** @brief Directory that contains the running executable (for bundled assets). */
static std::string powerwriter_executable_directory()
{
#if defined(_WIN32)
    char path[MAX_PATH];
    DWORD length = GetModuleFileNameA(nullptr, path, MAX_PATH);
    if (length == 0 || length >= MAX_PATH) {
        return std::string();
    }
    std::string text(path, length);
#elif defined(__APPLE__)
    char path[4096];
    uint32_t size = sizeof(path);
    if (_NSGetExecutablePath(path, &size) != 0) {
        return std::string();
    }
    std::string text(path);
#else
    char path[4096];
    ssize_t length = readlink("/proc/self/exe", path, sizeof(path) - 1);
    if (length <= 0) {
        return std::string();
    }
    path[length] = '\0';
    std::string text(path);
#endif
    size_t slash = text.find_last_of("/\\");
    return slash == std::string::npos ? std::string() : text.substr(0, slash);
}

/** @brief Run the sample workflow. */
static int command_benchmark(const CliOptions& options, PowerWriterDevice& device)
{
    bool destructive = powerwriter_value_bool(options, "destructive", false);
    std::string project_path;
    auto project_option = options.values.find("project");
    if (project_option != options.values.end()) {
        project_path = project_option->second;
    } else {
        std::string directory = powerwriter_executable_directory();
        project_path = directory.empty()
                           ? std::string("assets/powerwriter_at_demo_project.pkg")
                           : directory + "/assets/powerwriter_at_demo_project.pkg";
    }
    std::string project_name = powerwriter_value(options, "project-name");
    if (project_name.empty()) {
        project_name = "PowerWriter_test_project.pkg";
    }
    PowerWriterSampleSettings settings;
    PowerWriterProgressPrinter progress;
    progress.step = 1;

    powerwriter_emit("info", "=== 1. Read writer information ===");
    S_ATCmdRspWriterInfo info{};
    if (!powerwriter_at_get_writer_info(&device.channel, &info)) {
        return powerwriter_fail(device, "read writer info");
    }
    powerwriter_emit("info", powerwriter_writer_info_text(info));

    powerwriter_emit("info", "=== 2. Read writer configuration ===");
    S_ATCmdRspWriterCfg config{};
    if (powerwriter_at_get_writer_config(&device.channel, &config)) {
        powerwriter_emit("info", powerwriter_describe_config(config));
    } else {
        powerwriter_emit("warn", "Failed to read configuration: " +
                                     powerwriter_error_text(device, "read writer configuration"));
    }

    powerwriter_emit("info", "=== 3. Connect target chip ===");
    if (!powerwriter_at_target_connect(&device.channel)) {
        return powerwriter_fail(device, "connect target chip");
    }
    if (!powerwriter_wait_connected(device, settings.connect_timeout_seconds)) {
        fprintf(stderr, "[Error] %s\n",
                (powerwriter_format_error(ATErrorTargetConnect) +
                 " (Timed out connecting to target chip)").c_str());
        return 1;
    }
    powerwriter_emit("info", "Target chip connected");

    powerwriter_emit("info", "=== 4. Read target chip ID ===");
    S_ATCmdRspTargetChipID chip{};
    if (!powerwriter_at_target_id(&device.channel, &chip)) {
        return powerwriter_fail(device, "read target chip ID");
    }
    size_t chip_size = std::min<size_t>(chip.m_CIDSize, sizeof(chip.m_CIDData));
    powerwriter_emit("info", "Chip ID: " + powerwriter_hex_bytes(chip.m_CIDData, chip_size));

    powerwriter_emit("info", "=== 5. Target memory read example ===");
    for (const auto& range : settings.read_ranges) {
        if (range.size == 0) {
            continue;
        }
        S_ATCmdRspTargetMemory* block = nullptr;
        if (!powerwriter_at_target_read(&device.channel, range.address, range.size, &block) ||
            !block) {
            char message[160];
            snprintf(message, sizeof(message), "Failed to read 0x%08X: ",
                     (unsigned int)range.address);
            powerwriter_emit("warn", std::string(message) +
                                         powerwriter_error_text(device, "read target memory"));
            continue;
        }
        uint32_t received = std::min<uint32_t>(block->m_size, PW_PACKAGE_SIZE);
        std::string data = powerwriter_hex_bytes(block->m_buffer, received);
        char message[256];
        snprintf(message, sizeof(message), "%s @ 0x%08X: %s", range.label,
                 (unsigned int)range.address, data.c_str());
        powerwriter_emit("info", message);
    }

    if (!destructive) {
        powerwriter_emit("info", "Safe workflow complete (target chip not modified).");
        return 0;
    }

    if (settings.reset_enabled) {
        powerwriter_emit("info", "=== 6. Reset target chip and reconnect ===");
        if (!powerwriter_at_target_reset(&device.channel,
                                         (E_resetType)settings.reset_type)) {
            return powerwriter_fail(device, "reset target chip");
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(settings.reset_delay_ms));
        if (!powerwriter_at_target_connect(&device.channel)) {
            return powerwriter_fail(device, "connect target chip");
        }
        if (!powerwriter_wait_connected(device, settings.reconnect_timeout_seconds)) {
            fprintf(stderr, "[Error] %s\n",
                    (powerwriter_format_error(ATErrorTargetConnect) +
                     " (Failed to reconnect to target chip after reset)").c_str());
            return 1;
        }
        powerwriter_emit("info", "Target chip reconnected");
    }

    if (settings.write_vendor_ob_enabled) {
        powerwriter_emit("info", "=== 7. Write vendor default OptionByte ===");
        if (!powerwriter_at_target_write_vendor_ob(&device.channel,
                                                   settings.write_vendor_ob_timeout_ms)) {
            return powerwriter_fail(device, "write vendor default OptionByte");
        }
    }
    if (settings.full_erase_enabled) {
        powerwriter_emit("info", "=== 8. Full-chip erase ===");
        if (!powerwriter_at_target_erase(&device.channel, settings.full_erase_timeout_ms)) {
            return powerwriter_fail(device, "erase target chip");
        }
    }
    if (settings.sector_erase_enabled) {
        powerwriter_emit("info", "=== 9. Sector erase ===");
        if (!powerwriter_at_target_erase_sector(&device.channel,
                                                settings.sector_erase_address,
                                                settings.sector_erase_size,
                                                settings.sector_erase_timeout_ms)) {
            return powerwriter_fail(device, "erase target sector");
        }
    }
    if (settings.write_enabled) {
        powerwriter_emit("info", "=== 10. Write test data (write prepare + chunked write) ===");
        std::vector<uint8_t> blob(settings.write_size ? settings.write_size : 1);
        std::random_device random;
        std::mt19937 generator(random());
        for (auto& byte : blob) {
            byte = (uint8_t)(generator() & 0xFF);
        }
        if (!powerwriter_at_target_write_prepare(&device.channel, (uint32_t)blob.size())) {
            return powerwriter_fail(device, "prepare to write target memory");
        }
        size_t offset = 0;
        while (offset < blob.size()) {
            size_t chunk = std::min<size_t>(PW_PACKAGE_SIZE, blob.size() - offset);
            if (!powerwriter_at_target_write(&device.channel,
                                             settings.write_address + (uint32_t)offset,
                                             blob.data() + offset, chunk)) {
                return powerwriter_fail(device, "write target memory");
            }
            offset += chunk;
            progress.update("Write", (uint32_t)offset, (uint32_t)blob.size());
        }
        progress.finish();
    }
    if (settings.read_ob_enabled) {
        powerwriter_emit("info", "=== 11. Read target OptionByte ===");
        S_ATCmdRspTargetOptionByte* option_byte = nullptr;
        if (!powerwriter_at_target_read_ob(&device.channel, &option_byte) || !option_byte) {
            return powerwriter_fail(device, "read target OptionByte");
        }
        char message[256];
        snprintf(message, sizeof(message), "OptionByte (%u bytes): ",
                 (unsigned int)option_byte->m_OBsize);
        powerwriter_emit("info", std::string(message) +
                                     powerwriter_hex_bytes(option_byte->m_OBData,
                                                           option_byte->m_OBsize));
    }
    if (settings.write_user_ob_enabled) {
        powerwriter_emit("info", "=== 12. Write user OptionByte ===");
        if (!powerwriter_at_target_write_user_ob(&device.channel,
                                                 settings.write_user_ob_timeout_ms)) {
            return powerwriter_fail(device, "write user OptionByte");
        }
    }
    if (settings.broadcast_enabled) {
        powerwriter_emit("info", "=== 13. Broadcast ===");
        if (!powerwriter_at_easy_broadcast_no_rsp(&device.channel,
                                                  settings.broadcast_data.data(),
                                                  settings.broadcast_data.size(),
                                                  (S_ATCmdBroadcastDir)settings.broadcast_direction)) {
            return powerwriter_fail(device, "send broadcast");
        }
        powerwriter_emit("info", "Broadcast sent");
    }
    if (settings.factory_sram_enabled) {
        powerwriter_emit("info", "=== 14. Run factory SRAM firmware ===");
        if (!powerwriter_at_run_factory_sram_fw(&device.channel,
                                                settings.factory_timeout_ms)) {
            return powerwriter_fail(device, "run factory SRAM firmware");
        }
    }
    if (settings.factory_flash_enabled) {
        powerwriter_emit("info", "=== 14. Run factory Flash firmware ===");
        if (!powerwriter_at_run_factory_flash_fw(&device.channel,
                                                 settings.factory_timeout_ms)) {
            return powerwriter_fail(device, "run factory Flash firmware");
        }
    }

    S_ATCmdRspProjectInfoObject* project = nullptr;
    if (settings.load_project_enabled) {
        powerwriter_emit("info", "=== 15. Load offline project ===");
        std::vector<uint8_t> data;
        if (!powerwriter_read_file(project_path, data)) {
            fprintf(stderr, "Offline project file not found: %s\n", project_path.c_str());
            return 1;
        }
        g_powerwriter_project_progress = &progress;
        bool loaded = powerwriter_at_project_load(&device.channel, project_name.c_str(), "",
                                                  data.data(), data.size(),
                                                  powerwriter_project_progress_callback);
        g_powerwriter_project_progress = nullptr;
        progress.finish();
        if (!loaded) {
            return powerwriter_fail(device, "load offline project");
        }
    }
    if (settings.load_project_enabled || settings.offline_start_enabled ||
        settings.switch_project_enabled) {
        if (!powerwriter_at_project_info(&device.channel, &project) || !project) {
            return powerwriter_fail(device, "read offline project info");
        }
        char message[160];
        snprintf(message, sizeof(message), "Project status: %s, %u bytes, CRC32=0x%08X",
                 project->m_activate ? "valid" : "invalid",
                 project->m_projectSize, project->m_projectCrc32);
        powerwriter_emit("info", message);
    }

    if (settings.offline_start_enabled) {
        powerwriter_emit("info", "=== 16. Start offline programming and poll status ===");
        if (!powerwriter_at_offline_start(&device.channel)) {
            return powerwriter_fail(device, "start offline write");
        }
        auto deadline = std::chrono::steady_clock::now() +
                        std::chrono::seconds(std::max(1, settings.offline_timeout_seconds));
        bool finished = false;
        while (std::chrono::steady_clock::now() < deadline) {
            S_ATCmdStatus status{};
            if (!powerwriter_at_offline_status(&device.channel, &status)) {
                int code = device.last_error();
                const S_ATCmdFrame* frame = powerwriter_at_received_frame(&device.channel);
                if (code != ATErrorTimeout && code != ATErrorPort && frame &&
                    frame->m_payload.m_cmdType == ATCmdStatusError) {
                    fprintf(stderr, "[Error] %s\n",
                            (powerwriter_format_error(code) +
                             " (Offline programming failed)").c_str());
                    return 1;
                }
                if (code == 0) {
                    code = 43;
                }
                fprintf(stderr, "[Error] %s\n",
                        (powerwriter_format_error(code) +
                         " (Failed to query offline write status)").c_str());
                return 1;
            }
            if (status.m_statusType == ATStatusOk) {
                powerwriter_emit("info", "Offline programming complete");
                finished = true;
                break;
            }
            if (status.m_statusType == ATStatusError) {
                int code = device.last_error();
                fprintf(stderr, "[Error] %s\n",
                        (powerwriter_format_error(code) +
                         " (Offline programming failed)").c_str());
                return 1;
            }
            if (status.m_statusType == ATStatusProgress) {
                uint32_t processed = status.param.m_progress.m_processed;
                uint32_t total = status.param.m_progress.m_total;
                if (processed > total) {
                    powerwriter_emit("info", "Preparing offline programming...");
                } else {
                    progress.update("Offline programming", processed, total);
                }
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(300));
        }
        progress.finish();
        if (!finished) {
            fprintf(stderr, "Timed out waiting for offline programming status\n");
            return 1;
        }
    }

    if (settings.switch_project_enabled) {
        powerwriter_emit("info", "=== 17. Switch offline project ===");
        if (!powerwriter_at_project_switch(&device.channel,
                                           settings.switch_reload ? SWITCH_PROJECT_TYPE_RELOAD
                                                                  : SWITCH_PROJECT_TYPE_RESUME,
                                           project_name.c_str(), "")) {
            return powerwriter_fail(device, "switch offline project");
        }
    }
    powerwriter_emit("info", "Full sample workflow complete.");
    return 0;
}

// ---------------------------------------------------------------------------
// JSON parser for the C++ compatible -setcfg file
// ---------------------------------------------------------------------------
struct PowerWriterJsonValue {
    enum Type { Null, Bool, Number, String, Array, Object } type = Null;
    bool boolean = false;
    double number = 0.0;
    std::string text;
    std::vector<PowerWriterJsonValue> array;
    std::vector<std::pair<std::string, PowerWriterJsonValue>> object;

    /** @brief Last value for a key, matching Python dict duplicate handling. */
    const PowerWriterJsonValue* member(const std::string& key) const
    {
        for (auto entry = object.rbegin(); entry != object.rend(); ++entry) {
            if (entry->first == key) {
                return &entry->second;
            }
        }
        return nullptr;
    }
};

class PowerWriterJsonParser {
public:
    explicit PowerWriterJsonParser(const std::string& text) : text_(text) {}

    bool parse(PowerWriterJsonValue& value)
    {
        if (text_.size() >= 3 && (unsigned char)text_[0] == 0xEF &&
            (unsigned char)text_[1] == 0xBB && (unsigned char)text_[2] == 0xBF) {
            index_ = 3;
        }
        skip_space();
        if (!parse_value(value, 0)) {
            return false;
        }
        skip_space();
        return index_ == text_.size();
    }

private:
    static void append_utf8(std::string& output, unsigned code)
    {
        if (code <= 0x7FU) {
            output += (char)code;
        } else if (code <= 0x7FFU) {
            output += (char)(0xC0U | (code >> 6));
            output += (char)(0x80U | (code & 0x3FU));
        } else if (code <= 0xFFFFU) {
            output += (char)(0xE0U | (code >> 12));
            output += (char)(0x80U | ((code >> 6) & 0x3FU));
            output += (char)(0x80U | (code & 0x3FU));
        } else {
            output += (char)(0xF0U | (code >> 18));
            output += (char)(0x80U | ((code >> 12) & 0x3FU));
            output += (char)(0x80U | ((code >> 6) & 0x3FU));
            output += (char)(0x80U | (code & 0x3FU));
        }
    }

    static int hex_digit(char value)
    {
        if (value >= '0' && value <= '9') return value - '0';
        if (value >= 'a' && value <= 'f') return value - 'a' + 10;
        if (value >= 'A' && value <= 'F') return value - 'A' + 10;
        return -1;
    }

    bool parse_hex4(unsigned& code)
    {
        if (index_ + 4 > text_.size()) {
            return false;
        }
        code = 0;
        for (int digit = 0; digit < 4; ++digit) {
            int value = hex_digit(text_[index_ + digit]);
            if (value < 0) {
                return false;
            }
            code = (code << 4) | (unsigned)value;
        }
        index_ += 4;
        return true;
    }

    bool parse_string(std::string& output)
    {
        if (index_ >= text_.size() || text_[index_] != '"') {
            return false;
        }
        ++index_;
        while (index_ < text_.size()) {
            unsigned char value = (unsigned char)text_[index_++];
            if (value == '"') {
                return true;
            }
            if (value < 0x20U) {
                return false;
            }
            if (value != '\\') {
                output += (char)value;
                continue;
            }
            if (index_ >= text_.size()) {
                return false;
            }
            char escape = text_[index_++];
            switch (escape) {
            case '"': output += '"'; break;
            case '\\': output += '\\'; break;
            case '/': output += '/'; break;
            case 'b': output += '\b'; break;
            case 'f': output += '\f'; break;
            case 'n': output += '\n'; break;
            case 'r': output += '\r'; break;
            case 't': output += '\t'; break;
            case 'u': {
                unsigned code = 0;
                if (!parse_hex4(code)) {
                    return false;
                }
                if (code >= 0xD800U && code <= 0xDBFFU) {
                    unsigned low = 0;
                    if (index_ + 2 > text_.size() || text_[index_] != '\\' ||
                        text_[index_ + 1] != 'u') {
                        return false;
                    }
                    index_ += 2;
                    if (!parse_hex4(low) || low < 0xDC00U || low > 0xDFFFU) {
                        return false;
                    }
                    code = 0x10000U + ((code - 0xD800U) << 10) + (low - 0xDC00U);
                } else if (code >= 0xDC00U && code <= 0xDFFFU) {
                    return false;
                }
                append_utf8(output, code);
                break;
            }
            default:
                return false;
            }
        }
        return false;
    }

    bool parse_number(PowerWriterJsonValue& value)
    {
        size_t start = index_;
        if (index_ < text_.size() && text_[index_] == '-') {
            ++index_;
        }
        if (index_ >= text_.size()) {
            return false;
        }
        if (text_[index_] == '0') {
            ++index_;
            if (index_ < text_.size() && isdigit((unsigned char)text_[index_])) {
                return false;
            }
        } else if (text_[index_] >= '1' && text_[index_] <= '9') {
            while (index_ < text_.size() && isdigit((unsigned char)text_[index_])) {
                ++index_;
            }
        } else {
            return false;
        }
        if (index_ < text_.size() && text_[index_] == '.') {
            ++index_;
            size_t digits = index_;
            while (index_ < text_.size() && isdigit((unsigned char)text_[index_])) {
                ++index_;
            }
            if (index_ == digits) {
                return false;
            }
        }
        if (index_ < text_.size() && (text_[index_] == 'e' || text_[index_] == 'E')) {
            ++index_;
            if (index_ < text_.size() && (text_[index_] == '+' || text_[index_] == '-')) {
                ++index_;
            }
            size_t digits = index_;
            while (index_ < text_.size() && isdigit((unsigned char)text_[index_])) {
                ++index_;
            }
            if (index_ == digits) {
                return false;
            }
        }
        std::string number = text_.substr(start, index_ - start);
        char* end = nullptr;
        value.number = strtod(number.c_str(), &end);
        if (end == number.c_str() || (end && *end != '\0')) {
            return false;
        }
        value.type = PowerWriterJsonValue::Number;
        return true;
    }

    bool parse_value(PowerWriterJsonValue& value, int depth)
    {
        if (depth > 64) {
            return false;
        }
        skip_space();
        if (index_ >= text_.size()) {
            return false;
        }
        char first = text_[index_];
        if (first == '"') {
            value.type = PowerWriterJsonValue::String;
            return parse_string(value.text);
        }
        if (first == '{') {
            value.type = PowerWriterJsonValue::Object;
            ++index_;
            skip_space();
            if (index_ < text_.size() && text_[index_] == '}') {
                ++index_;
                return true;
            }
            while (true) {
                skip_space();
                std::string key;
                if (!parse_string(key)) {
                    return false;
                }
                skip_space();
                if (index_ >= text_.size() || text_[index_] != ':') {
                    return false;
                }
                ++index_;
                PowerWriterJsonValue member;
                if (!parse_value(member, depth + 1)) {
                    return false;
                }
                value.object.push_back(std::make_pair(key, member));
                skip_space();
                if (index_ >= text_.size()) {
                    return false;
                }
                if (text_[index_] == ',') {
                    ++index_;
                    continue;
                }
                if (text_[index_] == '}') {
                    ++index_;
                    return true;
                }
                return false;
            }
        }
        if (first == '[') {
            value.type = PowerWriterJsonValue::Array;
            ++index_;
            skip_space();
            if (index_ < text_.size() && text_[index_] == ']') {
                ++index_;
                return true;
            }
            while (true) {
                PowerWriterJsonValue member;
                if (!parse_value(member, depth + 1)) {
                    return false;
                }
                value.array.push_back(member);
                skip_space();
                if (index_ >= text_.size()) {
                    return false;
                }
                if (text_[index_] == ',') {
                    ++index_;
                    continue;
                }
                if (text_[index_] == ']') {
                    ++index_;
                    return true;
                }
                return false;
            }
        }
        if (first == '-' || isdigit((unsigned char)first)) {
            return parse_number(value);
        }
        if (text_.compare(index_, 4, "true") == 0) {
            index_ += 4;
            value.type = PowerWriterJsonValue::Bool;
            value.boolean = true;
            return true;
        }
        if (text_.compare(index_, 5, "false") == 0) {
            index_ += 5;
            value.type = PowerWriterJsonValue::Bool;
            value.boolean = false;
            return true;
        }
        if (text_.compare(index_, 4, "null") == 0) {
            index_ += 4;
            value.type = PowerWriterJsonValue::Null;
            return true;
        }
        return false;
    }

    void skip_space()
    {
        while (index_ < text_.size() &&
               isspace((unsigned char)text_[index_])) {
            ++index_;
        }
    }

    const std::string& text_;
    size_t index_ = 0;
};

static std::string powerwriter_json_text(const PowerWriterJsonValue* value,
                                         const std::string& fallback)
{
    if (!value) {
        return fallback;
    }
    switch (value->type) {
    case PowerWriterJsonValue::String:
        return value->text;
    case PowerWriterJsonValue::Bool:
        return value->boolean ? "True" : "False";
    case PowerWriterJsonValue::Number: {
        char buffer[64];
        snprintf(buffer, sizeof(buffer), "%g", value->number);
        return buffer;
    }
    default:
        return fallback;
    }
}

static int powerwriter_json_integer(const PowerWriterJsonValue* value, int fallback)
{
    if (!value) {
        return fallback;
    }
    if (value->type == PowerWriterJsonValue::Bool) {
        return value->boolean ? 1 : 0;
    }
    if (value->type == PowerWriterJsonValue::Number) {
        return (int)value->number;
    }
    if (value->type == PowerWriterJsonValue::String) {
        char* end = nullptr;
        long parsed = strtol(value->text.c_str(), &end, 10);
        if (end != value->text.c_str() && end && *end == '\0') {
            return (int)parsed;
        }
    }
    return fallback;
}

static bool powerwriter_json_boolean(const PowerWriterJsonValue* value, bool fallback)
{
    if (!value) {
        return fallback;
    }
    if (value->type == PowerWriterJsonValue::Bool) {
        return value->boolean;
    }
    if (value->type == PowerWriterJsonValue::Number) {
        return value->number != 0.0;
    }
    if (value->type == PowerWriterJsonValue::String) {
        std::string lowered = value->text;
        std::transform(lowered.begin(), lowered.end(), lowered.begin(),
                       [](unsigned char ch) { return (char)tolower(ch); });
        return lowered == "1" || lowered == "on" || lowered == "true" ||
               lowered == "yes";
    }
    return fallback;
}

static void powerwriter_copy_fixed(uint8_t* destination, size_t size, const std::string& text)
{
    memset(destination, 0, size);
    size_t length = std::min(size, text.size());
    memcpy(destination, text.data(), length);
}

/** @brief Apply writer configuration from a JSON file. */
static int command_setcfg_json(const CliOptions& options, PowerWriterDevice& device)
{
    std::string path = powerwriter_value(options, "file");
    if (path.empty()) {
        fprintf(stderr, "-setcfg requires -f config file\n");
        return 1;
    }
    std::vector<uint8_t> raw;
    if (!powerwriter_read_file(path, raw)) {
        fprintf(stderr, "Config file not found: %s\n", path.c_str());
        return 1;
    }
    std::string text(raw.begin(), raw.end());
    PowerWriterJsonValue root;
    if (!PowerWriterJsonParser(text).parse(root)) {
        fprintf(stderr, "Failed to read config JSON: invalid JSON document\n");
        return 1;
    }
    if (root.type != PowerWriterJsonValue::Object) {
        fprintf(stderr, "Failed to read config JSON: top-level value must be an object\n");
        return 1;
    }
    const PowerWriterJsonValue* names = root.member("names");
    const PowerWriterJsonValue* base = root.member("base config");
    const PowerWriterJsonValue* offline = root.member("offline config");
    const PowerWriterJsonValue* output = root.member("output config");
    if (names && names->type != PowerWriterJsonValue::Object) names = nullptr;
    if (base && base->type != PowerWriterJsonValue::Object) base = nullptr;
    if (offline && offline->type != PowerWriterJsonValue::Object) offline = nullptr;
    if (output && output->type != PowerWriterJsonValue::Object) output = nullptr;
    auto field = [](const PowerWriterJsonValue* section, const char* key) {
        return section ? section->member(key) : nullptr;
    };

    S_ATCmdRspWriterCfg config{};
    powerwriter_copy_fixed(config.m_targetName.m_targetVendor,
                           sizeof(config.m_targetName.m_targetVendor),
                           powerwriter_json_text(field(names, "vendor"), ""));
    powerwriter_copy_fixed(config.m_targetName.m_targetSeries,
                           sizeof(config.m_targetName.m_targetSeries),
                           powerwriter_json_text(field(names, "series"), ""));
    powerwriter_copy_fixed(config.m_targetName.m_targetModel,
                           sizeof(config.m_targetName.m_targetModel),
                           powerwriter_json_text(field(names, "model"), ""));
    config.m_baseCfg.m_eraseType =
        (uint8_t)powerwriter_json_integer(field(base, "erase"), 0);
    config.m_baseCfg.m_outputVEXTType =
        (uint8_t)powerwriter_json_integer(field(base, "vext"), 0);
    config.m_baseCfg.m_clockType =
        (uint8_t)powerwriter_json_integer(field(base, "clock"), 0);
    config.m_baseCfg.m_buzzerEnable =
        powerwriter_json_boolean(field(base, "buzzer"), false) ? 1 : 0;
    config.m_baseCfg.m_obUpdateType =
        (uint8_t)powerwriter_json_integer(field(base, "option byte type"), 0);
    config.m_offlineCfg.m_limitOfNumberEnable =
        powerwriter_json_boolean(field(offline, "limit enable"), false) ? 1 : 0;
    config.m_offlineCfg.m_limitOfNumber =
        (uint32_t)powerwriter_json_integer(field(offline, "limit number"), 0);
    config.m_offlineCfg.m_targetAutoEnable =
        powerwriter_json_boolean(field(offline, "auto"), false) ? 1 : 0;
    config.m_offlineCfg.m_targetAutoInDebounce =
        (uint16_t)powerwriter_json_integer(field(offline, "in debounce(ms)"), 0);
    config.m_offlineCfg.m_targetAutoOutDebounce =
        (uint16_t)powerwriter_json_integer(field(offline, "out debounce(ms)"), 0);
    config.m_outputCtrlCfg.m_disablePowerAP =
        powerwriter_json_boolean(field(output, "disable power after programming"),
                                 false)
            ? 1
            : 0;
    config.m_outputCtrlCfg.m_runAP =
        powerwriter_json_boolean(field(output, "run target after programming"),
                                 false)
            ? 1
            : 0;
    config.m_outputCtrlCfg.m_powerOnDebounce =
        (uint16_t)powerwriter_json_integer(field(output, "power on debounce(ms)"), 0);
    config.m_outputCtrlCfg.m_powerOffDebounce =
        (uint16_t)powerwriter_json_integer(field(output, "power off debounce(ms)"), 0);
    config.m_outputCtrlCfg.m_resetType =
        (uint8_t)powerwriter_json_integer(field(output, "reset pin ctrl"), 0);
    if (!powerwriter_at_set_writer_config(&device.channel, &config)) {
        return powerwriter_fail(device, "write writer configuration");
    }
    powerwriter_log(options, "info", "Writer configuration updated");
    printf("Configuration updated:\n%s", powerwriter_describe_config(config).c_str());
    return 0;
}

// ---------------------------------------------------------------------------
// C++ compatible flat-flag interface
// ---------------------------------------------------------------------------
static bool powerwriter_is_cpp_flag(const std::string& token)
{
    static const char* flags[] = {
        "-info", "-cfg", "-setcfg", "-setbaud", "-connect", "-status", "-cid",
        "-read", "-erase", "-write", "-i2c-write", "-i2c-read",
        "-target-checksum", "-read-ob",
        "-write-vob", "-write-uob", "-reset", "-prj-info", "-prj-ld", "-prj-sw",
        "-prj-dis", "-start", "-barcode-start", "-offline-status",
        "-factory-sram-fw", "-factory-flash-fw", "-bcst", "-sleep", "-scan",
    };
    for (const char* flag : flags) {
        if (token == flag) {
            return true;
        }
    }
    return false;
}

static int powerwriter_run_cpp(const CliOptions& options);

// ---------------------------------------------------------------------------
// Argument contract (mirrors the Python argparse definitions)
// ---------------------------------------------------------------------------
enum class PowerWriterArgKind {
    Flag,
    Text,
    IntegerBase10,
    IntegerAuto,
    BarcodeType,
    BarcodeProgram,
};

struct PowerWriterOptionSpec {
    const char* name;        /**< Long option without the leading "--". */
    const char* short_name;  /**< Short option including "-", or nullptr. */
    const char* alias_name;  /**< Extra long option without dashes, or nullptr. */
    const char* destination; /**< Key in CliOptions::values; defaults to name. */
    PowerWriterArgKind kind;
    const char* const* choices; /**< Null-terminated choices, or nullptr. */
    bool required;
};

struct PowerWriterPositionalSpec {
    const char* name;
    PowerWriterArgKind kind;
};

struct PowerWriterCommandSpec {
    const char* name;
    const PowerWriterOptionSpec* options;
    size_t option_count;
    const PowerWriterPositionalSpec* positionals;
    size_t positional_count;
    bool barcode_source;    /**< --code/--image form a required exclusive group. */
    bool i2c_data_source;   /**< --data/-f/--data-file form an optional exclusive group. */
};

static const char* const g_powerwriter_choices_erase[] = {"chip", "none", "sector", nullptr};
static const char* const g_powerwriter_choices_vext[] = {"1.8", "3.3", "5.0", "external",
                                                         nullptr};
static const char* const g_powerwriter_choices_clock[] = {"1", "10", "2", "20", "5", nullptr};
static const char* const g_powerwriter_choices_boolean[] = {"0", "1", "off", "on", nullptr};
static const char* const g_powerwriter_choices_ob_update[] = {"0", "1", "2", "3", nullptr};
static const char* const g_powerwriter_choices_reset_pin[] = {"0", "1", "2", "3", "4", "5",
                                                               "6", "7", nullptr};
static const char* const g_powerwriter_choices_encoding[] = {"auto", "gbk", "utf-8", nullptr};
static const char* const g_powerwriter_choices_direction[] = {"cdc2uart", "uart2cdc", nullptr};

static const PowerWriterOptionSpec g_powerwriter_common_options[] = {
    {"port", nullptr, nullptr, nullptr, PowerWriterArgKind::Text, nullptr, false},
    {"baud", nullptr, nullptr, nullptr, PowerWriterArgKind::IntegerBase10, nullptr, false},
    {"encrypt", nullptr, nullptr, nullptr, PowerWriterArgKind::Flag, nullptr, false},
    {"encrypt-key", nullptr, nullptr, nullptr, PowerWriterArgKind::Text, nullptr, false},
    {"encrypt-iv", nullptr, nullptr, nullptr, PowerWriterArgKind::Text, nullptr, false},
    {"debug", nullptr, nullptr, nullptr, PowerWriterArgKind::Flag, nullptr, false},
    {"quiet", nullptr, nullptr, nullptr, PowerWriterArgKind::Flag, nullptr, false},
};

/** @brief Implicit argparse help option, participating in prefix matching. */
static const PowerWriterOptionSpec g_powerwriter_help_option = {
    "help", "-h", nullptr, nullptr, PowerWriterArgKind::Flag, nullptr, false};

static const PowerWriterOptionSpec g_powerwriter_list_options[] = {
    {"powerwriter", nullptr, nullptr, "powerwriter", PowerWriterArgKind::Flag, nullptr, false},
};
static const PowerWriterOptionSpec g_powerwriter_info_options[] = {
    {"config", nullptr, nullptr, nullptr, PowerWriterArgKind::Flag, nullptr, false},
};
static const PowerWriterOptionSpec g_powerwriter_config_set_options[] = {
    {"erase-type", nullptr, nullptr, nullptr, PowerWriterArgKind::Text,
     g_powerwriter_choices_erase, false},
    {"vext", nullptr, nullptr, nullptr, PowerWriterArgKind::Text,
     g_powerwriter_choices_vext, false},
    {"clock", nullptr, nullptr, nullptr, PowerWriterArgKind::Text,
     g_powerwriter_choices_clock, false},
    {"buzzer", nullptr, nullptr, nullptr, PowerWriterArgKind::Text,
     g_powerwriter_choices_boolean, false},
    {"ob-update", nullptr, nullptr, nullptr, PowerWriterArgKind::IntegerBase10,
     g_powerwriter_choices_ob_update, false},
    {"auto", nullptr, nullptr, nullptr, PowerWriterArgKind::Text,
     g_powerwriter_choices_boolean, false},
    {"in-debounce", nullptr, nullptr, nullptr, PowerWriterArgKind::IntegerBase10, nullptr,
     false},
    {"out-debounce", nullptr, nullptr, nullptr, PowerWriterArgKind::IntegerBase10, nullptr,
     false},
    {"disable-power-ap", nullptr, nullptr, nullptr, PowerWriterArgKind::Text,
     g_powerwriter_choices_boolean, false},
    {"run-ap", nullptr, nullptr, nullptr, PowerWriterArgKind::Text,
     g_powerwriter_choices_boolean, false},
    {"power-on-debounce", nullptr, nullptr, nullptr, PowerWriterArgKind::IntegerBase10,
     nullptr, false},
    {"power-off-debounce", nullptr, nullptr, nullptr, PowerWriterArgKind::IntegerBase10,
     nullptr, false},
    {"reset-pin", nullptr, nullptr, nullptr, PowerWriterArgKind::IntegerBase10,
     g_powerwriter_choices_reset_pin, false},
};
static const PowerWriterOptionSpec g_powerwriter_read_options[] = {
    {"output", "-o", nullptr, nullptr, PowerWriterArgKind::Text, nullptr, false},
};
static const PowerWriterOptionSpec g_powerwriter_write_options[] = {
    {"verify", nullptr, nullptr, nullptr, PowerWriterArgKind::Flag, nullptr, false},
    {"no-prepare", nullptr, nullptr, nullptr, PowerWriterArgKind::Flag, nullptr, false},
    {"yes", "-y", nullptr, nullptr, PowerWriterArgKind::Flag, nullptr, false},
};
static const PowerWriterOptionSpec g_powerwriter_i2c_write_options[] = {
    {"slave", nullptr, nullptr, nullptr, PowerWriterArgKind::IntegerAuto, nullptr, true},
    {"access-address", nullptr, "register", nullptr, PowerWriterArgKind::IntegerAuto,
     nullptr, false},
    {"access-address-length", nullptr, "register-length", nullptr, PowerWriterArgKind::IntegerAuto,
     nullptr, false},
    {"ten-bit", nullptr, nullptr, nullptr, PowerWriterArgKind::Flag, nullptr, false},
    {"data", nullptr, nullptr, nullptr, PowerWriterArgKind::Text, nullptr, false},
    {"data-file", "-f", nullptr, nullptr, PowerWriterArgKind::Text, nullptr, false},
    {"length", nullptr, nullptr, nullptr, PowerWriterArgKind::IntegerAuto, nullptr, false},
    {"clock", nullptr, nullptr, nullptr, PowerWriterArgKind::IntegerAuto, nullptr, false},
    {"timeout", nullptr, nullptr, nullptr, PowerWriterArgKind::IntegerAuto, nullptr, false},
    {"index", nullptr, nullptr, nullptr, PowerWriterArgKind::IntegerAuto, nullptr, false},
};
static const PowerWriterOptionSpec g_powerwriter_i2c_read_options[] = {
    {"slave", nullptr, nullptr, nullptr, PowerWriterArgKind::IntegerAuto, nullptr, true},
    {"access-address", nullptr, "register", nullptr, PowerWriterArgKind::IntegerAuto,
     nullptr, false},
    {"access-address-length", nullptr, "register-length", nullptr, PowerWriterArgKind::IntegerAuto,
     nullptr, false},
    {"ten-bit", nullptr, nullptr, nullptr, PowerWriterArgKind::Flag, nullptr, false},
    {"length", nullptr, nullptr, nullptr, PowerWriterArgKind::IntegerAuto, nullptr, true},
    {"no-repeated-start", nullptr, nullptr, nullptr, PowerWriterArgKind::Flag, nullptr,
     false},
    {"clock", nullptr, nullptr, nullptr, PowerWriterArgKind::IntegerAuto, nullptr, false},
    {"timeout", nullptr, nullptr, nullptr, PowerWriterArgKind::IntegerAuto, nullptr, false},
    {"index", nullptr, nullptr, nullptr, PowerWriterArgKind::IntegerAuto, nullptr, false},
    {"output", "-o", nullptr, nullptr, PowerWriterArgKind::Text, nullptr, false},
};
static const PowerWriterOptionSpec g_powerwriter_target_checksum_options[] = {
    {"timeout", nullptr, nullptr, nullptr, PowerWriterArgKind::IntegerAuto, nullptr, false},
    {"index", nullptr, nullptr, nullptr, PowerWriterArgKind::IntegerAuto, nullptr, false},
};
static const PowerWriterOptionSpec g_powerwriter_target_action_common_options[] = {
    {"timeout", nullptr, nullptr, nullptr, PowerWriterArgKind::IntegerAuto, nullptr, false},
    {"index", nullptr, nullptr, nullptr, PowerWriterArgKind::IntegerAuto, nullptr, false},
};
static const PowerWriterOptionSpec g_powerwriter_enter_test_mode_options[] = {
    {"timeout", nullptr, nullptr, nullptr, PowerWriterArgKind::IntegerAuto, nullptr, false},
    {"index", nullptr, nullptr, nullptr, PowerWriterArgKind::IntegerAuto, nullptr, false},
    {"mode", nullptr, nullptr, nullptr, PowerWriterArgKind::IntegerAuto, nullptr, false},
};
static const PowerWriterOptionSpec g_powerwriter_bus_recover_options[] = {
    {"timeout", nullptr, nullptr, nullptr, PowerWriterArgKind::IntegerAuto, nullptr, false},
    {"index", nullptr, nullptr, nullptr, PowerWriterArgKind::IntegerAuto, nullptr, false},
    {"bus", nullptr, nullptr, nullptr, PowerWriterArgKind::IntegerAuto, nullptr, false},
    {"scl-pulses", nullptr, nullptr, nullptr, PowerWriterArgKind::IntegerAuto, nullptr, false},
};
static const PowerWriterOptionSpec g_powerwriter_erase_options[] = {
    {"timeout", nullptr, nullptr, nullptr, PowerWriterArgKind::IntegerBase10, nullptr, false},
    {"yes", "-y", nullptr, nullptr, PowerWriterArgKind::Flag, nullptr, false},
};
static const PowerWriterOptionSpec g_powerwriter_ob_read_options[] = {
    {"output", "-o", nullptr, nullptr, PowerWriterArgKind::Text, nullptr, false},
};
static const PowerWriterOptionSpec g_powerwriter_ob_write_options[] = {
    {"timeout", nullptr, nullptr, nullptr, PowerWriterArgKind::IntegerBase10, nullptr, false},
    {"yes", "-y", nullptr, nullptr, PowerWriterArgKind::Flag, nullptr, false},
};
static const PowerWriterOptionSpec g_powerwriter_reset_options[] = {
    {"type", nullptr, nullptr, nullptr, PowerWriterArgKind::Text, nullptr, false},
};
static const PowerWriterOptionSpec g_powerwriter_project_load_options[] = {
    {"name", nullptr, nullptr, nullptr, PowerWriterArgKind::Text, nullptr, false},
    {"password", nullptr, nullptr, nullptr, PowerWriterArgKind::Text, nullptr, false},
    {"name-encoding", nullptr, nullptr, nullptr, PowerWriterArgKind::Text,
     g_powerwriter_choices_encoding, false},
    {"yes", "-y", nullptr, nullptr, PowerWriterArgKind::Flag, nullptr, false},
};
static const PowerWriterOptionSpec g_powerwriter_yes_options[] = {
    {"yes", "-y", nullptr, nullptr, PowerWriterArgKind::Flag, nullptr, false},
};
static const PowerWriterOptionSpec g_powerwriter_barcode_options[] = {
    {"code", nullptr, nullptr, nullptr, PowerWriterArgKind::Text, nullptr, false},
    {"image", nullptr, nullptr, nullptr, PowerWriterArgKind::Text, nullptr, false},
    {"type", nullptr, nullptr, "type", PowerWriterArgKind::BarcodeType, nullptr, false},
    {"program", nullptr, nullptr, nullptr, PowerWriterArgKind::BarcodeProgram, nullptr, false},
    {"address", nullptr, nullptr, nullptr, PowerWriterArgKind::IntegerAuto, nullptr, true},
    {"align", nullptr, nullptr, nullptr, PowerWriterArgKind::Flag, nullptr, false},
    {"align-to", nullptr, nullptr, nullptr, PowerWriterArgKind::IntegerBase10, nullptr, false},
    {"padding", nullptr, nullptr, nullptr, PowerWriterArgKind::IntegerAuto, nullptr, false},
    {"yes", "-y", nullptr, nullptr, PowerWriterArgKind::Flag, nullptr, false},
};
static const PowerWriterOptionSpec g_powerwriter_project_switch_options[] = {
    {"password", nullptr, nullptr, nullptr, PowerWriterArgKind::Text, nullptr, false},
    {"reload", nullptr, nullptr, nullptr, PowerWriterArgKind::Flag, nullptr, false},
    {"name-encoding", nullptr, nullptr, nullptr, PowerWriterArgKind::Text,
     g_powerwriter_choices_encoding, false},
};
static const PowerWriterOptionSpec g_powerwriter_broadcast_options[] = {
    {"hex", nullptr, nullptr, nullptr, PowerWriterArgKind::Flag, nullptr, false},
    {"dir", nullptr, nullptr, nullptr, PowerWriterArgKind::Text,
     g_powerwriter_choices_direction, false},
    {"keep-frame", nullptr, nullptr, nullptr, PowerWriterArgKind::Flag, nullptr, false},
    {"wait-rsp", nullptr, nullptr, nullptr, PowerWriterArgKind::Flag, nullptr, false},
    {"timeout", nullptr, nullptr, nullptr, PowerWriterArgKind::IntegerBase10, nullptr, false},
};
static const PowerWriterOptionSpec g_powerwriter_timeout_options[] = {
    {"timeout", nullptr, nullptr, nullptr, PowerWriterArgKind::IntegerBase10, nullptr, false},
};
static const PowerWriterOptionSpec g_powerwriter_benchmark_options[] = {
    {"destructive", nullptr, nullptr, nullptr, PowerWriterArgKind::Flag, nullptr, false},
    {"yes", "-y", nullptr, nullptr, PowerWriterArgKind::Flag, nullptr, false},
    {"project", nullptr, nullptr, nullptr, PowerWriterArgKind::Text, nullptr, false},
    {"project-name", nullptr, nullptr, nullptr, PowerWriterArgKind::Text, nullptr, false},
};

static const PowerWriterPositionalSpec g_powerwriter_baudrate_positionals[] = {
    {"baudrate", PowerWriterArgKind::IntegerBase10},
};
static const PowerWriterPositionalSpec g_powerwriter_read_positionals[] = {
    {"address", PowerWriterArgKind::IntegerAuto},
    {"size", PowerWriterArgKind::IntegerAuto},
};
static const PowerWriterPositionalSpec g_powerwriter_write_positionals[] = {
    {"address", PowerWriterArgKind::IntegerAuto},
    {"file", PowerWriterArgKind::Text},
};
static const PowerWriterPositionalSpec g_powerwriter_write_prepare_positionals[] = {
    {"total", PowerWriterArgKind::IntegerAuto},
};
static const PowerWriterPositionalSpec g_powerwriter_erase_sector_positionals[] = {
    {"address", PowerWriterArgKind::IntegerAuto},
    {"size", PowerWriterArgKind::IntegerAuto},
};
static const PowerWriterPositionalSpec g_powerwriter_project_load_positionals[] = {
    {"file", PowerWriterArgKind::Text},
};
static const PowerWriterPositionalSpec g_powerwriter_project_switch_positionals[] = {
    {"name", PowerWriterArgKind::Text},
};
static const PowerWriterPositionalSpec g_powerwriter_broadcast_positionals[] = {
    {"data", PowerWriterArgKind::Text},
};

#define POWERWRITER_OPTIONS(table) table, sizeof(table) / sizeof(table[0])
#define POWERWRITER_POSITIONALS(table) table, sizeof(table) / sizeof(table[0])

static const PowerWriterCommandSpec g_powerwriter_command_specs[] = {
    {"list", POWERWRITER_OPTIONS(g_powerwriter_list_options), nullptr, 0, false, false},
    {"doctor", nullptr, 0, nullptr, 0, false, false},
    {"about", nullptr, 0, nullptr, 0, false, false},
    {"guide", nullptr, 0, nullptr, 0, false, false},
    {"info", POWERWRITER_OPTIONS(g_powerwriter_info_options), nullptr, 0, false, false},
    {"config-get", nullptr, 0, nullptr, 0, false, false},
    {"config-set", POWERWRITER_OPTIONS(g_powerwriter_config_set_options), nullptr, 0, false,
     false},
    {"set-baud", nullptr, 0, POWERWRITER_POSITIONALS(g_powerwriter_baudrate_positionals),
     false, false},
    {"connect", nullptr, 0, nullptr, 0, false, false},
    {"status", nullptr, 0, nullptr, 0, false, false},
    {"id", nullptr, 0, nullptr, 0, false, false},
    {"read", POWERWRITER_OPTIONS(g_powerwriter_read_options),
     POWERWRITER_POSITIONALS(g_powerwriter_read_positionals), false, false},
    {"write", POWERWRITER_OPTIONS(g_powerwriter_write_options),
     POWERWRITER_POSITIONALS(g_powerwriter_write_positionals), false, false},
    {"i2c-write", POWERWRITER_OPTIONS(g_powerwriter_i2c_write_options), nullptr, 0, false,
     true},
    {"i2c-read", POWERWRITER_OPTIONS(g_powerwriter_i2c_read_options), nullptr, 0, false,
     false},
    {"target-checksum", POWERWRITER_OPTIONS(g_powerwriter_target_checksum_options), nullptr,
     0, false, false},
    {"power-on-reset", POWERWRITER_OPTIONS(g_powerwriter_target_action_common_options),
     nullptr, 0, false, false},
    {"enter-test-mode", POWERWRITER_OPTIONS(g_powerwriter_enter_test_mode_options), nullptr,
     0, false, false},
    {"bus-recover", POWERWRITER_OPTIONS(g_powerwriter_bus_recover_options), nullptr, 0, false,
     false},
    {"write-prepare", nullptr, 0,
     POWERWRITER_POSITIONALS(g_powerwriter_write_prepare_positionals), false, false},
    {"erase", POWERWRITER_OPTIONS(g_powerwriter_erase_options), nullptr, 0, false, false},
    {"erase-sector", POWERWRITER_OPTIONS(g_powerwriter_erase_options),
     POWERWRITER_POSITIONALS(g_powerwriter_erase_sector_positionals), false, false},
    {"ob-read", POWERWRITER_OPTIONS(g_powerwriter_ob_read_options), nullptr, 0, false,
     false},
    {"ob-write-vendor", POWERWRITER_OPTIONS(g_powerwriter_ob_write_options), nullptr, 0,
     false, false},
    {"ob-write-user", POWERWRITER_OPTIONS(g_powerwriter_ob_write_options), nullptr, 0, false,
     false},
    {"reset", POWERWRITER_OPTIONS(g_powerwriter_reset_options), nullptr, 0, false, false},
    {"project-info", nullptr, 0, nullptr, 0, false, false},
    {"project-load", POWERWRITER_OPTIONS(g_powerwriter_project_load_options),
     POWERWRITER_POSITIONALS(g_powerwriter_project_load_positionals), false, false},
    {"project-disable", POWERWRITER_OPTIONS(g_powerwriter_yes_options), nullptr, 0, false,
     false},
    {"offline-start", POWERWRITER_OPTIONS(g_powerwriter_yes_options), nullptr, 0, false,
     false},
    {"offline-start-with-barcode", POWERWRITER_OPTIONS(g_powerwriter_barcode_options), nullptr,
     0, true, false},
    {"offline-status", nullptr, 0, nullptr, 0, false, false},
    {"project-switch", POWERWRITER_OPTIONS(g_powerwriter_project_switch_options),
     POWERWRITER_POSITIONALS(g_powerwriter_project_switch_positionals), false, false},
    {"broadcast", POWERWRITER_OPTIONS(g_powerwriter_broadcast_options),
     POWERWRITER_POSITIONALS(g_powerwriter_broadcast_positionals), false, false},
    {"factory-sram", POWERWRITER_OPTIONS(g_powerwriter_timeout_options), nullptr, 0, false,
     false},
    {"factory-flash", POWERWRITER_OPTIONS(g_powerwriter_timeout_options), nullptr, 0, false,
     false},
    {"benchmark", POWERWRITER_OPTIONS(g_powerwriter_benchmark_options), nullptr, 0, false,
     false},
};

static const char* const g_powerwriter_command_choices[] = {
    "list", "doctor", "about", "guide", "info", "config-get", "config-set",
    "set-baud", "connect", "status", "id", "read", "write", "i2c-write",
    "i2c-read", "target-checksum", "power-on-reset", "enter-test-mode",
    "bus-recover", "write-prepare", "erase", "erase-sector", "ob-read",
    "ob-write-vendor", "ob-write-user", "reset", "project-info", "project-load",
    "project-disable", "offline-start", "offline-start-with-barcode",
    "barcode-start", "offline-status", "project-switch", "broadcast",
    "factory-sram", "factory-flash", "benchmark", "extension", nullptr,
};

static const char* const g_powerwriter_extension_commands[] = {
    "i2c-write", "i2c-read", "target-checksum", "power-on-reset",
    "enter-test-mode", "bus-recover", "offline-start-with-barcode",
    "barcode-start", nullptr,
};

static bool powerwriter_is_extension_command(const std::string& name)
{
    for (size_t index = 0; g_powerwriter_extension_commands[index]; ++index) {
        if (name == g_powerwriter_extension_commands[index]) {
            return true;
        }
    }
    return false;
}

static const PowerWriterCommandSpec* powerwriter_command_spec(const std::string& name)
{
    for (const auto& spec : g_powerwriter_command_specs) {
        if (name == spec.name) {
            return &spec;
        }
    }
    if (name == "barcode-start") {
        for (const auto& spec : g_powerwriter_command_specs) {
            if (strcmp(spec.name, "offline-start-with-barcode") == 0) {
                return &spec;
            }
        }
    }
    return nullptr;
}

static bool powerwriter_is_negative_number(const std::string& text)
{
    if (text.size() < 2 || text[0] != '-') {
        return false;
    }
    size_t index = 1;
    bool digits = false;
    while (index < text.size() && isdigit((unsigned char)text[index])) {
        digits = true;
        ++index;
    }
    if (index == text.size()) {
        return digits;
    }
    if (text[index] != '.') {
        return false;
    }
    ++index;
    bool fraction = false;
    while (index < text.size() && isdigit((unsigned char)text[index])) {
        fraction = true;
        ++index;
    }
    return fraction && index == text.size();
}

static std::string powerwriter_trim(const std::string& text)
{
    size_t begin = 0;
    size_t end = text.size();
    while (begin < end && isspace((unsigned char)text[begin])) {
        ++begin;
    }
    while (end > begin && isspace((unsigned char)text[end - 1])) {
        --end;
    }
    return text.substr(begin, end - begin);
}

/** @brief Map Unicode decimal digits to ASCII so int(text, 0) syntax matches Python. */
static std::string powerwriter_normalize_decimal_digits(const std::string& input)
{
    static const unsigned starts[] = {
        0x0660, 0x06F0, 0x07C0, 0x0966, 0x09E6, 0x0A66, 0x0AE6, 0x0B66,
        0x0BE6, 0x0C66, 0x0CE6, 0x0D66, 0x0DE6, 0x0E50, 0x0ED0, 0x0F20,
        0x1040, 0x1090, 0x17E0, 0x1810, 0x1946, 0x19D0, 0x1A80, 0x1A90,
        0x1B50, 0x1BB0, 0x1C40, 0x1C50, 0xA620, 0xA8D0, 0xA900, 0xA9D0,
        0xA9F0, 0xAA50, 0xABF0, 0xFF10, 0x104A0, 0x10D30, 0x11066, 0x110F0,
        0x11136, 0x111D0, 0x112F0, 0x11450, 0x114D0, 0x11650, 0x116C0, 0x11730,
        0x118E0, 0x11950, 0x11C50, 0x11D50, 0x11DA0, 0x16A60, 0x16AC0, 0x16B50,
        0x1D7CE, 0x1D7D8, 0x1D7E2, 0x1D7EC, 0x1D7F6, 0x1E140, 0x1E2F0, 0x1E4F0,
        0x1E950, 0x1FBF0,
    };
    std::string output;
    output.reserve(input.size());
    for (size_t index = 0; index < input.size();) {
        unsigned char first = (unsigned char)input[index];
        unsigned code = 0;
        size_t length = 0;
        if (first < 0x80U) {
            code = first;
            length = 1;
        } else if ((first & 0xE0U) == 0xC0U && index + 1 < input.size() &&
                   ((unsigned char)input[index + 1] & 0xC0U) == 0x80U) {
            code = ((first & 0x1FU) << 6) |
                   ((unsigned char)input[index + 1] & 0x3FU);
            length = 2;
        } else if ((first & 0xF0U) == 0xE0U && index + 2 < input.size() &&
                   ((unsigned char)input[index + 1] & 0xC0U) == 0x80U &&
                   ((unsigned char)input[index + 2] & 0xC0U) == 0x80U) {
            code = ((first & 0x0FU) << 12) |
                   (((unsigned char)input[index + 1] & 0x3FU) << 6) |
                   ((unsigned char)input[index + 2] & 0x3FU);
            length = 3;
        } else if ((first & 0xF8U) == 0xF0U && index + 3 < input.size() &&
                   ((unsigned char)input[index + 1] & 0xC0U) == 0x80U &&
                   ((unsigned char)input[index + 2] & 0xC0U) == 0x80U &&
                   ((unsigned char)input[index + 3] & 0xC0U) == 0x80U) {
            code = ((first & 0x07U) << 18) |
                   (((unsigned char)input[index + 1] & 0x3FU) << 12) |
                   (((unsigned char)input[index + 2] & 0x3FU) << 6) |
                   ((unsigned char)input[index + 3] & 0x3FU);
            length = 4;
        } else {
            output += (char)first;
            ++index;
            continue;
        }
        bool mapped = false;
        for (unsigned start : starts) {
            if (code >= start && code < start + 10U) {
                output += (char)('0' + (code - start));
                mapped = true;
                break;
            }
        }
        if (!mapped) {
            output.append(input, index, length);
        }
        index += length;
    }
    return output;
}

/** @brief Parse an integer with Python int()/int(text, 0) syntax and range rules. */
static bool powerwriter_python_integer(const std::string& input, int base, bool allow_sign,
                                       int64_t& value)
{
    std::string text = powerwriter_normalize_decimal_digits(powerwriter_trim(input));
    if (text.empty()) {
        return false;
    }
    size_t index = 0;
    bool negative = false;
    if (allow_sign && (text[index] == '+' || text[index] == '-')) {
        negative = text[index] == '-';
        ++index;
    }
    int resolved_base = base == 0 ? 10 : base;
    if (base == 0) {
        if (index + 1 < text.size() && text[index] == '0') {
            char prefix = (char)tolower((unsigned char)text[index + 1]);
            if (prefix == 'x') {
                resolved_base = 16;
                index += 2;
            } else if (prefix == 'o') {
                resolved_base = 8;
                index += 2;
            } else if (prefix == 'b') {
                resolved_base = 2;
                index += 2;
            } else {
                // int("00", 0) is 0, but int("010", 0) is invalid: leading zeros
                // are accepted only when every remaining digit is zero.
                bool seen_digit = false;
                bool previous_underscore = false;
                for (size_t scan = index; scan < text.size(); ++scan) {
                    char ch = text[scan];
                    if (ch == '_') {
                        if (!seen_digit || previous_underscore) {
                            return false;
                        }
                        previous_underscore = true;
                        continue;
                    }
                    if (ch != '0') {
                        return false;
                    }
                    seen_digit = true;
                    previous_underscore = false;
                }
                if (!seen_digit || previous_underscore) {
                    return false;
                }
                value = 0;
                return true;
            }
        }
    }
    if (resolved_base == 10 && index + 1 < text.size() && text[index] == '0') {
        // Base 10 accepts leading zeros.
    }
    std::string digits;
    bool previous_underscore = false;
    for (; index < text.size(); ++index) {
        char ch = text[index];
        if (ch == '_') {
            if (digits.empty() || previous_underscore) {
                return false;
            }
            previous_underscore = true;
            continue;
        }
        int digit = -1;
        if (ch >= '0' && ch <= '9') {
            digit = ch - '0';
        } else if (ch >= 'a' && ch <= 'z') {
            digit = ch - 'a' + 10;
        } else if (ch >= 'A' && ch <= 'Z') {
            digit = ch - 'A' + 10;
        }
        if (digit < 0 || digit >= resolved_base) {
            return false;
        }
        digits += ch;
        previous_underscore = false;
    }
    if (digits.empty() || previous_underscore) {
        return false;
    }
    unsigned long long parsed = 0;
    for (char ch : digits) {
        int digit = -1;
        if (ch >= '0' && ch <= '9') {
            digit = ch - '0';
        } else if (ch >= 'a' && ch <= 'z') {
            digit = ch - 'a' + 10;
        } else {
            digit = ch - 'A' + 10;
        }
        parsed = parsed * (unsigned long long)resolved_base + (unsigned long long)digit;
    }
    value = (int64_t)parsed;
    if (negative) {
        value = -value;
    }
    return true;
}

static std::string powerwriter_option_display(const PowerWriterOptionSpec& option)
{
    std::string text;
    if (option.short_name) {
        text = option.short_name;
    }
    if (!text.empty()) {
        text += "/";
    }
    text += "--";
    text += option.name;
    if (option.alias_name) {
        text += "/--";
        text += option.alias_name;
    }
    return text;
}

static const char* powerwriter_option_destination(const PowerWriterOptionSpec& option)
{
    return option.destination ? option.destination : option.name;
}

static bool powerwriter_int_choice(const std::string& text, const char* const* choices)
{
    for (size_t index = 0; choices[index]; ++index) {
        if (text == choices[index]) {
            return true;
        }
    }
    return false;
}

static std::string powerwriter_text_choice_error(const std::string& option,
                                                 const std::string& value,
                                                 const char* const* choices)
{
    std::string text = "argument " + option + ": invalid choice: '" + value +
                       "' (choose from ";
    for (size_t index = 0; choices[index]; ++index) {
        if (index) {
            text += ", ";
        }
        text += "'";
        text += choices[index];
        text += "'";
    }
    text += ")";
    return text;
}

static std::string powerwriter_int_choice_error(const std::string& option,
                                                const std::string& value,
                                                const char* const* choices)
{
    std::string text = "argument " + option + ": invalid choice: " + value +
                       " (choose from ";
    for (size_t index = 0; choices[index]; ++index) {
        if (index) {
            text += ", ";
        }
        text += choices[index];
    }
    text += ")";
    return text;
}

/** @brief Parse a barcode value type name or numeric value (case-insensitive). */
static bool powerwriter_parse_barcode_type_value(const std::string& input, uint32_t& value,
                                                 std::string& error)
{
    std::string text = powerwriter_trim(input);
    std::string lowered;
    lowered.reserve(text.size());
    for (char ch : text) {
        lowered += (char)tolower((unsigned char)ch);
    }
    static const struct {
        const char* name;
        uint32_t value;
    } names[] = {
        {"string-little", 0}, {"string-big", 1},
        {"bcd8421-compressed-little", 2}, {"bcd8421-compressed-big", 3},
        {"bcd8421-uncompressed-little", 4}, {"bcd8421-uncompressed-big", 5},
        {"decimal-little", 6}, {"decimal-big", 7},
        {"hexadecimal-little", 8}, {"hexadecimal-big", 9},
        {"four-char-big", 10},
    };
    for (const auto& entry : names) {
        if (lowered == entry.name) {
            value = entry.value;
            return true;
        }
    }
    int64_t parsed = 0;
    if (!powerwriter_python_integer(text, 0, true, parsed)) {
        error = "invalid barcode type '" + input +
                "'; use bcd8421-compressed-big, bcd8421-compressed-little, "
                "bcd8421-uncompressed-big, bcd8421-uncompressed-little, decimal-big, "
                "decimal-little, four-char-big, hexadecimal-big, hexadecimal-little, "
                "string-big, string-little or a numeric value";
        return false;
    }
    if (parsed < 0 || parsed > 0xFFFFFFFFLL) {
        error = "barcode type must be 0..0xFFFFFFFF";
        return false;
    }
    value = (uint32_t)parsed;
    return true;
}

/** @brief Parse a barcode programming mode name or numeric value (case-insensitive). */
static bool powerwriter_parse_barcode_program_value(const std::string& input, uint32_t& value,
                                                    std::string& error)
{
    std::string text = powerwriter_trim(input);
    std::string lowered;
    lowered.reserve(text.size());
    for (char ch : text) {
        lowered += (char)tolower((unsigned char)ch);
    }
    if (lowered == "program-only") {
        value = 0;
        return true;
    }
    if (lowered == "with-offline") {
        value = 1;
        return true;
    }
    int64_t parsed = 0;
    if (!powerwriter_python_integer(text, 0, true, parsed)) {
        error = "invalid barcode program type '" + input +
                "'; use program-only, with-offline or a numeric value";
        return false;
    }
    if (parsed < 0 || parsed > 0xFFFFFFFFLL) {
        error = "barcode program type must be 0..0xFFFFFFFF";
        return false;
    }
    value = (uint32_t)parsed;
    return true;
}

/** @brief Print a debug/info/warning/error log line honoring --debug and --quiet. */
static void powerwriter_log(const CliOptions& options, const char* level,
                            const std::string& message)
{
    if (strcmp(level, "debug") == 0 && !options.debug) {
        return;
    }
    if (strcmp(level, "info") == 0 && options.quiet) {
        return;
    }
    const char* prefix = "";
    if (strcmp(level, "debug") == 0) {
        prefix = "[Debug]";
    } else if (strcmp(level, "info") == 0) {
        prefix = "[Info]";
    } else if (strcmp(level, "warn") == 0) {
        prefix = "[Warning]";
    } else if (strcmp(level, "error") == 0) {
        prefix = "[Error]";
    }
    fprintf(stderr, "%s %s\n", prefix, message.c_str());
}

/** @brief Return the file size; false when the file cannot be opened. */
static bool powerwriter_file_size(const std::string& path, unsigned long long& size)
{
#if defined(_WIN32)
    std::ifstream stream(powerwriter_utf8_path(path).c_str(),
                         std::ios::binary | std::ios::ate);
#else
    std::ifstream stream(path, std::ios::binary | std::ios::ate);
#endif
    if (!stream) {
        return false;
    }
    std::streamoff end = stream.tellg();
    if (end < 0) {
        return false;
    }
    size = (unsigned long long)end;
    return true;
}

/** @brief Validate a JSON document; 0 valid object, 1 syntax error, 2 not an object. */
static int powerwriter_json_document(const std::string& text)
{
    PowerWriterJsonValue value;
    if (!PowerWriterJsonParser(text).parse(value)) {
        return 1;
    }
    return value.type == PowerWriterJsonValue::Object ? 0 : 2;
}

/** @brief Run the argument/file/confirmation checks Python performs before opening. */
static int powerwriter_precheck_command(CliOptions& options)
{
    const std::string& command = options.command;
    if (command == "i2c-write") {
        int result = powerwriter_i2c_prepare_write(options);
        if (result >= 0) {
            return result;
        }
    }
    if (command == "i2c-read") {
        int result = powerwriter_i2c_prepare_read(options);
        if (result >= 0) {
            return result;
        }
    }
    if (command == "target-checksum") {
        int result = powerwriter_checksum_prepare(options);
        if (result >= 0) {
            return result;
        }
    }
    if (command == "power-on-reset" || command == "enter-test-mode" ||
        command == "bus-recover") {
        int result = powerwriter_action_prepare(command, options);
        if (result >= 0) {
            return result;
        }
    }
    if (command == "read") {
        int64_t size = 0;
        if (options.positional.size() >= 2) {
            powerwriter_parse_int64(options.positional[1], size);
        }
        if (size <= 0) {
            fprintf(stderr, "Read length must be greater than 0\n");
            return 1;
        }
    }
    if (command == "write") {
        if (options.positional.size() >= 2) {
            const std::string& path = options.positional[1];
            unsigned long long size = 0;
            if (!powerwriter_file_size(path, size)) {
                fprintf(stderr, "File not found: %s\n", path.c_str());
                return 1;
            }
            if (size == 0) {
                fprintf(stderr, "File is empty: %s\n", path.c_str());
                return 1;
            }
            uint32_t address = 0;
            powerwriter_parse_integer(options.positional[0], address);
            char message[192];
            snprintf(message, sizeof(message),
                     "This will write %llu bytes to address %u and modify target chip data. "
                     "Continue?",
                     size, (unsigned int)address);
            if (!powerwriter_confirm(options, message)) {
                return 1;
            }
        }
    }
    if (command == "erase") {
        if (!powerwriter_confirm(options,
                                 "This will perform a full-chip erase of the target chip. "
                                 "Continue?")) {
            return 1;
        }
    }
    if (command == "erase-sector") {
        uint32_t address = 0;
        uint32_t size = 0;
        if (options.positional.size() >= 2) {
            powerwriter_parse_integer(options.positional[0], address);
            powerwriter_parse_integer(options.positional[1], size);
        }
        char message[192];
        snprintf(message, sizeof(message),
                 "This will erase the sector(s) covering 0x%X bytes starting at target "
                 "address 0x%08X. Continue?",
                 (unsigned int)size, (unsigned int)address);
        if (!powerwriter_confirm(options, message)) {
            return 1;
        }
    }
    if (command == "ob-write-vendor") {
        if (!powerwriter_confirm(options,
                                 "This will write the vendor default OptionByte. Continue?")) {
            return 1;
        }
    }
    if (command == "ob-write-user") {
        if (!powerwriter_confirm(options, "This will write the user OptionByte. Continue?")) {
            return 1;
        }
    }
    if (command == "reset") {
        std::string text = powerwriter_value(options, "type", "hw-core-reset");
        int reset_type = 3;
        if (!powerwriter_parse_reset_type(text, reset_type)) {
            fprintf(stderr, "Invalid reset type: %s\n", text.c_str());
            return 1;
        }
    }
    if (command == "project-load") {
        if (!options.positional.empty()) {
            const std::string& path = options.positional[0];
            unsigned long long size = 0;
            if (!powerwriter_file_size(path, size)) {
                fprintf(stderr, "File not found: %s\n", path.c_str());
                return 1;
            }
            std::string name = powerwriter_value(options, "name",
                                                 powerwriter_basename(path));
            char message[256];
            snprintf(message, sizeof(message),
                     "This will load project %s (%llu bytes) into the writer. Continue?",
                     name.c_str(), size);
            if (!powerwriter_confirm(options, message)) {
                return 1;
            }
        }
    }
    if (command == "project-disable") {
        if (!powerwriter_confirm(options,
                                 "This will disable the offline project in the writer. "
                                 "Continue?")) {
            return 1;
        }
    }
    if (command == "offline-start") {
        if (!powerwriter_confirm(options,
                                 "This will start offline programming (erasing/writing the "
                                 "target chip). Continue?")) {
            return 1;
        }
    }
    if (command == "setcfg") {
        std::string path = powerwriter_value(options, "file");
        if (path.empty()) {
            fprintf(stderr, "-setcfg requires -f config file\n");
            return 1;
        }
        std::vector<uint8_t> raw;
        if (!powerwriter_read_file(path, raw)) {
            fprintf(stderr, "Config file not found: %s\n", path.c_str());
            return 1;
        }
        std::string text(raw.begin(), raw.end());
        int json_status = powerwriter_json_document(text);
        if (json_status == 1) {
            fprintf(stderr, "Failed to read config JSON: invalid JSON document\n");
            return 1;
        }
        if (json_status == 2) {
            fprintf(stderr,
                    "Failed to read config JSON: top-level value must be an object\n");
            return 1;
        }
    }
    if (command == "offline-start-with-barcode") {
        if (options.values.count("image")) {
            fprintf(stderr, "Failed to decode barcode image: --image is only supported by "
                            "the Python CLI\n");
            return 1;
        }
        std::string code = powerwriter_value(options, "code");
        if (code.empty()) {
            fprintf(stderr, "Barcode value is empty\n");
            return 1;
        }
        uint32_t address = 0;
        int64_t raw_address = 0;
        bool valid_address =
            powerwriter_value_int64(options, "address", raw_address) &&
            raw_address >= 0 && raw_address <= 0xFFFFFFFFLL;
        if (valid_address) {
            address = (uint32_t)raw_address;
        }
        if (valid_address && address >= 0x08000000 && address < 0x08000100) {
            fprintf(stderr,
                    "[Warning] Barcode address 0x%08X is inside the interrupt vector table; "
                    "writing there will corrupt the firmware.\n",
                    (unsigned int)address);
        }
        std::string display = code.size() <= 64 ? code : code.substr(0, 61) + "...";
        char message[256];
        snprintf(message, sizeof(message),
                 "This will start offline programming with barcode '%s' at 0x%08X "
                 "(erasing/writing the target chip). Continue?",
                 display.c_str(), (unsigned int)address);
        if (!powerwriter_confirm(options, message)) {
            return 1;
        }
    }
    if (command == "broadcast" && powerwriter_value_bool(options, "hex", false) &&
        !options.positional.empty()) {
        std::vector<uint8_t> data;
        std::string error;
        if (!powerwriter_hex_payload(options.positional[0], data, error)) {
            fprintf(stderr, "Invalid hexadecimal data format: %s\n", error.c_str());
            return 1;
        }
    }
    if (command == "benchmark" &&
        powerwriter_value_bool(options, "destructive", false)) {
        if (!powerwriter_confirm(options,
                                 "This will run the full workflow: erase and write target "
                                 "Flash, write OptionByte, and load the offline project. "
                                 "Target chip data will be lost. Continue?")) {
            return 1;
        }
    }
    return -1;
}

/** @brief Format one serial port like the Python SerialPortInfo.__str__. */
static std::string powerwriter_port_item_text(const SerialPortItem& item)
{
    std::string text = item.device;
    if (!item.description.empty()) {
        text += " - " + item.description;
    }
    if (!item.vid_pid.empty()) {
        text += " - VID:PID=" + item.vid_pid;
    }
    if (item.is_powerwriter) {
        text += " - [PowerWriter]";
    }
    return text;
}

/** @brief Automatic port selection with the Python choose_port() messages and exits. */
static int powerwriter_choose_port(const CliOptions& options, std::string& port)
{
    if (!options.port.empty()) {
        port = options.port;
        return -1;
    }
    auto ports = powerwriter_list_ports();
    if (ports.empty()) {
        fprintf(stderr,
                "No serial port available; connect a device and specify one with --port\n");
        return 1;
    }
    std::vector<SerialPortItem> matched;
    for (const auto& item : ports) {
        if (item.is_powerwriter) {
            matched.push_back(item);
        }
    }
    if (matched.size() == 1) {
        port = matched[0].device;
        return -1;
    }
    if (matched.empty() && ports.size() == 1) {
        port = ports[0].device;
        return -1;
    }
    if (matched.size() > 1) {
        fprintf(stderr, "Multiple PowerWriter devices found; specify one with --port:\n");
    } else {
        fprintf(stderr, "No PowerWriter detected automatically; specify one with --port:\n");
    }
    for (const auto& item : ports) {
        fprintf(stderr, "  %s\n", powerwriter_port_item_text(item).c_str());
    }
    return 2;
}

/** @brief Validate AES key/IV presence, pairing and encoding before connecting. */
static int powerwriter_validate_encryption(const CliOptions& options)
{
    if (options.encrypt_key.empty() && options.encrypt_iv.empty()) {
        return -1;
    }
    if (!options.encrypt) {
        fprintf(stderr, "AES key/IV require encrypted communication to be enabled\n");
        return 1;
    }
    if (options.encrypt_key.empty() || options.encrypt_iv.empty()) {
        fprintf(stderr, "AES key and IV must be provided together\n");
        return 1;
    }
    uint8_t material[16];
    if (!powerwriter_parse_aes_material(options.encrypt_key, material)) {
        fprintf(stderr,
                "AES key must contain exactly 32 hexadecimal digits (16 bytes)\n");
        return 1;
    }
    if (!powerwriter_parse_aes_material(options.encrypt_iv, material)) {
        fprintf(stderr, "AES IV must contain exactly 32 hexadecimal digits (16 bytes)\n");
        return 1;
    }
    return -1;
}

static int powerwriter_dispatch(CliOptions options)
{
    if (options.cpp_style) {
        return powerwriter_run_cpp(options);
    }
    const std::string& command = options.command;
    if (command == "list") {
        return command_list(options);
    }
    if (command == "about") {
        return command_about(options);
    }
    if (command == "guide") {
        return command_guide(options);
    }
    if (command == "doctor") {
        return command_doctor(options);
    }

    int exit_code = powerwriter_precheck_command(options);
    if (exit_code >= 0) {
        return exit_code;
    }
    std::string port;
    exit_code = powerwriter_choose_port(options, port);
    if (exit_code >= 0) {
        return exit_code;
    }
    options.port = port;
    exit_code = powerwriter_validate_encryption(options);
    if (exit_code >= 0) {
        return exit_code;
    }

    PowerWriterDevice device;
    std::string error;
    if (!device.open(options, error)) {
        fprintf(stderr, "Failed to connect to %s: %s\n", options.port.c_str(),
                error.c_str());
        return 1;
    }
    std::string opened;
    if (options.port.rfind("tcp://", 0) == 0) {
        opened = "tcp " + options.port.substr(6);
    } else {
        opened = "serial port " + options.port + " @ " +
                 std::to_string(options.baudrate);
    }
    powerwriter_log(options, "info", "Opened " + opened + " (C library: built-in)");

    if (command == "info") return command_info(options, device);
    if (command == "benchmark") return command_benchmark(options, device);
    if (command == "config-get") return command_config_get(options, device);
    if (command == "config-set") return command_config_set(options, device);
    if (command == "setcfg") return command_setcfg_json(options, device);
    if (command == "set-baud") return command_set_baud(options, device);
    if (command == "connect") return command_connect(options, device);
    if (command == "status") return command_status(options, device);
    if (command == "id") return command_id(options, device);
    if (command == "read") return command_read(options, device);
    if (command == "write") return command_write(options, device);
    if (command == "i2c-write") return command_i2c_write(options, device);
    if (command == "i2c-read") return command_i2c_read(options, device);
    if (command == "target-checksum")
        return command_target_checksum(options, device);
    if (command == "power-on-reset")
        return command_power_on_reset(options, device);
    if (command == "enter-test-mode")
        return command_enter_test_mode(options, device);
    if (command == "bus-recover")
        return command_bus_recover(options, device);
    if (command == "write-prepare") return command_write_prepare(options, device);
    if (command == "erase") return command_erase(options, device);
    if (command == "erase-sector") return command_erase_sector(options, device);
    if (command == "ob-read") return command_ob_read(options, device);
    if (command == "ob-write-vendor") return command_ob_write_vendor(options, device);
    if (command == "ob-write-user") return command_ob_write_user(options, device);
    if (command == "reset") return command_reset(options, device);
    if (command == "project-info") return command_project_info(options, device);
    if (command == "project-load") return command_project_load(options, device);
    if (command == "project-disable") return command_project_disable(options, device);
    if (command == "offline-start") return command_offline_start(options, device);
    if (command == "offline-start-with-barcode" || command == "barcode-start")
        return command_offline_start_with_barcode(options, device);
    if (command == "offline-status") return command_offline_status(options, device);
    if (command == "project-switch") return command_project_switch(options, device);
    if (command == "broadcast") return command_broadcast(options, device);
    if (command == "factory-sram" || command == "factory-flash") {
        CliOptions adjusted = options;
        adjusted.values["which"] = command == "factory-sram" ? "sram" : "flash";
        return command_factory(adjusted, device);
    }
    fprintf(stderr, "Unknown command: %s\n", command.c_str());
    return 2;
}

static CliOptions powerwriter_cpp_options(const CliOptions& base, const std::string& command)
{
    CliOptions options = base;
    options.cpp_style = false;
    options.command = command;
    return options;
}

static std::string powerwriter_cpp_value(const CliOptions& options, const std::string& key,
                                         const std::string& fallback = std::string())
{
    auto found = options.values.find(key);
    return found == options.values.end() ? fallback : found->second;
}

static bool powerwriter_cpp_int(const CliOptions& options, const std::string& key,
                                uint32_t fallback, uint32_t& value,
                                const char* display = nullptr)
{
    auto found = options.values.find(key);
    if (found == options.values.end() || found->second.empty()) {
        value = fallback;
        return true;
    }
    int64_t parsed = 0;
    if (!powerwriter_python_integer(found->second, 0, true, parsed)) {
        fprintf(stderr, "Parameter -%s is not a valid number: %s\n",
                display ? display : key.c_str(), found->second.c_str());
        return false;
    }
    value = (uint32_t)parsed;
    return true;
}

static bool powerwriter_cpp_int64(const CliOptions& options, const std::string& key,
                                  int64_t fallback, int64_t& value,
                                  const char* display = nullptr)
{
    auto found = options.values.find(key);
    if (found == options.values.end() || found->second.empty()) {
        value = fallback;
        return true;
    }
    if (!powerwriter_python_integer(found->second, 0, true, value)) {
        fprintf(stderr, "Parameter -%s is not a valid number: %s\n",
                display ? display : key.c_str(), found->second.c_str());
        return false;
    }
    return true;
}

static bool powerwriter_broadcast_file_data(const std::string& path, std::string& text,
                                            bool& is_hex)
{
    std::vector<uint8_t> data;
    if (!powerwriter_read_file(path, data)) {
        fprintf(stderr, "Broadcast file not found: %s\n", path.c_str());
        return false;
    }
    std::string extension;
    size_t dot = path.find_last_of('.');
    if (dot != std::string::npos) {
        extension = path.substr(dot);
    }
    std::transform(extension.begin(), extension.end(), extension.begin(),
                   [](unsigned char ch) { return (char)tolower(ch); });
    text.clear();
    if (extension == ".bin") {
        is_hex = true;
        static const char* digits = "0123456789abcdef";
        text.reserve(data.size() * 2);
        for (uint8_t byte : data) {
            text += digits[byte >> 4];
            text += digits[byte & 0x0F];
        }
    } else {
        is_hex = false;
        text.assign(data.begin(), data.end());
    }
    return true;
}

static int powerwriter_run_cpp(const CliOptions& options)
{
    const std::string& flag = options.command;
    CliOptions adjusted = options;
    adjusted.assume_yes = true;

    auto take = [&](const std::string& name, const std::string& target) {
        auto found = adjusted.values.find(name);
        if (found != adjusted.values.end()) {
            adjusted.values[target] = found->second;
            adjusted.values.erase(found);
        }
    };
    take("addr", "address");
    take("s", "size");
    take("t", "timeout");
    take("f", "file");
    take("pwd", "password");
    take("b", "baudrate");
    take("kf", "keep-frame");
    take("wtrsp", "wait-rsp");

    if (flag == "-h" || flag == "-help" || flag == "help") {
        printf("%s", g_powerwriter_cpp_help);
        return 0;
    }
    if (flag == "-info") {
        // -info maps to info with config disabled; a bare -config is ignored.
        adjusted.values.erase("config");
        return powerwriter_dispatch(powerwriter_cpp_options(adjusted, "info"));
    }
    if (flag == "-cfg") {
        return powerwriter_dispatch(powerwriter_cpp_options(adjusted, "config-get"));
    }
    if (flag == "-setcfg") {
        return powerwriter_dispatch(powerwriter_cpp_options(adjusted, "setcfg"));
    }
    if (flag == "-setbaud") {
        uint32_t baudrate = 9600;
        if (!powerwriter_cpp_int(adjusted, "baudrate", 9600, baudrate, "b")) {
            return 1;
        }
        adjusted.values["baudrate"] = std::to_string(baudrate);
        adjusted.positional = {std::to_string(baudrate)};
        return powerwriter_dispatch(powerwriter_cpp_options(adjusted, "set-baud"));
    }
    if (flag == "-connect") {
        return powerwriter_dispatch(powerwriter_cpp_options(adjusted, "connect"));
    }
    if (flag == "-status") {
        return powerwriter_dispatch(powerwriter_cpp_options(adjusted, "status"));
    }
    if (flag == "-cid") {
        return powerwriter_dispatch(powerwriter_cpp_options(adjusted, "id"));
    }
    if (flag == "-read") {
        int64_t address = 0;
        int64_t size = 0;
        if (!powerwriter_cpp_int64(adjusted, "address", 0, address, "addr") ||
            !powerwriter_cpp_int64(adjusted, "size", 0, size, "s")) {
            return 1;
        }
        if (size <= 0) {
            fprintf(stderr, "Read length must be greater than 0\n");
            return 1;
        }
        adjusted.positional = {std::to_string(address), std::to_string(size)};
        return powerwriter_dispatch(powerwriter_cpp_options(adjusted, "read"));
    }
    if (flag == "-erase") {
        uint32_t timeout = 10000;
        if (!powerwriter_cpp_int(adjusted, "timeout", 10000, timeout, "t")) {
            return 1;
        }
        adjusted.values["timeout"] = std::to_string(timeout);
        bool sector = adjusted.values.count("address") || adjusted.values.count("size");
        if (sector) {
            uint32_t address = 0;
            uint32_t size = 0;
            if (!powerwriter_cpp_int(adjusted, "address", 0, address, "addr") ||
                !powerwriter_cpp_int(adjusted, "size", 0, size, "s")) {
                return 1;
            }
            adjusted.positional = {std::to_string(address), std::to_string(size)};
            return powerwriter_dispatch(powerwriter_cpp_options(adjusted, "erase-sector"));
        }
        return powerwriter_dispatch(powerwriter_cpp_options(adjusted, "erase"));
    }
    if (flag == "-write") {
        std::string file = powerwriter_cpp_value(adjusted, "file");
        if (file.empty()) {
            fprintf(stderr, "-write requires -f file\n");
            return 1;
        }
        uint32_t address = 0;
        if (!powerwriter_cpp_int(adjusted, "address", 0, address, "addr")) {
            return 1;
        }
        adjusted.positional = {std::to_string(address), file};
        return powerwriter_dispatch(powerwriter_cpp_options(adjusted, "write"));
    }
    if (flag == "-i2c-write") {
        auto slave_found = adjusted.values.find("slave");
        if (slave_found == adjusted.values.end() || slave_found->second.empty()) {
            fprintf(stderr, "-i2c-write requires -slave ADDRESS\n");
            return 1;
        }
        if (adjusted.values.find("data") != adjusted.values.end() &&
            adjusted.values.find("file") != adjusted.values.end()) {
            fprintf(stderr, "-i2c-write accepts either -data or -f, not both\n");
            return 1;
        }
        bool has_length = false;
        int64_t length = 0;
        auto len_found = adjusted.values.find("len");
        if (len_found != adjusted.values.end() && !len_found->second.empty()) {
            if (!powerwriter_cpp_int64(adjusted, "len", 0, length, "len")) {
                return 1;
            }
            has_length = true;
        }
        int64_t slave = 0;
        int64_t access_address = 0;
        int64_t access_address_length = 1;
        int64_t clock_khz = 0;
        int64_t timeout_ms = 0;
        int64_t index = 0;
        if (!powerwriter_cpp_int64(adjusted, "slave", 0, slave, "slave") ||
            !powerwriter_cpp_int64(
                adjusted, "access-address",
                (int64_t)POWERWRITER_AT_I2C_DEFAULT_ACCESS_ADDRESS,
                access_address, "access-address") ||
            !powerwriter_cpp_int64(
                adjusted, "access-address-length",
                (int64_t)POWERWRITER_AT_I2C_DEFAULT_ACCESS_ADDRESS_LENGTH,
                access_address_length, "access-address-length") ||
            !powerwriter_cpp_int64(
                adjusted, "clock", (int64_t)POWERWRITER_AT_I2C_DEFAULT_CLOCK_KHZ,
                clock_khz, "clock") ||
            !powerwriter_cpp_int64(
                adjusted, "timeout", (int64_t)POWERWRITER_AT_I2C_DEFAULT_TIMEOUT_MS,
                timeout_ms, "t") ||
            !powerwriter_cpp_int64(
                adjusted, "index", (int64_t)POWERWRITER_AT_I2C_INDEX_DEFAULT,
                index, "index")) {
            return 1;
        }
        adjusted.values["slave"] = std::to_string(slave);
        adjusted.values["access-address"] = std::to_string(access_address);
        adjusted.values["access-address-length"] = std::to_string(access_address_length);
        adjusted.values["clock"] = std::to_string(clock_khz);
        adjusted.values["timeout"] = std::to_string(timeout_ms);
        adjusted.values["index"] = std::to_string(index);
        if (adjusted.values.find("tenbit") != adjusted.values.end()) {
            adjusted.values["ten-bit"] = "true";
        } else {
            adjusted.values.erase("ten-bit");
        }
        if (has_length) {
            adjusted.values["length"] = std::to_string(length);
        } else {
            adjusted.values.erase("length");
        }
        auto file_found = adjusted.values.find("file");
        if (file_found != adjusted.values.end()) {
            adjusted.values["data-file"] = file_found->second;
        } else {
            adjusted.values.erase("data-file");
        }
        return powerwriter_dispatch(powerwriter_cpp_options(adjusted, "i2c-write"));
    }
    if (flag == "-i2c-read") {
        auto slave_found = adjusted.values.find("slave");
        if (slave_found == adjusted.values.end() || slave_found->second.empty()) {
            fprintf(stderr, "-i2c-read requires -slave ADDRESS\n");
            return 1;
        }
        auto size_found = adjusted.values.find("size");
        if (size_found == adjusted.values.end() || size_found->second.empty()) {
            fprintf(stderr, "-i2c-read requires -s LENGTH\n");
            return 1;
        }
        int64_t slave = 0;
        int64_t access_address = 0;
        int64_t access_address_length = 1;
        int64_t length = 0;
        int64_t clock_khz = 0;
        int64_t timeout_ms = 0;
        int64_t index = 0;
        if (!powerwriter_cpp_int64(adjusted, "slave", 0, slave, "slave") ||
            !powerwriter_cpp_int64(
                adjusted, "access-address",
                (int64_t)POWERWRITER_AT_I2C_DEFAULT_ACCESS_ADDRESS,
                access_address, "access-address") ||
            !powerwriter_cpp_int64(
                adjusted, "access-address-length",
                (int64_t)POWERWRITER_AT_I2C_DEFAULT_ACCESS_ADDRESS_LENGTH,
                access_address_length, "access-address-length") ||
            !powerwriter_cpp_int64(adjusted, "size", 0, length, "s") ||
            !powerwriter_cpp_int64(
                adjusted, "clock", (int64_t)POWERWRITER_AT_I2C_DEFAULT_CLOCK_KHZ,
                clock_khz, "clock") ||
            !powerwriter_cpp_int64(
                adjusted, "timeout", (int64_t)POWERWRITER_AT_I2C_DEFAULT_TIMEOUT_MS,
                timeout_ms, "t") ||
            !powerwriter_cpp_int64(
                adjusted, "index", (int64_t)POWERWRITER_AT_I2C_INDEX_DEFAULT,
                index, "index")) {
            return 1;
        }
        adjusted.values["slave"] = std::to_string(slave);
        adjusted.values["access-address"] = std::to_string(access_address);
        adjusted.values["access-address-length"] = std::to_string(access_address_length);
        adjusted.values["length"] = std::to_string(length);
        adjusted.values["clock"] = std::to_string(clock_khz);
        adjusted.values["timeout"] = std::to_string(timeout_ms);
        adjusted.values["index"] = std::to_string(index);
        if (adjusted.values.find("tenbit") != adjusted.values.end()) {
            adjusted.values["ten-bit"] = "true";
        } else {
            adjusted.values.erase("ten-bit");
        }
        if (adjusted.values.find("no-rs") != adjusted.values.end()) {
            adjusted.values["no-repeated-start"] = "true";
        } else {
            adjusted.values.erase("no-repeated-start");
        }
        auto output_found = adjusted.values.find("o");
        if (output_found != adjusted.values.end()) {
            adjusted.values["output"] = output_found->second;
        } else {
            adjusted.values.erase("output");
        }
        return powerwriter_dispatch(powerwriter_cpp_options(adjusted, "i2c-read"));
    }
    if (flag == "-target-checksum") {
        int64_t timeout_ms = (int64_t)POWERWRITER_AT_TARGET_CHECKSUM_DEFAULT_TIMEOUT_MS;
        int64_t index = (int64_t)POWERWRITER_AT_TARGET_CHECKSUM_INDEX_DEFAULT;
        if (!powerwriter_cpp_int64(
                adjusted, "timeout", timeout_ms, timeout_ms, "t") ||
            !powerwriter_cpp_int64(
                adjusted, "index", index, index, "index")) {
            return 1;
        }
        adjusted.values["timeout"] = std::to_string(timeout_ms);
        adjusted.values["index"] = std::to_string(index);
        return powerwriter_dispatch(
            powerwriter_cpp_options(adjusted, "target-checksum"));
    }
    if (flag == "-read-ob") {
        return powerwriter_dispatch(powerwriter_cpp_options(adjusted, "ob-read"));
    }
    if (flag == "-write-vob") {
        uint32_t timeout = 5000;
        if (!powerwriter_cpp_int(adjusted, "timeout", 5000, timeout, "t")) {
            return 1;
        }
        adjusted.values["timeout"] = std::to_string(timeout);
        return powerwriter_dispatch(powerwriter_cpp_options(adjusted, "ob-write-vendor"));
    }
    if (flag == "-write-uob") {
        uint32_t timeout = 5000;
        if (!powerwriter_cpp_int(adjusted, "timeout", 5000, timeout, "t")) {
            return 1;
        }
        adjusted.values["timeout"] = std::to_string(timeout);
        return powerwriter_dispatch(powerwriter_cpp_options(adjusted, "ob-write-user"));
    }
    if (flag == "-reset") {
        adjusted.values["type"] = powerwriter_cpp_value(adjusted, "type", "3");
        return powerwriter_dispatch(powerwriter_cpp_options(adjusted, "reset"));
    }
    if (flag == "-prj-info") {
        return powerwriter_dispatch(powerwriter_cpp_options(adjusted, "project-info"));
    }
    if (flag == "-prj-ld") {
        std::string file = powerwriter_cpp_value(adjusted, "file");
        if (file.empty()) {
            fprintf(stderr, "-prj-ld requires -f project file\n");
            return 1;
        }
        adjusted.positional = {file};
        return powerwriter_dispatch(powerwriter_cpp_options(adjusted, "project-load"));
    }
    if (flag == "-prj-sw") {
        std::string file = powerwriter_cpp_value(adjusted, "file");
        if (file.empty()) {
            fprintf(stderr, "-prj-sw requires -f project file\n");
            return 1;
        }
        uint32_t mode = 0;
        if (!powerwriter_cpp_int(adjusted, "mode", 0, mode)) {
            return 1;
        }
        adjusted.positional = {powerwriter_basename(file)};
        adjusted.values["reload"] = mode == 1 ? "true" : "false";
        return powerwriter_dispatch(powerwriter_cpp_options(adjusted, "project-switch"));
    }
    if (flag == "-prj-dis") {
        return powerwriter_dispatch(powerwriter_cpp_options(adjusted, "project-disable"));
    }
    if (flag == "-start") {
        return powerwriter_dispatch(powerwriter_cpp_options(adjusted, "offline-start"));
    }
    if (flag == "-barcode-start") {
        if (adjusted.values.count("type")) {
            fprintf(stderr, "-barcode-start uses -barcode-type; -type is the reset type\n");
            return 1;
        }
        std::string code = powerwriter_cpp_value(adjusted, "code");
        std::string image = powerwriter_cpp_value(adjusted, "image");
        if (!code.empty() && !image.empty()) {
            fprintf(stderr, "-barcode-start accepts either -code or -image, not both\n");
            return 1;
        }
        if (code.empty() && image.empty()) {
            fprintf(stderr, "-barcode-start requires -code CODE or -image FILE\n");
            return 1;
        }
        if (!adjusted.values.count("address")) {
            fprintf(stderr,
                    "-barcode-start requires -addr ADDRESS "
                    "(for example 0x08001000; verify the target memory map)\n");
            return 1;
        }
        uint32_t value_type = 0;
        uint32_t program_type = 1;
        std::string type_text = powerwriter_cpp_value(adjusted, "barcode-type", "string-little");
        std::string program_text = powerwriter_cpp_value(adjusted, "program", "with-offline");
        std::string parse_error;
        if (!powerwriter_parse_barcode_type_value(type_text, value_type, parse_error) ||
            !powerwriter_parse_barcode_program_value(program_text, program_type,
                                                     parse_error)) {
            fprintf(stderr, "%s\n", parse_error.c_str());
            return 1;
        }
        uint32_t address = 0;
        uint32_t align_to = 4;
        uint32_t padding = 0xFF;
        if (!powerwriter_cpp_int(adjusted, "address", 0, address) ||
            !powerwriter_cpp_int(adjusted, "align-to", 4, align_to) ||
            !powerwriter_cpp_int(adjusted, "padding", 0xFF, padding)) {
            return 1;
        }
        adjusted.values["type"] = std::to_string(value_type);
        adjusted.values["program"] = std::to_string(program_type);
        adjusted.values["code"] = code;
        adjusted.values["address"] = std::to_string(address);
        adjusted.values["align-to"] = std::to_string(align_to);
        adjusted.values["padding"] = std::to_string(padding);
        if (!image.empty()) {
            adjusted.values["image"] = "true";
        }
        return powerwriter_dispatch(
            powerwriter_cpp_options(adjusted, "offline-start-with-barcode"));
    }
    if (flag == "-offline-status") {
        return powerwriter_dispatch(powerwriter_cpp_options(adjusted, "offline-status"));
    }
    if (flag == "-factory-sram-fw" || flag == "-factory-flash-fw") {
        uint32_t timeout = 5000;
        if (!powerwriter_cpp_int(adjusted, "timeout", 5000, timeout, "t")) {
            return 1;
        }
        adjusted.values["which"] = flag == "-factory-sram-fw" ? "sram" : "flash";
        adjusted.values["timeout"] = std::to_string(timeout);
        return powerwriter_dispatch(powerwriter_cpp_options(
            adjusted, flag == "-factory-sram-fw" ? "factory-sram" : "factory-flash"));
    }
    if (flag == "-bcst") {
        bool is_hex = false;
        std::string data;
        std::string file = powerwriter_cpp_value(adjusted, "file");
        if (!file.empty()) {
            if (!powerwriter_broadcast_file_data(file, data, is_hex)) {
                return 1;
            }
        } else {
            data = powerwriter_cpp_value(adjusted, "data");
        }
        std::string direction = powerwriter_cpp_value(adjusted, "dir", "usbtouart");
        if (direction == "usbtouart") {
            direction = "cdc2uart";
        } else if (direction == "uarttousb") {
            direction = "uart2cdc";
        }
        uint32_t timeout = 5000;
        if (!powerwriter_cpp_int(adjusted, "timeout", 5000, timeout, "t")) {
            return 1;
        }
        adjusted.positional = {data};
        adjusted.values["dir"] = direction;
        adjusted.values["hex"] = is_hex ? "true" : "false";
        adjusted.values["timeout"] = std::to_string(timeout);
        return powerwriter_dispatch(powerwriter_cpp_options(adjusted, "broadcast"));
    }
    if (flag == "-sleep") {
        int64_t milliseconds = 1000;
        if (!powerwriter_cpp_int64(adjusted, "timeout", 1000, milliseconds, "t")) {
            return 1;
        }
        if (milliseconds < 0) {
            fprintf(stderr, "Parameter -t is not a valid number: %s\n",
                    powerwriter_value(adjusted, "timeout").c_str());
            return 1;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(milliseconds));
        return 0;
    }
    if (flag == "-scan") {
        adjusted.values["powerwriter"] = "true";
        return command_list(adjusted);
    }
    fprintf(stderr, "Unknown command: %s\n", flag.c_str());
    fprintf(stderr, "%s", g_powerwriter_cpp_help);
    return 2;
}

// ---------------------------------------------------------------------------
// Argument dispatch (argparse-compatible)
// ---------------------------------------------------------------------------
/** @brief Decide between the flat C++ style and the argparse style (Python _first_is_cpp). */
static bool powerwriter_first_is_cpp(const std::vector<std::string>& tokens)
{
    size_t index = 0;
    while (index < tokens.size()) {
        const std::string& token = tokens[index];
        if (token == "--port" || token == "--baud" || token == "--encrypt-key" ||
            token == "--encrypt-iv") {
            index += 2;
            continue;
        }
        if (token.rfind("--port=", 0) == 0 || token.rfind("--baud=", 0) == 0 ||
            token.rfind("--encrypt-key=", 0) == 0 ||
            token.rfind("--encrypt-iv=", 0) == 0) {
            ++index;
            continue;
        }
        if (token == "--encrypt" || token == "--debug" || token == "--quiet" ||
            token == "-enable_debug") {
            ++index;
            continue;
        }
        if (token == "-V" || token == "--version" || token == "--help") {
            return false;
        }
        return !token.empty() && token[0] == '-';
    }
    return false;
}

/** @brief Extract flat-mode global options from anywhere on the command line. */
static bool powerwriter_cpp_globals(const std::vector<std::string>& tokens,
                                    CliOptions& options,
                                    std::vector<std::string>& rest)
{
    size_t index = 0;
    while (index < tokens.size()) {
        const std::string& token = tokens[index];
        if (token == "--port" || token == "--baud" || token == "--encrypt-key" ||
            token == "--encrypt-iv") {
            if (index + 1 >= tokens.size()) {
                fprintf(stderr, "%s is missing a value\n", token.c_str());
                return false;
            }
            const std::string& value = tokens[index + 1];
            if (token == "--port") {
                options.port = value;
            } else if (token == "--baud") {
                int64_t parsed = 0;
                if (!powerwriter_python_integer(value, 10, true, parsed)) {
                    fprintf(stderr, "invalid literal for int() with base 10: '%s'\n",
                            value.c_str());
                    return false;
                }
                options.baudrate = (int)parsed;
            } else if (token == "--encrypt-key") {
                options.encrypt_key = value;
            } else {
                options.encrypt_iv = value;
            }
            index += 2;
            continue;
        }
        if (token.rfind("--port=", 0) == 0) {
            options.port = token.substr(7);
            ++index;
            continue;
        }
        if (token.rfind("--baud=", 0) == 0) {
            int64_t parsed = 0;
            if (!powerwriter_python_integer(token.substr(7), 10, true, parsed)) {
                fprintf(stderr, "invalid literal for int() with base 10: '%s'\n",
                        token.substr(7).c_str());
                return false;
            }
            options.baudrate = (int)parsed;
            ++index;
            continue;
        }
        if (token.rfind("--encrypt-key=", 0) == 0) {
            options.encrypt_key = token.substr(14);
            ++index;
            continue;
        }
        if (token.rfind("--encrypt-iv=", 0) == 0) {
            options.encrypt_iv = token.substr(13);
            ++index;
            continue;
        }
        if (token == "--encrypt") {
            options.encrypt = true;
            ++index;
            continue;
        }
        if (token == "--debug" || token == "-enable_debug") {
            options.debug = true;
            ++index;
            continue;
        }
        if (token == "--quiet") {
            options.quiet = true;
            ++index;
            continue;
        }
        rest.push_back(token);
        ++index;
    }
    return true;
}

static bool powerwriter_is_cpp_value_parameter(const std::string& token)
{
    static const char* values[] = {
        "-f", "-pwd", "-b", "-type", "-addr", "-s", "-t", "-data", "-dir",
        "-kf", "-wtrsp", "-fw-num", "-mode", "-code", "-image", "-barcode-type",
        "-program", "-align-to", "-padding", "-slave", "-access-address",
        "-access-address-length", "-register", "-reglen", "-len", "-clock", "-o",
        "-index",
    };
    for (const char* value : values) {
        if (token == value) {
            return true;
        }
    }
    return false;
}

/** @brief Parse flat-mode parameters, including -keyVALUE attached forms. */
static void powerwriter_cpp_params(const std::vector<std::string>& tokens,
                                   CliOptions& options)
{
    size_t index = 0;
    while (index < tokens.size()) {
        const std::string& token = tokens[index];
        if (token == "-y" || token == "--yes") {
            options.assume_yes = true;
            ++index;
            continue;
        }
        // Presence flags must be matched before attached-value prefix scans
        // (for example -tenbit would otherwise match -t).
        if (token == "-tenbit" || token == "-no-rs") {
            options.values[token.substr(1)] = "true";
            ++index;
            continue;
        }
        if (token.empty() || token[0] != '-') {
            // Flat commands do not use positional arguments.
            ++index;
            continue;
        }
        std::string key = token;
        std::string value;
        bool has_value = false;
        size_t equals = token.find('=');
        if (equals != std::string::npos) {
            key = token.substr(0, equals);
            value = token.substr(equals + 1);
            has_value = true;
        } else if (powerwriter_is_cpp_value_parameter(token)) {
            if (index + 1 < tokens.size()) {
                const std::string& next = tokens[index + 1];
                bool option_like = next.size() > 1 && next[0] == '-' &&
                                   !isdigit((unsigned char)next[1]);
                if (!option_like) {
                    value = next;
                    ++index;
                }
            }
            has_value = true;
        } else {
            const char* best = nullptr;
            size_t best_length = 0;
            for (const char* candidate : {"-f", "-pwd", "-b", "-type", "-addr", "-s",
                                          "-t", "-data", "-dir", "-kf", "-wtrsp",
                                          "-fw-num", "-mode", "-code", "-image",
                                          "-barcode-type", "-program", "-align-to",
                                          "-padding", "-slave", "-access-address",
                                          "-access-address-length", "-register", "-reglen",
                                          "-len", "-clock", "-o", "-index"}) {
                size_t length = strlen(candidate);
                if (token.rfind(candidate, 0) == 0 && token.size() > length &&
                    length > best_length) {
                    best = candidate;
                    best_length = length;
                }
            }
            if (best) {
                key = best;
                value = token.substr(best_length);
                has_value = true;
            }
        }
        if (has_value) {
            // Python strips whitespace and then double quotes.
            size_t begin = 0;
            size_t end = value.size();
            while (begin < end && isspace((unsigned char)value[begin])) {
                ++begin;
            }
            while (end > begin && isspace((unsigned char)value[end - 1])) {
                --end;
            }
            value = value.substr(begin, end - begin);
            while (!value.empty() && value.front() == '"') {
                value.erase(value.begin());
            }
            while (!value.empty() && value.back() == '"') {
                value.pop_back();
            }
        }
        if (key == "-register") {
            key = "-access-address";
        } else if (key == "-reglen") {
            key = "-access-address-length";
        }
        options.values[key.substr(1)] = value;
        ++index;
    }
}

struct PowerWriterOptionMatch {
    const PowerWriterOptionSpec* option = nullptr;
    std::string option_string;
};

static bool powerwriter_option_string_matches(const PowerWriterOptionSpec& option,
                                              const std::string& name,
                                              std::string& matched)
{
    if (name == option.name) {
        matched = "--" + std::string(option.name);
        return true;
    }
    if (option.alias_name && name == option.alias_name) {
        matched = "--" + std::string(option.alias_name);
        return true;
    }
    return false;
}

static const PowerWriterOptionSpec* powerwriter_short_option(
    const PowerWriterCommandSpec& spec, const std::string& name)
{
    for (size_t index = 0; index < spec.option_count; ++index) {
        if (spec.options[index].short_name &&
            name == spec.options[index].short_name) {
            return &spec.options[index];
        }
    }
    return nullptr;
}

/** @brief Whether a subcommand accepts the connection-related global options. */
static bool powerwriter_command_has_common(const std::string& name)
{
    return name != "list" && name != "doctor" && name != "about" &&
           name != "guide";
}

/** @brief Resolve a long option (exact or unique prefix); 1 found, 0 ambiguous, -1 unknown. */
static int powerwriter_lookup_option(const PowerWriterCommandSpec& spec,
                                     const std::string& name,
                                     const std::string& raw_token,
                                     PowerWriterOptionMatch& match,
                                     std::string& error)
{
    bool has_common = powerwriter_command_has_common(spec.name);
    if (name == "help") {
        match.option = &g_powerwriter_help_option;
        match.option_string = "--help";
        return 1;
    }
    // Exact matches first, over the common options and the command options.
    if (has_common) {
        for (const auto& option : g_powerwriter_common_options) {
            std::string matched;
            if (powerwriter_option_string_matches(option, name, matched)) {
                match.option = &option;
                match.option_string = matched;
                return 1;
            }
        }
    }
    for (size_t index = 0; index < spec.option_count; ++index) {
        std::string matched;
        if (powerwriter_option_string_matches(spec.options[index], name, matched)) {
            match.option = &spec.options[index];
            match.option_string = matched;
            return 1;
        }
    }
    // Prefix abbreviations (argparse allow_abbrev=True).
    std::vector<std::string> prefixes;
    if (std::string("help").rfind(name, 0) == 0) {
        prefixes.push_back("--help");
    }
    if (has_common) {
        for (const auto& option : g_powerwriter_common_options) {
            std::string long_name = std::string("--") + option.name;
            if (long_name.rfind("--" + name, 0) == 0) {
                prefixes.push_back(long_name);
            }
            if (option.alias_name &&
                std::string("--").append(option.alias_name).rfind("--" + name, 0) == 0) {
                prefixes.push_back(std::string("--") + option.alias_name);
            }
        }
    }
    for (size_t index = 0; index < spec.option_count; ++index) {
        std::string long_name = std::string("--") + spec.options[index].name;
        if (long_name.rfind("--" + name, 0) == 0) {
            prefixes.push_back(long_name);
        }
        if (spec.options[index].alias_name &&
            std::string("--").append(spec.options[index].alias_name)
                    .rfind("--" + name, 0) == 0) {
            prefixes.push_back(std::string("--") + spec.options[index].alias_name);
        }
    }
    if (prefixes.size() > 1) {
        error = "ambiguous option: " +
                (raw_token.empty() ? "--" + name : raw_token) + " could match ";
        for (size_t index = 0; index < prefixes.size(); ++index) {
            if (index) {
                error += ", ";
            }
            error += prefixes[index];
        }
        return 0;
    }
    if (prefixes.size() == 1) {
        if (prefixes[0] == "--help") {
            match.option = &g_powerwriter_help_option;
            match.option_string = "--help";
            return 1;
        }
        std::string matched;
        if (has_common) {
            for (const auto& option : g_powerwriter_common_options) {
                if (powerwriter_option_string_matches(option, prefixes[0].substr(2),
                                                      matched)) {
                    match.option = &option;
                    match.option_string = matched;
                    return 1;
                }
            }
        }
        for (size_t index = 0; index < spec.option_count; ++index) {
            if (powerwriter_option_string_matches(spec.options[index],
                                                  prefixes[0].substr(2), matched)) {
                match.option = &spec.options[index];
                match.option_string = matched;
                return 1;
            }
        }
    }
    return -1;
}

/** @brief Store a parsed option into CliOptions or its value map. */
static void powerwriter_apply_option(CliOptions& options, const char* destination,
                                     const std::string& value)
{
    if (strcmp(destination, "port") == 0) {
        options.port = value;
    } else if (strcmp(destination, "baud") == 0) {
        options.baudrate = atoi(value.c_str());
    } else if (strcmp(destination, "encrypt") == 0) {
        options.encrypt = true;
    } else if (strcmp(destination, "encrypt-key") == 0) {
        options.encrypt_key = value;
    } else if (strcmp(destination, "encrypt-iv") == 0) {
        options.encrypt_iv = value;
    } else if (strcmp(destination, "debug") == 0) {
        options.debug = true;
    } else if (strcmp(destination, "quiet") == 0) {
        options.quiet = true;
    } else if (strcmp(destination, "yes") == 0) {
        options.assume_yes = true;
    } else {
        options.values[destination] = value;
    }
}

/** @brief Validate one option/positional value and normalize it for the command body. */
static bool powerwriter_validate_value(const PowerWriterOptionSpec& option,
                                       const std::string& display,
                                       const std::string& input,
                                       std::string& normalized,
                                       std::string& error)
{
    switch (option.kind) {
    case PowerWriterArgKind::Flag:
        normalized = "true";
        return true;
    case PowerWriterArgKind::Text:
        if (option.choices && !powerwriter_int_choice(input, option.choices)) {
            error = powerwriter_text_choice_error(display, input, option.choices);
            return false;
        }
        normalized = input;
        return true;
    case PowerWriterArgKind::IntegerBase10: {
        int64_t value = 0;
        if (!powerwriter_python_integer(input, 10, true, value)) {
            error = "argument " + display + ": invalid int value: '" + input + "'";
            return false;
        }
        std::string decimal = std::to_string(value);
        if (option.choices && !powerwriter_int_choice(decimal, option.choices)) {
            error = powerwriter_int_choice_error(display, decimal, option.choices);
            return false;
        }
        normalized = decimal;
        return true;
    }
    case PowerWriterArgKind::IntegerAuto: {
        int64_t value = 0;
        if (!powerwriter_python_integer(input, 0, true, value)) {
            error = "argument " + display + ": invalid parse_int value: '" + input + "'";
            return false;
        }
        normalized = std::to_string(value);
        return true;
    }
    case PowerWriterArgKind::BarcodeType:
    case PowerWriterArgKind::BarcodeProgram: {
        uint32_t value = 0;
        std::string detail;
        bool ok = option.kind == PowerWriterArgKind::BarcodeType
                      ? powerwriter_parse_barcode_type_value(input, value, detail)
                      : powerwriter_parse_barcode_program_value(input, value, detail);
        if (!ok) {
            error = "argument " + display + ": " + detail;
            return false;
        }
        normalized = std::to_string(value);
        return true;
    }
    }
    return false;
}

/** @brief Whether a token would be parsed as an option rather than an option value. */
static bool powerwriter_option_like(const std::string& token)
{
    return token.size() > 1 && token[0] == '-' &&
           !powerwriter_is_negative_number(token);
}

/** @brief Parse and validate one subcommand with argparse-compatible semantics. */
static int powerwriter_parse_subcommand(const PowerWriterCommandSpec& spec,
                                        const std::vector<std::string>& tokens,
                                        CliOptions& options)
{
    std::vector<std::string> extras;
    size_t positional_index = 0;
    bool after_double_dash = false;
    bool code_seen = false;
    bool image_seen = false;
    bool data_seen = false;
    bool data_file_seen = false;

    auto check_i2c_source = [&](const PowerWriterOptionSpec& option) -> int {
        if (!spec.i2c_data_source) {
            return -1;
        }
        if (strcmp(option.name, "data") == 0) {
            if (data_file_seen) {
                return powerwriter_argument_error(
                    spec.name,
                    "argument --data: not allowed with argument -f/--data-file");
            }
            data_seen = true;
        } else if (strcmp(option.name, "data-file") == 0) {
            if (data_seen) {
                return powerwriter_argument_error(
                    spec.name,
                    "argument -f/--data-file: not allowed with argument --data");
            }
            data_file_seen = true;
        }
        return -1;
    };

    for (size_t index = 0; index < tokens.size(); ++index) {
        std::string token = tokens[index];
        if (!after_double_dash) {
            if (token == "--") {
                if (spec.positional_count == 0) {
                    extras.push_back(token);
                    after_double_dash = true;
                    continue;
                }
                if (index + 1 < tokens.size() || positional_index > 0) {
                    if (!extras.empty()) {
                        extras.push_back(token);
                    }
                    after_double_dash = true;
                    continue;
                }
                extras.push_back(token);
                continue;
            }
            if (token == "-h" || token == "--help") {
                printf("%s", powerwriter_help_text(spec.name).c_str());
                return 0;
            }
            if (token.size() >= 2 && token[0] == '-' && token[1] != '-') {
                size_t equals = token.find('=');
                if (equals != std::string::npos) {
                    const PowerWriterOptionSpec* split_option =
                        powerwriter_short_option(spec, token.substr(0, equals));
                    if (split_option) {
                        std::string explicit_value = token.substr(equals + 1);
                        std::string display =
                            powerwriter_option_display(*split_option);
                        if (split_option->kind == PowerWriterArgKind::Flag) {
                            return powerwriter_argument_error(
                                spec.name, "argument " + display +
                                               ": ignored explicit argument '" +
                                               explicit_value + "'");
                        }
                        std::string normalized;
                        std::string error;
                        if (!powerwriter_validate_value(*split_option, display,
                                                        explicit_value, normalized,
                                                        error)) {
                            return powerwriter_argument_error(spec.name, error);
                        }
                        int source_conflict = check_i2c_source(*split_option);
                        if (source_conflict >= 0) {
                            return source_conflict;
                        }
                        if (strcmp(split_option->name, "code") == 0) {
                            if (image_seen) {
                                return powerwriter_argument_error(
                                    spec.name,
                                    "argument --code: not allowed with argument --image");
                            }
                            code_seen = true;
                        } else if (strcmp(split_option->name, "image") == 0) {
                            if (code_seen) {
                                return powerwriter_argument_error(
                                    spec.name,
                                    "argument --image: not allowed with argument --code");
                            }
                            image_seen = true;
                        }
                        powerwriter_apply_option(
                            options, powerwriter_option_destination(*split_option),
                            normalized);
                        continue;
                    }
                }

                std::string rest = token.substr(1);
                bool first = true;
                bool is_positional = false;
                const PowerWriterOptionSpec* previous = nullptr;
                while (!rest.empty()) {
                    std::string short_name = "-" + rest.substr(0, 1);
                    if (short_name == "-h") {
                        printf("%s", powerwriter_help_text(spec.name).c_str());
                        return 0;
                    }
                    const PowerWriterOptionSpec* option =
                        powerwriter_short_option(spec, short_name);
                    if (!option) {
                        if (first) {
                            is_positional =
                                powerwriter_is_negative_number(token) &&
                                positional_index < spec.positional_count;
                            if (!is_positional) {
                                extras.push_back(token);
                            }
                            break;
                        }
                        return powerwriter_argument_error(
                            spec.name,
                            "argument " + powerwriter_option_display(*previous) +
                                ": ignored explicit argument '" + rest + "'");
                    }
                    if (option->kind == PowerWriterArgKind::Flag) {
                        powerwriter_apply_option(
                            options, powerwriter_option_destination(*option), "true");
                        if (strcmp(option->name, "code") == 0) {
                            if (image_seen) {
                                return powerwriter_argument_error(
                                    spec.name,
                                    "argument --code: not allowed with argument --image");
                            }
                            code_seen = true;
                        } else if (strcmp(option->name, "image") == 0) {
                            if (code_seen) {
                                return powerwriter_argument_error(
                                    spec.name,
                                    "argument --image: not allowed with argument --code");
                            }
                            image_seen = true;
                        }
                        previous = option;
                        first = false;
                        rest.erase(0, 1);
                        continue;
                    }
                    std::string value;
                    if (rest.size() > 1) {
                        value = rest.substr(1);
                    } else if (index + 1 < tokens.size() &&
                               !powerwriter_option_like(tokens[index + 1])) {
                        value = tokens[++index];
                    } else {
                        return powerwriter_argument_error(
                            spec.name, "argument " +
                                           powerwriter_option_display(*option) +
                                           ": expected one argument");
                    }
                    std::string normalized;
                    std::string error;
                    if (!powerwriter_validate_value(*option,
                                                    powerwriter_option_display(*option),
                                                    value, normalized, error)) {
                        return powerwriter_argument_error(spec.name, error);
                    }
                    int source_conflict = check_i2c_source(*option);
                    if (source_conflict >= 0) {
                        return source_conflict;
                    }
                    if (strcmp(option->name, "code") == 0) {
                        if (image_seen) {
                            return powerwriter_argument_error(
                                spec.name,
                                "argument --code: not allowed with argument --image");
                        }
                        code_seen = true;
                    } else if (strcmp(option->name, "image") == 0) {
                        if (code_seen) {
                            return powerwriter_argument_error(
                                spec.name,
                                "argument --image: not allowed with argument --code");
                        }
                        image_seen = true;
                    }
                    powerwriter_apply_option(
                        options, powerwriter_option_destination(*option), normalized);
                    break;
                }
                if (!is_positional) {
                    continue;
                }
            } else if (token.size() > 2 && token[0] == '-' && token[1] == '-') {
                std::string name = token.substr(2);
                std::string explicit_value;
                bool has_explicit = false;
                size_t equals = name.find('=');
                if (equals != std::string::npos) {
                    explicit_value = name.substr(equals + 1);
                    name = name.substr(0, equals);
                    has_explicit = true;
                }
                PowerWriterOptionMatch match;
                std::string error;
                int lookup = powerwriter_lookup_option(spec, name, token, match, error);
                if (lookup == 0) {
                    return powerwriter_argument_error(spec.name, error);
                }
                if (lookup < 0) {
                    extras.push_back(token);
                    continue;
                }
                const PowerWriterOptionSpec& option = *match.option;
                if (strcmp(option.name, "help") == 0) {
                    if (has_explicit) {
                        return powerwriter_argument_error(
                            spec.name, "argument " +
                                           powerwriter_option_display(option) +
                                           ": ignored explicit argument '" +
                                           explicit_value + "'");
                    }
                    printf("%s", powerwriter_help_text(spec.name).c_str());
                    return 0;
                }
                std::string display = powerwriter_option_display(option);
                if (option.kind == PowerWriterArgKind::Flag) {
                    if (has_explicit) {
                        return powerwriter_argument_error(
                            spec.name, "argument " + display +
                                           ": ignored explicit argument '" +
                                           explicit_value + "'");
                    }
                    powerwriter_apply_option(
                        options, powerwriter_option_destination(option), "true");
                    if (strcmp(option.name, "code") == 0) {
                        code_seen = true;
                    } else if (strcmp(option.name, "image") == 0) {
                        if (code_seen) {
                            return powerwriter_argument_error(
                                spec.name,
                                "argument --image: not allowed with argument --code");
                        }
                        image_seen = true;
                    }
                    continue;
                }
                std::string value;
                if (has_explicit) {
                    value = explicit_value;
                } else if (index + 1 < tokens.size() &&
                           !powerwriter_option_like(tokens[index + 1])) {
                    value = tokens[++index];
                } else {
                    return powerwriter_argument_error(
                        spec.name, "argument " + display +
                                       ": expected one argument");
                }
                std::string normalized;
                if (!powerwriter_validate_value(option, display, value, normalized,
                                                error)) {
                    return powerwriter_argument_error(spec.name, error);
                }
                int source_conflict = check_i2c_source(option);
                if (source_conflict >= 0) {
                    return source_conflict;
                }
                if (strcmp(option.name, "code") == 0) {
                    if (image_seen) {
                        return powerwriter_argument_error(
                            spec.name,
                            "argument --code: not allowed with argument --image");
                    }
                    code_seen = true;
                } else if (strcmp(option.name, "image") == 0) {
                    if (code_seen) {
                        return powerwriter_argument_error(
                            spec.name,
                            "argument --image: not allowed with argument --code");
                    }
                    image_seen = true;
                }
                powerwriter_apply_option(
                    options, powerwriter_option_destination(option), normalized);
                continue;
            }
        }
        if (positional_index < spec.positional_count) {
            const PowerWriterPositionalSpec& positional =
                spec.positionals[positional_index];
            std::string normalized;
            std::string error;
            PowerWriterOptionSpec pseudo;
            pseudo.name = positional.name;
            pseudo.short_name = nullptr;
            pseudo.alias_name = nullptr;
            pseudo.destination = nullptr;
            pseudo.kind = positional.kind;
            pseudo.choices = nullptr;
            pseudo.required = false;
            if (!powerwriter_validate_value(pseudo, positional.name, token, normalized,
                                            error)) {
                return powerwriter_argument_error(spec.name, error);
            }
            options.positional.push_back(normalized);
            ++positional_index;
        } else {
            extras.push_back(token);
        }
    }

    std::vector<std::string> missing;
    for (size_t index = 0; index < spec.positional_count; ++index) {
        if (index >= positional_index) {
            missing.push_back(spec.positionals[index].name);
        }
    }
    for (size_t index = 0; index < spec.option_count; ++index) {
        const PowerWriterOptionSpec& option = spec.options[index];
        if (option.required &&
            !options.values.count(powerwriter_option_destination(option))) {
            missing.push_back(std::string("--") + option.name);
        }
    }
    if (!missing.empty()) {
        std::string message = "the following arguments are required: ";
        for (size_t index = 0; index < missing.size(); ++index) {
            if (index) {
                message += ", ";
            }
            message += missing[index];
        }
        return powerwriter_argument_error(spec.name, message);
    }
    if (spec.barcode_source && !code_seen && !image_seen) {
        return powerwriter_argument_error(
            spec.name, "one of the arguments --code --image is required");
    }
    if (!extras.empty()) {
        std::string joined;
        for (size_t index = 0; index < extras.size(); ++index) {
            if (index) {
                joined += " ";
            }
            joined += extras[index];
        }
        return powerwriter_argument_error("",
                                          "unrecognized arguments: " + joined);
    }
    return -1;
}

/** @brief Parse one global option before the subcommand name. */
static bool powerwriter_parse_top_option(const std::vector<std::string>& tokens,
                                         size_t& index,
                                         CliOptions& options,
                                         int& exit_code)
{
    const std::string& token = tokens[index];
    const PowerWriterOptionSpec* option = nullptr;
    std::string explicit_value;
    bool has_explicit = false;
    std::string name = token;
    if (token.rfind("--", 0) == 0) {
        name = token.substr(2);
        size_t equals = name.find('=');
        if (equals != std::string::npos) {
            explicit_value = name.substr(equals + 1);
            name = name.substr(0, equals);
            has_explicit = true;
        }
        for (const auto& candidate : g_powerwriter_common_options) {
            if (name == candidate.name) {
                option = &candidate;
                break;
            }
        }
        if (!option) {
            std::vector<std::string> prefixes;
            for (const auto& candidate : g_powerwriter_common_options) {
                if ((std::string("--") + candidate.name).rfind("--" + name, 0) == 0) {
                    prefixes.push_back(std::string("--") + candidate.name);
                }
            }
            if (prefixes.size() > 1) {
                std::string message = "ambiguous option: --" + name + " could match ";
                for (size_t prefix = 0; prefix < prefixes.size(); ++prefix) {
                    if (prefix) {
                        message += ", ";
                    }
                    message += prefixes[prefix];
                }
                exit_code = powerwriter_argument_error("", message);
                return true;
            }
            if (prefixes.size() == 1) {
                for (const auto& candidate : g_powerwriter_common_options) {
                    if (std::string("--") + candidate.name == prefixes[0]) {
                        option = &candidate;
                        break;
                    }
                }
            }
        }
    }
    if (!option) {
        std::string joined = token;
        exit_code = powerwriter_argument_error("",
                                               "unrecognized arguments: " + joined);
        return true;
    }
    std::string display = powerwriter_option_display(*option);
    if (option->kind == PowerWriterArgKind::Flag) {
        if (has_explicit) {
            exit_code = powerwriter_argument_error(
                "", "argument " + display + ": ignored explicit argument '" +
                        explicit_value + "'");
            return true;
        }
        powerwriter_apply_option(options, powerwriter_option_destination(*option),
                                 "true");
        ++index;
        return false;
    }
    std::string value;
    if (has_explicit) {
        value = explicit_value;
    } else if (index + 1 < tokens.size() &&
               !powerwriter_option_like(tokens[index + 1])) {
        value = tokens[++index];
    } else {
        exit_code = powerwriter_argument_error(
            "", "argument " + display + ": expected one argument");
        return true;
    }
    std::string normalized;
    std::string error;
    if (!powerwriter_validate_value(*option, display, value, normalized, error)) {
        exit_code = powerwriter_argument_error("", error);
        return true;
    }
    powerwriter_apply_option(options, powerwriter_option_destination(*option),
                             normalized);
    ++index;
    return false;
}

/** @brief Parse the complete command line; returns an exit code or -1 to dispatch. */
static int powerwriter_parse_arguments(const std::vector<std::string>& tokens,
                                       CliOptions& options)
{
    if (powerwriter_first_is_cpp(tokens)) {
        std::vector<std::string> rest;
        if (!powerwriter_cpp_globals(tokens, options, rest)) {
            return 1;
        }
        if (rest.empty() || rest[0] == "-h" || rest[0] == "-help" ||
            rest[0] == "help") {
            printf("%s", g_powerwriter_cpp_help);
            return 0;
        }
        const std::string& flag = rest[0];
        if (!powerwriter_is_cpp_flag(flag)) {
            fprintf(stderr, "Unknown command: %s\n", flag.c_str());
            fprintf(stderr, "%s", g_powerwriter_cpp_help);
            return 2;
        }
        std::vector<std::string> parameters(rest.begin() + 1, rest.end());
        powerwriter_cpp_params(parameters, options);
        options.cpp_style = true;
        options.command = flag;
        return powerwriter_run_cpp(options);
    }

    size_t index = 0;
    while (index < tokens.size()) {
        const std::string& token = tokens[index];
        if (token.empty() || token[0] != '-') {
            break;
        }
        if (token == "--") {
            ++index;
            break;
        }
        if (token == "--help") {
            printf("%s", powerwriter_help_text("").c_str());
            return 0;
        }
        if (token.rfind("--", 0) == 0) {
            std::string name = token.substr(2);
            size_t equals = name.find('=');
            if (equals != std::string::npos) {
                name = name.substr(0, equals);
            }
            if (!name.empty() && name != "help" &&
                std::string("help").rfind(name, 0) == 0) {
                printf("%s", powerwriter_help_text("").c_str());
                return 0;
            }
        }
        if (token.rfind("--help=", 0) == 0) {
            return powerwriter_argument_error(
                "", "argument -h/--help: ignored explicit argument '" +
                        token.substr(7) + "'");
        }
        if (token == "-V" || token == "--version") {
            printf("%s\n", g_powerwriter_version);
            return 0;
        }
        int exit_code = 0;
        if (powerwriter_parse_top_option(tokens, index, options, exit_code)) {
            return exit_code;
        }
    }

    if (index >= tokens.size()) {
        std::string usage = powerwriter_usage_text("");
        if (!usage.empty()) {
            fprintf(stderr, "%s\n", usage.c_str());
        }
        fprintf(stderr,
                "powerwriter_at_commander: error: the following arguments are required: "
                "<command>\n");
        return 2;
    }

    std::string command = tokens[index++];
    if (command == "help") {
        printf("%s", g_powerwriter_cpp_help);
        return 0;
    }
    if (command == "extension") {
        if (index >= tokens.size()) {
            return powerwriter_argument_error(
                "extension",
                "the following arguments are required: <extension-command>");
        }
        const std::string& subcommand = tokens[index];
        if (subcommand == "-h" || subcommand == "--help") {
            printf("%s", powerwriter_help_text("extension").c_str());
            return 0;
        }
        if (!powerwriter_is_extension_command(subcommand)) {
            std::string choices;
            for (size_t choice = 0; g_powerwriter_extension_commands[choice];
                 ++choice) {
                if (choice) {
                    choices += ", ";
                }
                choices += "'";
                choices += g_powerwriter_extension_commands[choice];
                choices += "'";
            }
            return powerwriter_argument_error(
                "extension",
                "argument <extension-command>: invalid choice: '" + subcommand +
                    "' (choose from " + choices + ")");
        }
        command = subcommand;
        ++index;
    }
    const PowerWriterCommandSpec* spec = powerwriter_command_spec(command);
    if (!spec) {
        std::string choices;
        for (size_t choice = 0; g_powerwriter_command_choices[choice]; ++choice) {
            if (choice) {
                choices += ", ";
            }
            choices += "'";
            choices += g_powerwriter_command_choices[choice];
            choices += "'";
        }
        return powerwriter_argument_error(
            "", "argument <command>: invalid choice: '" + command +
                    "' (choose from " + choices + ")");
    }
    options.command = spec->name;
    std::vector<std::string> rest(tokens.begin() + index, tokens.end());
    return powerwriter_parse_subcommand(*spec, rest, options);
}

int powerwriter_cli_main(int argc, char** argv)
{
    CliOptions options;
    std::vector<std::string> tokens;
    for (int index = 1; index < argc; ++index) {
        tokens.push_back(argv[index]);
    }
    int parsed = powerwriter_parse_arguments(tokens, options);
    if (parsed >= 0) {
        return parsed;
    }
    return powerwriter_dispatch(options);
}
