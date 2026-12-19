#include "engine/lightwave/lightwave_object_loader.hpp"

#include <string>
#include <utility>

namespace engine::lightwave {

void throw_file_read_exception() {
    throw LWFileReadException("invalid file");
}

void throw_file_read_exception(std::string&& message) {
    throw LWFileReadException(std::move(message));
}

}
