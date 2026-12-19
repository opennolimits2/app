#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace engine {

struct Socket {
    std::int32_t handle = -1;
    std::int32_t error = 0;
    bool ipv6 = false;

    bool is_invalid() const;
    bool shutdown();
    std::int32_t close();
    std::int32_t set_no_delay() const;
    Socket accept_connection() const;
    std::int64_t receive(void* buffer, std::int32_t size);
    bool send(void const* data, std::int32_t size);
    std::string error_text() const;
};

void release_socket_library();
bool acquire_socket_library();
Socket listen_socket(std::uint16_t port, std::string& error);

}
