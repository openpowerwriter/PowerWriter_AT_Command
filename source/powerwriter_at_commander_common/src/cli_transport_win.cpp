/**
 * @file    cli_transport_win.cpp
 * @brief   Windows serial transport and port enumeration.
 * @author  cshsoft (csh@icworkshop.com)
 * @copyright MIT License (commercial use permitted)
 *
 * SPDX-License-Identifier: MIT
 */
#if defined(_WIN32)

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include "cli_common.h"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <mutex>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>
#include <vector>

static std::string powerwriter_win_error(DWORD code)
{
    char* message = nullptr;
    FormatMessageA(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM |
                       FORMAT_MESSAGE_IGNORE_INSERTS,
                   nullptr, code, 0, (LPSTR)&message, 0, nullptr);
    std::string text = message ? message : "unknown error";
    if (message) {
        LocalFree(message);
    }
    while (!text.empty() && (text.back() == '\r' || text.back() == '\n')) {
        text.pop_back();
    }
    return text;
}

class WinSerialTransport : public Transport {
public:
    WinSerialTransport(const std::string& port, int baudrate, Receiver receiver)
        : receiver_(std::move(receiver)), running_(true)
    {
        std::string path = port;
        if (path.rfind("\\\\.\\", 0) != 0 && path.rfind("COM", 0) == 0) {
            path = "\\\\.\\" + path;
        }
        handle_ = CreateFileA(path.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr,
                              OPEN_EXISTING, 0, nullptr);
        if (handle_ == INVALID_HANDLE_VALUE) {
            throw std::runtime_error("Cannot open serial port " + port + ": " +
                                     powerwriter_win_error(GetLastError()));
        }
        if (!configure(baudrate)) {
            CloseHandle(handle_);
            handle_ = INVALID_HANDLE_VALUE;
            throw std::runtime_error("Cannot configure serial port " + port);
        }
        thread_ = std::thread([this] { reader_loop(); });
    }

    ~WinSerialTransport() override { close(); }

    bool write(const uint8_t* data, size_t size) override
    {
        std::lock_guard<std::mutex> lock(write_lock_);
        DWORD written = 0;
        return WriteFile(handle_, data, (DWORD)size, &written, nullptr) && written == size;
    }

    void close() override
    {
        running_ = false;
        if (handle_ != INVALID_HANDLE_VALUE) {
            CloseHandle(handle_);
            handle_ = INVALID_HANDLE_VALUE;
        }
        if (thread_.joinable() && thread_.get_id() != std::this_thread::get_id()) {
            thread_.join();
        }
    }

    bool is_open() const override
    {
        return running_ && handle_ != INVALID_HANDLE_VALUE;
    }

    bool set_baudrate(int baudrate) override { return configure(baudrate); }

private:
    bool configure(int baudrate)
    {
        DCB settings{};
        settings.DCBlength = sizeof(settings);
        if (!GetCommState(handle_, &settings)) {
            return false;
        }
        settings.BaudRate = (DWORD)baudrate;
        settings.ByteSize = 8;
        settings.Parity = NOPARITY;
        settings.StopBits = ONESTOPBIT;
        settings.fBinary = TRUE;
        settings.fDtrControl = DTR_CONTROL_ENABLE;
        settings.fRtsControl = RTS_CONTROL_ENABLE;
        settings.fOutxCtsFlow = FALSE;
        settings.fOutxDsrFlow = FALSE;
        settings.fOutX = FALSE;
        settings.fInX = FALSE;
        if (!SetCommState(handle_, &settings)) {
            return false;
        }
        COMMTIMEOUTS timeouts{};
        timeouts.ReadIntervalTimeout = MAXDWORD;
        timeouts.ReadTotalTimeoutMultiplier = 0;
        timeouts.ReadTotalTimeoutConstant = 50;
        timeouts.WriteTotalTimeoutMultiplier = 0;
        timeouts.WriteTotalTimeoutConstant = 5000;
        return SetCommTimeouts(handle_, &timeouts) != 0;
    }

    void reader_loop()
    {
        uint8_t buffer[4096];
        while (running_) {
            DWORD received = 0;
            if (ReadFile(handle_, buffer, sizeof(buffer), &received, nullptr)) {
                if (received > 0 && receiver_) {
                    receiver_(buffer, (size_t)received);
                }
            } else {
                DWORD error = GetLastError();
                if (error != ERROR_OPERATION_ABORTED) {
                    break;
                }
            }
        }
    }

