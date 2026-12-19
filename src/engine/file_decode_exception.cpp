#include "engine/file_decode_exception.hpp"

#include <string>
#include <utility>

namespace engine {

FileDecodeException::FileDecodeException(char const* text) : message(text) {}

FileDecodeException::FileDecodeException(std::string&& text) : message(std::move(text)) {}

char const* FileDecodeException::what() const noexcept {
    return message.c_str();
}

}
