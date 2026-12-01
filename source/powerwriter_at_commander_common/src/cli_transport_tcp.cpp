/**
 * @file    cli_transport_tcp.cpp
 * @brief   TCP test transport for the device simulator.
 * @author  cshsoft (csh@icworkshop.com)
 * @copyright MIT License (commercial use permitted)
 *
 * SPDX-License-Identifier: MIT
 */
#include "cli_common.h"

#include <atomic>
#include <cerrno>
#include <cstring>
#include <mutex>
#include <stdexcept>
#include <string>
#include <thread>

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
#pragma comment(lib, "ws2_32.lib")
using SocketHandle = SOCKET;
#define POWERWRITER_INVALID_SOCKET INVALID_SOCKET
#else
#include <netdb.h>
#include <sys/socket.h>
#include <unistd.h>
using SocketHandle = int;
#define POWERWRITER_INVALID_SOCKET (-1)
#endif

static void powerwriter_socket_close(SocketHandle socket)
{
#if defined(_WIN32)
    closesocket(socket);
#else
    ::close(socket);
#endif
}

class TcpTransport : public Transport {
public:
    TcpTransport(const std::string& endpoint, Receiver receiver)
        : receiver_(std::move(receiver)), running_(true)
    {
        std::string host = endpoint;
        std::string port = "19000";
        size_t colon = endpoint.find_last_of(':');
        if (colon != std::string::npos) {
            host = endpoint.substr(0, colon);
            port = endpoint.substr(colon + 1);
        }
        socket_ = connect_socket(host, port);
        if (socket_ == POWERWRITER_INVALID_SOCKET) {
            throw std::runtime_error("Cannot connect to simulator " + endpoint);
        }
        thread_ = std::thread([this] { reader_loop(); });
    }

    ~TcpTransport() override { close(); }

    bool write(const uint8_t* data, size_t size) override
    {
        std::lock_guard<std::mutex> lock(write_lock_);
        size_t offset = 0;
        while (offset < size) {
#if defined(_WIN32)
            int sent = send(socket_, reinterpret_cast<const char*>(data + offset),
                            (int)(size - offset), 0);
#else
            ssize_t sent = ::send(socket_, data + offset, size - offset, 0);
#endif
            if (sent <= 0) {
                return false;
            }
            offset += (size_t)sent;
        }
        return true;
    }

    void close() override
    {
        running_ = false;
        if (socket_ != POWERWRITER_INVALID_SOCKET) {
#if defined(_WIN32)
            shutdown(socket_, SD_BOTH);
#else
            ::shutdown(socket_, SHUT_RDWR);
#endif
            powerwriter_socket_close(socket_);
            socket_ = POWERWRITER_INVALID_SOCKET;
        }
        if (thread_.joinable() && thread_.get_id() != std::this_thread::get_id()) {
            thread_.join();
        }
    }

    bool is_open() const override { return running_; }

    bool set_baudrate(int) override { return true; }

private:
    static SocketHandle connect_socket(const std::string& host, const std::string& port)
    {
#if defined(_WIN32)
        static bool initialized = false;
        if (!initialized) {
            WSADATA data;
            WSAStartup(MAKEWORD(2, 2), &data);
            initialized = true;
        }
#endif
        struct addrinfo hints{};
        hints.ai_family = AF_UNSPEC;
        hints.ai_socktype = SOCK_STREAM;
        struct addrinfo* result = nullptr;
        if (getaddrinfo(host.c_str(), port.c_str(), &hints, &result) != 0) {
            return POWERWRITER_INVALID_SOCKET;
        }
        SocketHandle socket = POWERWRITER_INVALID_SOCKET;
        for (struct addrinfo* entry = result; entry != nullptr; entry = entry->ai_next) {
            socket = ::socket(entry->ai_family, entry->ai_socktype, entry->ai_protocol);
            if (socket == POWERWRITER_INVALID_SOCKET) {
                continue;
            }
            if (::connect(socket, entry->ai_addr, (int)entry->ai_addrlen) == 0) {
                break;
            }
            powerwriter_socket_close(socket);
            socket = POWERWRITER_INVALID_SOCKET;
        }
        freeaddrinfo(result);
        return socket;
    }

    void reader_loop()
    {
        uint8_t buffer[65536];
        while (running_) {
#if defined(_WIN32)
            int received = recv(socket_, reinterpret_cast<char*>(buffer), sizeof(buffer), 0);
#else
            ssize_t received = ::recv(socket_, buffer, sizeof(buffer), 0);
#endif
            if (received <= 0) {
                break;
            }
            if (receiver_) {
                receiver_(buffer, (size_t)received);
            }
        }
        running_ = false;
    }

    SocketHandle socket_ = POWERWRITER_INVALID_SOCKET;
    std::atomic<bool> running_;
    std::mutex write_lock_;
    Receiver receiver_;
    std::thread thread_;
};

Transport* powerwriter_open_tcp_transport(const std::string& endpoint, Transport::Receiver receiver)
{
    return new TcpTransport(endpoint, std::move(receiver));
}
