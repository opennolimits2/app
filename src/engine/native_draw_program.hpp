#pragma once

namespace engine {
struct NativeDrawProgram {
    virtual ~NativeDrawProgram() = default;
    virtual bool equals(NativeDrawProgram const& other) const = 0;
};
}
