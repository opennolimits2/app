#pragma once

#include "engine/ref_object.hpp"

namespace engine {
struct ConsoleMessage;
}

namespace engine::messages {
struct MessageHandler : RefObject {
    virtual void handle_message(ConsoleMessage const* message);
};
}
