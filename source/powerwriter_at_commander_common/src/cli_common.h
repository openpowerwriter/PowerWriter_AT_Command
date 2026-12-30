/**
 * @file    cli_common.h
 * @brief   Shared types and helpers for the native C++ CLI.
 * @author  cshsoft (csh@icworkshop.com)
 * @copyright MIT License (commercial use permitted)
 *
 * SPDX-License-Identifier: MIT
 */
#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <vector>

extern "C" {
#include "powerwriter_at_api.h"
}

/** @brief One entry of the AT error table. */
struct PowerWriterErrorEntry {
    int value;           /**< Error code. */
    const char* name;    /**< C-style error name. */
    const char* message; /**< Human-readable description. */
};

/** @brief Return the C-style error name, or "Unknown". */
std::string powerwriter_error_name(int code);
/** @brief Return the human-readable description for an error code. */
std::string powerwriter_describe_error(int code);
/** @brief Format an error code and description as "[XXXX] : description". */
std::string powerwriter_format_error(int code);

#if defined(_WIN32)
/** @brief Convert a UTF-8 path to the wide form expected by MSVC file streams. */
std::wstring powerwriter_utf8_path(const std::string& path);
#endif
/** @brief Format bytes as a hexadecimal and ASCII dump. */
std::string powerwriter_hexdump(const uint8_t* data, size_t size, uint32_t base = 0);
/** @brief Format a writer configuration as multi-line text. */
std::string powerwriter_describe_config(const S_ATCmdRspWriterCfg& config);
/** @brief Convert a fixed-size, NUL-padded field to std::string. */
std::string powerwriter_fixed_string(const uint8_t* data, size_t size);

/** @brief Byte-stream transport abstraction (serial or TCP). */
class Transport {
public:
    using Receiver = std::function<void(const uint8_t*, size_t)>; /**< Byte receiver callback. */
    virtual ~Transport() = default;
    /** @brief Write bytes to the transport. */
    virtual bool write(const uint8_t* data, size_t size) = 0;
    /** @brief Close the transport and join the reader thread. */
    virtual void close() = 0;
    /** @brief Whether the transport is open. */
    virtual bool is_open() const = 0;
    /** @brief Switch the serial baud rate (no-op for TCP). */
    virtual bool set_baudrate(int baudrate) = 0;
};

/** @brief One detected serial port. */
struct SerialPortItem {
    std::string device;      /**< Device path or COM name. */
    std::string description; /**< Human-readable description. */
    std::string vid_pid;     /**< USB VID:PID when available. */
    std::string hwid;        /**< Hardware identifier. */
    bool is_powerwriter = false; /**< Whether the port looks like a PowerWriter. */
};

/** @brief Open a serial transport; throws std::runtime_error on failure. */
Transport* powerwriter_open_serial_transport(const std::string& port, int baudrate,
                                             Transport::Receiver receiver);
/** @brief Open a TCP test transport; throws std::runtime_error on failure. */
Transport* powerwriter_open_tcp_transport(const std::string& endpoint,
                                          Transport::Receiver receiver);
/** @brief Enumerate serial ports on the current platform. */
std::vector<SerialPortItem> powerwriter_list_ports();

/** @brief Validated I2C command parameters prepared by the precheck phase. */
struct PowerWriterI2cState {
    bool prepared = false;           /**< Whether precheck populated this state. */
    int64_t slave_address = 0;       /**< Unshifted 7-bit or 10-bit slave address. */
    int64_t access_address = 0;    /**< Access-address prefix value. */
    int64_t access_address_length = 1;     /**< Access-address prefix byte count, 0..4. */
    int64_t clock_khz = 0;           /**< Requested SCL clock in kHz (0 = default). */
    int64_t timeout_ms = 0;          /**< Requested bus timeout in ms (0 = default). */
    int64_t index = 0;               /**< Device-side auxiliary index, 0..0xFFFFFFFF. */
    int64_t length = 0;              /**< Requested read length or effective write length. */
    bool ten_bit = false;            /**< Whether 10-bit slave addressing is selected. */
    bool no_repeated_start = false;  /**< Whether reads use STOP+START instead of Repeated START. */
    std::vector<uint8_t> write_data; /**< Validated I2C write payload. */
};

/** @brief Validated target checksum parameters prepared by the precheck phase. */
struct PowerWriterTargetChecksumState {
    bool prepared = false;  /**< Whether precheck populated this state. */
    int64_t timeout_ms = 3000; /**< Device-side operation timeout in ms (0 = default). */
    int64_t index = 0;      /**< Device-side auxiliary index, 0..0xFFFFFFFF. */
};

