#pragma once

#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <termios.h>

class SerialPort{
    public:
        enum class ERROR {
            FAILURE_TO_OPEN_PORT,
            FAILURE_TO_CONFIGURE_PORT,
            PORT_NOT_OPEN,
            FAILURE_TO_READ,
            FAILURE_TO_WRITE,
        };

        // starts closed, call open to connect
        SerialPort() = default;
        // closes the port
        ~SerialPort();

        // two copies would both close the same fd
        // copy constructor
        SerialPort(const SerialPort&) = delete;
        // copy assignment
        SerialPort& operator=(const SerialPort&) = delete;

        // closes the current port first if there is one
        std::optional<ERROR> open(const std::string& path, speed_t baud_rate = B115200);

        // waits up to about 100 ms for data, then fills in as much of the buffer as has arrived
        // bytesRead is 0 if nothing arrived in time, which is not an error
        std::optional<ERROR> read(std::span<std::byte> buffer, size_t& bytesRead);

        // sends all of the data, waiting if the port is busy
        std::optional<ERROR> write(std::span<const std::byte> data);

        // does nothing if the port is already closed
        void close_port();

    private:
        // -1 when closed
        int fd_{-1};
};

