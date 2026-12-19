#pragma once

#include "engine/native_draw_program.hpp"

#include <memory>

namespace engine {
struct NativeDrawCommand {
    std::shared_ptr<NativeDrawProgram const> program;

    bool operator==(NativeDrawCommand const& other) const;
};
}
