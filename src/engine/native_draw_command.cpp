#include "engine/native_draw_command.hpp"

namespace engine {
bool NativeDrawCommand::operator==(NativeDrawCommand const& other) const {
    if (program == other.program) {
        return true;
    }
    if (program == nullptr || other.program == nullptr) {
        return false;
    }
    return program->equals(*other.program);
}
}
