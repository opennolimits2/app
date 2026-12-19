#pragma once

#include "engine/intrusive_pointer.hpp"

#include <cstdint>
#include <vector>

namespace engine::gui {
struct GUIObject;
struct View;

struct GUIObjectIteratorCallback {
    virtual ~GUIObjectIteratorCallback() = default;

    bool continues = true;

    virtual void begin();
    virtual void visit(GUIObject* object) = 0;
    virtual void end();
    virtual bool descends_into(View* view);
};
}
