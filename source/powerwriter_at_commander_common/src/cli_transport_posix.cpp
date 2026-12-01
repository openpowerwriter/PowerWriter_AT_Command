/**
 * @file    cli_transport_posix.cpp
 * @brief   POSIX serial transport and port enumeration.
 * @author  cshsoft (csh@icworkshop.com)
 * @copyright MIT License (commercial use permitted)
 *
 * SPDX-License-Identifier: MIT
 */
#if !defined(_WIN32)

#include "cli_common.h"

#include <algorithm>
#include <atomic>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits.h>
#include <mutex>
#include <stdexcept>
#include <string>
#include <sys/stat.h>
#include <thread>

#include <dirent.h>
#include <fcntl.h>
#include <poll.h>
#include <termios.h>
#include <unistd.h>

static speed_t powerwriter_baud_to_speed(int baudrate)
{
    switch (baudrate) {
    case 1200: return B1200;
    case 2400: return B2400;
    case 4800: return B4800;
    case 9600: return B9600;
    case 19200: return B19200;
    case 38400: return B38400;
    case 57600: return B57600;
    case 115200: return B115200;
#ifdef B230400
    case 230400: return B230400;
#endif
#ifdef B460800
    case 460800: return B460800;
#endif
#ifdef B921600
    case 921600: return B921600;
#endif
    default: return B9600;
    }
}

class PosixSerialTransport : public Transport {
public:
    PosixSerialTransport(const std::string& port, int baudrate, Receiver receiver)
        : receiver_(std::move(receiver)), running_(true)
    {
        fd_ = ::open(port.c_str(), O_RDWR | O_NOCTTY | O_NONBLOCK);
        if (fd_ < 0) {
            throw std::runtime_error("Cannot open serial port " + port + ": " + strerror(errno));
        }
        if (!configure(baudrate)) {
            ::close(fd_);
            fd_ = -1;
            throw std::runtime_error("Cannot configure serial port " + port);
        }
        thread_ = std::thread([this] { reader_loop(); });
    }

    ~PosixSerialTransport() override { close(); }

    bool write(const uint8_t* data, size_t size) override
    {
        std::lock_guard<std::mutex> lock(write_lock_);
        size_t offset = 0;
        while (offset < size) {
            ssize_t written = ::write(fd_, data + offset, size - offset);
            if (written < 0) {
                if (errno == EINTR) {
                    continue;
                }
                return false;
            }
            offset += (size_t)written;
        }
        return true;
    }

    void close() override
    {
        running_ = false;
        if (fd_ >= 0) {
            ::close(fd_);
            fd_ = -1;
        }
        if (thread_.joinable() && thread_.get_id() != std::this_thread::get_id()) {
            thread_.join();
        }
    }

    bool is_open() const override { return running_ && fd_ >= 0; }

    bool set_baudrate(int baudrate) override
    {
        return configure(baudrate);
    }

private:
    bool configure(int baudrate)
    {
        struct termios settings;
        if (tcgetattr(fd_, &settings) != 0) {
            return false;
        }
        cfmakeraw(&settings);
        speed_t speed = powerwriter_baud_to_speed(baudrate);
        cfsetispeed(&settings, speed);
        cfsetospeed(&settings, speed);
        settings.c_cflag |= (CLOCAL | CREAD);
        settings.c_cflag &= ~CSTOPB;
        settings.c_cflag &= ~PARENB;
        settings.c_cflag &= ~CSIZE;
        settings.c_cflag |= CS8;
        settings.c_cc[VMIN] = 0;
        settings.c_cc[VTIME] = 0;
        return tcsetattr(fd_, TCSANOW, &settings) == 0;
    }

    void reader_loop()
    {
        uint8_t buffer[4096];
        while (running_) {
            struct pollfd descriptor;
            descriptor.fd = fd_;
            descriptor.events = POLLIN;
            descriptor.revents = 0;
            int ready = ::poll(&descriptor, 1, 50);
            if (ready <= 0) {
                continue;
            }
            ssize_t received = ::read(fd_, buffer, sizeof(buffer));
            if (received > 0 && receiver_) {
                receiver_(buffer, (size_t)received);
            } else if (received < 0 && errno != EAGAIN && errno != EINTR) {
                break;
            }
        }
    }

    int fd_ = -1;
    std::atomic<bool> running_;
    std::mutex write_lock_;
    Receiver receiver_;
    std::thread thread_;
};

Transport* powerwriter_open_serial_transport(const std::string& port, int baudrate,
                                             Transport::Receiver receiver)
{
    return new PosixSerialTransport(port, baudrate, std::move(receiver));
}

static std::string powerwriter_read_text(const std::string& path)
{
    FILE* file = fopen(path.c_str(), "rb");
    if (!file) {
        return std::string();
    }
    char buffer[256];
    size_t size = fread(buffer, 1, sizeof(buffer) - 1, file);
    fclose(file);
    std::string text(buffer, size);
    while (!text.empty() && (text.back() == '\n' || text.back() == '\r')) {
        text.pop_back();
    }
    return text;
}

