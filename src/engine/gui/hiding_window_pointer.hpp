#pragma once

#include "engine/intrusive_pointer.hpp"

#include <cstddef>
#include <utility>

namespace engine::gui {
template <typename WindowType>
class HidingWindowPointer {
public:
    HidingWindowPointer() = default;
    HidingWindowPointer(HidingWindowPointer const&) = delete;
    HidingWindowPointer& operator=(HidingWindowPointer const&) = delete;

    ~HidingWindowPointer() {
        reset();
    }

    HidingWindowPointer& operator=(IntrusivePointer<WindowType>&& replacement) {
        if (window != replacement) {
            reset();
            window = std::move(replacement);
        }
        return *this;
    }

    void reset() {
        if (window != nullptr && window->shown && !window->fading_out) {
            window->hide();
        }
        window.reset();
    }

    WindowType* get() const {
        return window.get();
    }

    WindowType* operator->() const {
        return window.get();
    }

    explicit operator bool() const {
        return window != nullptr;
    }

    bool operator==(std::nullptr_t) const {
        return window == nullptr;
    }

private:
    IntrusivePointer<WindowType> window;
};
}
