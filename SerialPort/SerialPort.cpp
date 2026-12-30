#include "SerialPort.h"

#include <cerrno>
#include <cstddef>
#include <fcntl.h>
#include <unistd.h>
#include <termios.h>

std::optional<SerialPort::ERROR> SerialPort::open(const std::string& path, speed_t baud_rate){
    // close existing port to prevent against leaking the old fd
    close_port();

    this->fd_ = ::open(path.c_str(), O_RDWR | O_NOCTTY | O_NONBLOCK);

    if (this->fd_ == -1) {
        return SerialPort::ERROR::FAILURE_TO_OPEN_PORT;
    }

    // O_NONBLOCK was only needed while opening, clear it so read can wait for data
    const int flags = fcntl(this->fd_, F_GETFL);
    if (flags == -1 or fcntl(this->fd_, F_SETFL, flags & ~O_NONBLOCK) == -1) {
        close_port();
        return SerialPort::ERROR::FAILURE_TO_CONFIGURE_PORT;
    }

    termios settings{};
    if (tcgetattr(this->fd_, &settings) == -1) {
        close_port();
        return SerialPort::ERROR::FAILURE_TO_CONFIGURE_PORT;
    }

    // raw mode, so bytes are never echoed, translated or treated as control characters
    cfmakeraw(&settings);

    // 8 data bits, no parity, 1 stop bit, no flow control
    settings.c_cflag |= CS8 | CLOCAL | CREAD;
    settings.c_cflag &= ~(PARENB | CSTOPB | CRTSCTS);

    // read returns once any data arrives, or after 1 tenth of a second without any
    settings.c_cc[VMIN] = 0;
    settings.c_cc[VTIME] = 1;

    // apply the settings, then discard anything received before they were in place
    if (cfsetspeed(&settings, baud_rate) == -1
        or tcsetattr(this->fd_, TCSANOW, &settings) == -1
        or tcflush(this->fd_, TCIFLUSH) == -1) {
        close_port();
        return SerialPort::ERROR::FAILURE_TO_CONFIGURE_PORT;
    }

    return std::nullopt;
}

std::optional<SerialPort::ERROR> SerialPort::read(std::span<std::byte> buffer, size_t& bytesRead){
    bytesRead = 0;

    if (this->fd_ == -1) {
        return SerialPort::ERROR::PORT_NOT_OPEN;
    }

    // EINTR means a signal interrupted the call, so try again
    ssize_t result = -1;
    do {
        result = ::read(this->fd_, buffer.data(), buffer.size());
    } while (result == -1 and errno == EINTR);

    if (result == -1) {
        return SerialPort::ERROR::FAILURE_TO_READ;
    }

    bytesRead = static_cast<size_t>(result);
    return std::nullopt;
}

std::optional<SerialPort::ERROR> SerialPort::write(std::span<const std::byte> data){
    if (this->fd_ == -1) {
        return SerialPort::ERROR::PORT_NOT_OPEN;
    }

    // one call may only send part of the data
    while (!data.empty()) {
        const ssize_t written = ::write(this->fd_, data.data(), data.size());

        if (written == -1 and errno == EINTR) {
            continue;
        }
        if (written <= 0) {
            return SerialPort::ERROR::FAILURE_TO_WRITE;
        }

        data = data.subspan(static_cast<size_t>(written));
    }

    return std::nullopt;
}

void SerialPort::close_port(){
    if (this->fd_ != -1){
        close(this->fd_);
        // prevents closing the same fd twice
        this->fd_ = -1;
    }
}






SerialPort::~SerialPort(){
    close_port();
}
