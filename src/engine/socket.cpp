#include "engine/socket.hpp"

#include "engine/text_format.hpp"

#include <cstdint>
#include <string>

#if defined(_WIN32)
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

#include <array>
#include <cerrno>
#include <cstddef>
#include <cstdio>
#include <system_error>

namespace engine {
namespace {
std::int32_t socket_library_users = 0;

#if defined(_WIN32)
constexpr auto shutdown_both_directions = SD_BOTH;

std::int32_t last_socket_error() {
    return WSAGetLastError();
}

std::int32_t close_socket(std::int32_t handle) {
    return closesocket(handle);
}

bool start_socket_library() {
    WSADATA information;
    return WSAStartup(MAKEWORD(2, 2), &information) == 0;
}

void stop_socket_library() {
    WSACleanup();
}
#else
constexpr auto shutdown_both_directions = SHUT_RDWR;

std::int32_t last_socket_error() {
    return errno;
}

std::int32_t close_socket(std::int32_t handle) {
    return ::close(handle);
}

bool start_socket_library() {
    return true;
}

void stop_socket_library() {}
#endif
}

bool Socket::is_invalid() const {
    return handle == -1;
}

bool Socket::shutdown() {
    if (handle == -1) {
        return false;
    }
    auto const result = ::shutdown(handle, shutdown_both_directions);
    if (result == -1) {
        error = last_socket_error();
    }
    return result != -1;
}

std::int32_t Socket::close() {
    if (handle == -1) {
        return handle;
    }
    return close_socket(handle);
}

std::int32_t Socket::set_no_delay() const {
    std::int32_t const enabled = 1;
    return setsockopt(handle, IPPROTO_TCP, TCP_NODELAY, reinterpret_cast<char const*>(&enabled), sizeof(enabled));
}

Socket Socket::accept_connection() const {
    if (handle == -1) {
        return {.handle = handle, .error = 0, .ipv6 = ipv6};
    }
    auto const accepted = static_cast<std::int32_t>(::accept(handle, nullptr, nullptr));
    if (accepted == -1) {
        return {.handle = -1, .error = last_socket_error(), .ipv6 = ipv6};
    }
    return {.handle = accepted, .error = 0, .ipv6 = ipv6};
}

std::int64_t Socket::receive(void* buffer, std::int32_t size) {
    std::int64_t const received = ::recv(handle, static_cast<char*>(buffer), size, 0);
    if (received == -1) {
        error = last_socket_error();
        return received;
    }
    error = static_cast<std::int32_t>(received);
    return received;
}

bool Socket::send(void const* data, std::int32_t size) {
    std::int64_t const sent = ::send(handle, static_cast<char const*>(data), size, 0);
    if (sent == -1) {
        error = last_socket_error();
    }
    return sent != -1;
}

std::string Socket::error_text() const {
    std::string text;
    if (error != 0) {
        text.assign(std::system_category().message(error));
    }
    return text;
}

bool acquire_socket_library() {
    if (socket_library_users == 0 && !start_socket_library()) {
        return false;
    }
    ++socket_library_users;
    return socket_library_users != 0;
}

Socket listen_socket(std::uint16_t port, std::string& error) {
    constexpr std::int32_t NO_SOCKET = -1;
    error.clear();
    addrinfo* addresses = nullptr;
    auto accepted = NO_SOCKET;
    auto listener = NO_SOCKET;
    auto ipv6 = false;
    auto const finish = [&] {
        if (addresses != nullptr) {
            freeaddrinfo(addresses);
            addresses = nullptr;
        }
        if (listener != NO_SOCKET) {
            ::shutdown(listener, shutdown_both_directions);
            close_socket(listener);
        }
        return Socket{.handle = accepted, .error = 0, .ipv6 = ipv6};
    };
    if (socket_library_users == 0) {
        error.assign("not initialized");
        return finish();
    }
    std::array<char, 0x100> service{};
    std::snprintf(service.data(), service.size(), "%u", static_cast<std::uint32_t>(port));
    addrinfo hints{};
    hints.ai_flags = AI_PASSIVE;
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_protocol = IPPROTO_TCP;
    if (auto const status = getaddrinfo(nullptr, service.data(), &hints, &addresses); status != 0) {
        format_text(error, "getaddrinfo failed with error: %d", static_cast<std::uint64_t>(status));
        return finish();
    }
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(port);
    auto const created = static_cast<std::int32_t>(socket(AF_INET, SOCK_STREAM, 0));
    if (created == -1) {
        error.assign("socket failed");
        return finish();
    }
    std::int32_t const enabled = 1;
    setsockopt(created, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<char const*>(&enabled), sizeof(enabled));
    if (bind(created, reinterpret_cast<sockaddr const*>(&address), sizeof(address)) < 0) {
        error.assign("bind failed");
        listener = created;
        return finish();
    }
    if (listen(created, 0x80) == -1) {
        format_text(error, "listen failed with error: %d", static_cast<std::uint64_t>(last_socket_error()));
        listener = created;
        return finish();
    }
    accepted = created;
    ipv6 = addresses->ai_family == AF_INET6;
    return finish();
}

void release_socket_library() {
    if (socket_library_users == 0) {
        return;
    }
    --socket_library_users;
    if (socket_library_users == 0) {
        stop_socket_library();
    }
}
}
