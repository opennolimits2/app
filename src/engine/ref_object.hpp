#pragma once

#include "engine/base_object.hpp"

#include <cstdint>

namespace engine {

struct RefObject : BaseObject {
    ~RefObject() override;
    std::int32_t release_counting();

    std::int32_t reference_count = 1;

private:
    template <typename Object>
    friend class IntrusivePointer;

    virtual void release();
    void retain();
};
}