    HANDLE handle_ = INVALID_HANDLE_VALUE;
    std::atomic<bool> running_;
    std::mutex write_lock_;
    Receiver receiver_;
    std::thread thread_;
};

Transport* powerwriter_open_serial_transport(const std::string& port, int baudrate,
                                             Transport::Receiver receiver)
{
    return new WinSerialTransport(port, baudrate, std::move(receiver));
}

static std::string powerwriter_registry_string(HKEY key, const char* name)
{
    char buffer[1024];
    DWORD size = sizeof(buffer);
    DWORD type = 0;
    if (RegQueryValueExA(key, name, nullptr, &type, reinterpret_cast<LPBYTE>(buffer),
                         &size) != ERROR_SUCCESS) {
        return std::string();
    }
    if (type != REG_SZ && type != REG_EXPAND_SZ) {
        return std::string();
    }
    if (size == 0) {
        return std::string();
    }
    return std::string(buffer, size > 0 ? size - 1 : 0);
}

static std::string powerwriter_clean_description(const std::string& value)
{
    std::string text = value;
    size_t semicolon = text.rfind(';');
    if (semicolon != std::string::npos) {
        text = text.substr(semicolon + 1);
    }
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

static bool powerwriter_parse_vid_pid(const std::string& interface, unsigned& vid,
                                      unsigned& pid)
{
    if (interface.rfind("VID_", 0) != 0 || interface.size() < 17) {
        return false;
    }
    auto hex4 = [](const std::string& text, unsigned& value) {
        if (text.size() != 4) {
            return false;
        }
        value = 0;
        for (char ch : text) {
            int digit = -1;
            if (ch >= '0' && ch <= '9') {
                digit = ch - '0';
            } else if (ch >= 'a' && ch <= 'f') {
                digit = ch - 'a' + 10;
            } else if (ch >= 'A' && ch <= 'F') {
                digit = ch - 'A' + 10;
            } else {
                return false;
            }
            value = (value << 4) | (unsigned)digit;
        }
        return true;
    };
    return interface[8] == '&' && interface.compare(9, 4, "PID_") == 0 &&
           hex4(interface.substr(4, 4), vid) && hex4(interface.substr(13, 4), pid);
}

static bool powerwriter_is_powerwriter_port(const std::string& description,
                                            const std::string& hwid, unsigned vid,
                                            unsigned pid)
{
    static bool initialized = false;
    static std::vector<std::pair<unsigned, unsigned>> identifiers;
    if (!initialized) {
        identifiers.push_back({0x0D28, 0x0204});
        const char* environment = getenv("POWERWRITER_VID_PID");
        if (environment) {
            std::string text = environment;
            size_t position = 0;
            while (position < text.size()) {
                size_t comma = text.find(',', position);
                std::string entry = text.substr(
                    position, comma == std::string::npos ? std::string::npos
                                                         : comma - position);
                size_t colon = entry.find(':');
                if (colon != std::string::npos) {
                    try {
                        unsigned extra_vid = std::stoul(entry.substr(0, colon), nullptr, 16);
                        unsigned extra_pid =
                            std::stoul(entry.substr(colon + 1), nullptr, 16);
                        identifiers.push_back({extra_vid, extra_pid});
                    } catch (...) {
                    }
                }
                if (comma == std::string::npos) {
                    break;
                }
                position = comma + 1;
            }
        }
        initialized = true;
    }
    for (const auto& identifier : identifiers) {
        if (identifier.first == vid && identifier.second == pid) {
            return true;
        }
    }
    std::string text = description + " " + hwid;
    for (char& ch : text) {
        ch = (char)tolower((unsigned char)ch);
    }
    return text.find("powerwriter") != std::string::npos ||
           text.find("icworkshop") != std::string::npos;
}

std::vector<SerialPortItem> powerwriter_list_ports()
{
    std::vector<SerialPortItem> items;
    std::map<std::string, std::vector<SerialPortItem>> usb_map;
    HKEY usb = nullptr;
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, "SYSTEM\\CurrentControlSet\\Enum\\USB", 0,
                      KEY_READ, &usb) == ERROR_SUCCESS) {
        for (DWORD index = 0;; ++index) {
            char interface[256];
            DWORD interface_size = sizeof(interface);
            if (RegEnumKeyExA(usb, index, interface, &interface_size, nullptr, nullptr,
                              nullptr, nullptr) != ERROR_SUCCESS) {
                break;
            }
            unsigned vid = 0;
            unsigned pid = 0;
            if (!powerwriter_parse_vid_pid(interface, vid, pid)) {
                continue;
            }
            HKEY interface_key = nullptr;
            if (RegOpenKeyExA(usb, interface, 0, KEY_READ, &interface_key) !=
                ERROR_SUCCESS) {
                continue;
            }
            for (DWORD sub = 0;; ++sub) {
                char instance[256];
                DWORD instance_size = sizeof(instance);
                if (RegEnumKeyExA(interface_key, sub, instance, &instance_size, nullptr,
                                  nullptr, nullptr, nullptr) != ERROR_SUCCESS) {
                    break;
                }
                HKEY instance_key = nullptr;
                if (RegOpenKeyExA(interface_key, instance, 0, KEY_READ, &instance_key) !=
                    ERROR_SUCCESS) {
                    continue;
                }
                std::string friendly = powerwriter_registry_string(instance_key,
                                                                   "FriendlyName");
                std::string description = friendly;
                if (description.empty()) {
                    description = powerwriter_registry_string(instance_key, "DeviceDesc");
                }
                std::string port = powerwriter_registry_string(instance_key, "PortName");
                if (port.empty()) {
                    HKEY parameters = nullptr;
                    if (RegOpenKeyExA(instance_key, "Device Parameters", 0, KEY_READ,
                                      &parameters) == ERROR_SUCCESS) {
                        port = powerwriter_registry_string(parameters, "PortName");
                        RegCloseKey(parameters);
                    }
                }
                RegCloseKey(instance_key);
                if (port.empty()) {
                    continue;
                }
                SerialPortItem item;
                item.device = port;
                item.description = powerwriter_clean_description(description);
                item.hwid = "USB\\" + std::string(interface) + "\\" + instance;
                char identifier[16];
                snprintf(identifier, sizeof(identifier), "%04X:%04X", vid, pid);
                item.vid_pid = identifier;
                item.is_powerwriter =
                    powerwriter_is_powerwriter_port(item.description, item.hwid, vid, pid);
                usb_map[port].push_back(item);
            }
            RegCloseKey(interface_key);
        }
        RegCloseKey(usb);
    }

    std::map<std::string, std::string> active;
    std::vector<std::string> active_order;
    HKEY serial = nullptr;
    if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, "HARDWARE\\DEVICEMAP\\SERIALCOMM", 0,
                      KEY_READ, &serial) == ERROR_SUCCESS) {
        for (DWORD index = 0;; ++index) {
            char name[256];
            char value[256];
            DWORD name_size = sizeof(name);
            DWORD value_size = sizeof(value);
            DWORD type = 0;
            LONG result = RegEnumValueA(serial, index, name, &name_size, nullptr, &type,
                                        reinterpret_cast<LPBYTE>(value), &value_size);
            if (result == ERROR_NO_MORE_ITEMS) {
                break;
            }
            if (result != ERROR_SUCCESS || type != REG_SZ) {
                continue;
            }
            std::string device(value,
                               value_size > 0 ? (size_t)(value_size - 1) : 0);
            if (!active.count(device)) {
                active_order.push_back(device);
            }
            active[device] = name;
        }
        RegCloseKey(serial);
    }

    for (const auto& device : active_order) {
        auto found = usb_map.find(device);
        if (found == usb_map.end() || found->second.empty()) {
            SerialPortItem item;
            item.device = device;
            item.description = active[device];
            items.push_back(item);
            continue;
        }
        const SerialPortItem* chosen = nullptr;
        for (const auto& candidate : found->second) {
            if (candidate.is_powerwriter) {
                chosen = &candidate;
                break;
            }
        }
        if (!chosen) {
            chosen = &found->second.front();
        }
        items.push_back(*chosen);
    }

    std::stable_sort(items.begin(), items.end(),
                     [](const SerialPortItem& left, const SerialPortItem& right) {
                         std::string left_digits;
                         std::string right_digits;
                         for (char ch : left.device) {
                             if (isdigit((unsigned char)ch)) {
                                 left_digits += ch;
                             }
                         }
                         for (char ch : right.device) {
                             if (isdigit((unsigned char)ch)) {
                                 right_digits += ch;
                             }
                         }
                         if (!left_digits.empty() && !right_digits.empty()) {
                             return std::stoul(left_digits) < std::stoul(right_digits);
                         }
                         if (!left_digits.empty()) {
                             return true;
                         }
                         if (!right_digits.empty()) {
                             return false;
                         }
                         return left.device < right.device;
                     });
    return items;
}

#endif