/** @brief Validated target action parameters prepared by the precheck phase. */
struct PowerWriterTargetActionState {
    bool prepared = false;   /**< Whether precheck populated this state. */
    int64_t timeout_ms = 3000; /**< Device-side action timeout in ms (0 = default). */
    int64_t index = 0;       /**< Device-side auxiliary index, 0..0xFFFFFFFF. */
    int64_t mode = 0;        /**< Device-defined test mode selector, 0..0xFFFFFFFF. */
    int64_t bus = 0;         /**< Device-defined bus selector, 0..0xFFFFFFFF. */
    int64_t scl_pulses = 0;  /**< SCL pulse count, 0..255 (0 = default 9). */
};

/** @brief Parsed command-line options shared by all commands. */
struct CliOptions {
    std::string port;                    /**< Serial port or tcp:// endpoint. */
    int baudrate = 9600;                 /**< AT baud rate. */
    bool encrypt = false;                /**< Enable encrypted session. */
    std::string encrypt_key;             /**< AES key as hex text. */
    std::string encrypt_iv;              /**< AES IV as hex text. */
    bool debug = false;                  /**< Debug logging. */
    bool quiet = false;                  /**< Suppress info logging. */
    bool assume_yes = false;             /**< Skip destructive confirmation. */
    bool cpp_style = false;              /**< C++ flat-flag style command. */
    std::string command;                 /**< Command or flat flag. */
    std::map<std::string, std::string> values; /**< Named option values. */
    std::vector<std::string> positional; /**< Positional arguments. */
    PowerWriterI2cState i2c;             /**< Validated I2C state prepared by precheck. */
    PowerWriterTargetChecksumState checksum; /**< Validated target checksum state. */
    PowerWriterTargetActionState action; /**< Validated target action state. */
};

/** @brief Open AT channel plus its byte-stream transport. */
struct PowerWriterDevice {
    S_ATChannel channel{};            /**< AT core channel state. */
    Transport* transport = nullptr;   /**< Active transport. */
    bool initialized = false;         /**< Whether the channel is initialized. */
    bool encrypt = false;             /**< Whether encryption is enabled. */
    bool debug = false;               /**< Whether [Debug] logging is enabled. */
    bool quiet = false;               /**< Whether [Info] logging is suppressed. */
    std::string port;                 /**< Opened port description. */
    int baudrate = 9600;              /**< Current baud rate. */

    PowerWriterDevice() = default;
    ~PowerWriterDevice() { close(); }
    /** @brief Open the transport and initialize the AT channel. */
    bool open(const CliOptions& options, std::string& error);
    /** @brief Close the transport and release the channel. */
    void close();
    /** @brief Last AT error code. */
    int last_error() const;
    /** @brief Last AT error description. */
    std::string last_error_text() const;
};

/** @brief Currently open device, used by the C core stream callback. */
extern PowerWriterDevice* g_powerwriter_device;

/** @brief Shared entry point used by the thin platform main.cpp files. */
int powerwriter_cli_main(int argc, char** argv);

/** @brief Parse "0x..." or decimal; returns false on malformed input. */
bool powerwriter_parse_integer(const std::string& text, uint32_t& value);
/** @brief Parse 32 hexadecimal digits into a 16-byte key or IV. */
bool powerwriter_parse_aes_material(const std::string& text, uint8_t output[16]);
/** @brief Read an entire file into memory. */
bool powerwriter_read_file(const std::string& path, std::vector<uint8_t>& data);
/** @brief Write bytes to a file. */
bool powerwriter_write_file(const std::string& path, const uint8_t* data, size_t size);
/** @brief Whether the path exists and refers to a regular file. */
bool powerwriter_is_regular_file(const std::string& path);

/**
 * @brief Parse hexadecimal byte text with the Python reference rules.
 *
 * Whitespace, commas, colons, hyphens and case-insensitive "0x" prefixes are
 * ignored. An empty or separator-only string yields an empty byte vector.
 *
 * @param[in]  text  Hexadecimal byte text.
 * @param[out] data  Parsed bytes; cleared before parsing.
 * @param[out] error Human-readable reason on failure.
 * @return true on success; false when the digit count is odd or a character
 *         is not a hexadecimal digit.
 */
bool powerwriter_parse_hex_bytes(const std::string& text, std::vector<uint8_t>& data,
                                 std::string& error);
