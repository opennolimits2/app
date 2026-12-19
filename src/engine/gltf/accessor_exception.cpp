#include "engine/gltf/accessor_exception.hpp"

#include <string>
#include <utility>

namespace engine::gltf {

AccessorException::AccessorException(char const* text) : message(text) {
}

AccessorException::AccessorException(std::string&& text) : message(std::move(text)) {
}

char const* AccessorException::what() const noexcept {
    return message.c_str();
}

}
