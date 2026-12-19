#pragma once

#include "engine/ref_object.hpp"

namespace engine {

struct Runnable : RefObject {
    virtual void run() = 0;
};

}
