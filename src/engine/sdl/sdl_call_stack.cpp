#include "engine/runtime_exception.hpp"

#include <cstddef>

#if __has_include(<execinfo.h>)
#include <execinfo.h>
#endif

#include <array>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <string>
#include <vector>

namespace engine {

void RuntimeException::capture_call_stack() {
    stack_trace.clear();
#if __has_include(<execinfo.h>)
    constexpr std::size_t MAXIMUM_FRAMES = 128;
    std::array<void*, MAXIMUM_FRAMES> frames;
    auto const count = backtrace(frames.data(), static_cast<int>(frames.size()));
    if (count <= 1) {
        return;
    }
    std::unique_ptr<char*, decltype(&std::free)> const symbols(backtrace_symbols(frames.data(), count), &std::free);
    if (symbols == nullptr) {
        return;
    }
    stack_trace.reserve(static_cast<std::size_t>(count));
    for (int index = 1; index < count; ++index) {
        std::string const text = symbols.get()[index];
        if (!text.empty()) {
            stack_trace.push_back(text);
        }
    }
#endif
}

}