static bool powerwriter_linux_usb_info(const std::string& device, std::string& vid_pid,
                                       std::string& description)
{
#if defined(__linux__)
    char resolved[PATH_MAX];
    std::string real = realpath(device.c_str(), resolved) ? resolved : device;
    std::string base = real;
    size_t slash = base.find_last_of('/');
    if (slash != std::string::npos) {
        base = base.substr(slash + 1);
    }
    std::string current = "/sys/class/tty/" + base + "/device";
    char current_resolved[PATH_MAX];
    if (realpath(current.c_str(), current_resolved)) {
        current = current_resolved;
    }
    struct stat status {};
    if (stat(current.c_str(), &status) != 0 || !S_ISDIR(status.st_mode)) {
        size_t parent = real.find_last_of('/');
        current = parent == std::string::npos ? "/" : real.substr(0, parent);
    }
    for (int depth = 0; depth < 6; ++depth) {
        std::string vendor = powerwriter_read_text(current + "/idVendor");
        std::string product = powerwriter_read_text(current + "/idProduct");
        if (!vendor.empty() && !product.empty()) {
            unsigned vid = 0;
            unsigned pid = 0;
            try {
                vid = (unsigned)std::stoul(vendor, nullptr, 16);
                pid = (unsigned)std::stoul(product, nullptr, 16);
            } catch (...) {
                return false;
            }
            char identifier[16];
            snprintf(identifier, sizeof(identifier), "%04X:%04X", vid, pid);
            vid_pid = identifier;
            std::string name = powerwriter_read_text(current + "/product");
            if (name.empty()) {
                name = powerwriter_read_text(current + "/manufacturer");
            }
            if (!name.empty()) {
                description = name;
            }
            return true;
        }
        size_t parent = current.find_last_of('/');
        if (parent == std::string::npos || parent == 0) {
            break;
        }
        current = current.substr(0, parent);
    }
#else
    (void)device;
    (void)vid_pid;
    (void)description;
#endif
    return false;
}

static std::string powerwriter_real_path(const std::string& path)
{
    char resolved[PATH_MAX];
    if (realpath(path.c_str(), resolved)) {
        return resolved;
    }
    return path;
}

static void powerwriter_add_serial_port(std::vector<SerialPortItem>& items,
                                        std::vector<std::string>& seen,
                                        const std::string& device)
{
    std::string real = powerwriter_real_path(device);
    if (std::find(seen.begin(), seen.end(), real) != seen.end()) {
        return;
    }
    seen.push_back(real);
    SerialPortItem item;
    item.device = device;
    item.description = "serial port";
    item.hwid = real;
    powerwriter_linux_usb_info(device, item.vid_pid, item.description);
    std::string text = item.description + " " + item.hwid;
    std::transform(text.begin(), text.end(), text.begin(),
                   [](unsigned char ch) { return (char)tolower(ch); });
    item.is_powerwriter = item.vid_pid == "0D28:0204" ||
                          text.find("powerwriter") != std::string::npos ||
                          text.find("icworkshop") != std::string::npos;
    items.push_back(item);
}

static void powerwriter_collect_dev_prefix(std::vector<SerialPortItem>& items,
                                           std::vector<std::string>& seen,
                                           const char* prefix)
{
    DIR* directory = opendir("/dev");
    if (!directory) {
        return;
    }
    std::vector<std::string> matches;
    struct dirent* entry;
    while ((entry = readdir(directory)) != nullptr) {
        std::string name = entry->d_name;
        if (name.rfind(prefix, 0) == 0) {
            matches.push_back("/dev/" + name);
        }
    }
    closedir(directory);
    std::sort(matches.begin(), matches.end());
    for (const auto& match : matches) {
        powerwriter_add_serial_port(items, seen, match);
    }
}

std::vector<SerialPortItem> powerwriter_list_ports()
{
    std::vector<SerialPortItem> items;
    std::vector<std::string> seen;
#if defined(__APPLE__)
    powerwriter_collect_dev_prefix(items, seen, "cu.");
    powerwriter_collect_dev_prefix(items, seen, "tty.");
#else
    DIR* by_id = opendir("/dev/serial/by-id");
    if (by_id) {
        std::vector<std::string> matches;
        struct dirent* entry;
        while ((entry = readdir(by_id)) != nullptr) {
            std::string name = entry->d_name;
            if (name == "." || name == "..") {
                continue;
            }
            matches.push_back("/dev/serial/by-id/" + name);
        }
        closedir(by_id);
        std::sort(matches.begin(), matches.end());
        for (const auto& match : matches) {
            powerwriter_add_serial_port(items, seen, match);
        }
    }
    powerwriter_collect_dev_prefix(items, seen, "ttyUSB");
    powerwriter_collect_dev_prefix(items, seen, "ttyACM");
    powerwriter_collect_dev_prefix(items, seen, "ttyAMA");
    powerwriter_collect_dev_prefix(items, seen, "ttyS");
#endif
    return items;
}

#endif
