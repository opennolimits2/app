#pragma once

#include "engine/intrusive_pointer.hpp"

#include <cstdint>
#include <vector>

namespace engine::gui {
struct View;

struct ViewIteratorCallback {
    virtual ~ViewIteratorCallback() = default;

    bool continues = true;

    virtual void begin();
    virtual void visit(View* view) = 0;
    virtual void end();
    virtual bool descends_into(View* view);
};
}
