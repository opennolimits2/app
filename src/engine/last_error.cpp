#include "engine/last_error.hpp"

#include <string>

namespace engine {

void LastError::set(char const* text) {
    taken = false;
    message.assign(text);
}

std::string const& LastError::take() {
    if (taken) {
        message.clear();
        return message;
    }
    taken = true;
    return message;
}

}
