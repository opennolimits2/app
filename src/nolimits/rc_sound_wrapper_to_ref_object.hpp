#pragma once

#include "nolimits/rc_sound.hpp"
#include "engine/ref_object.hpp"

#include <memory>

namespace nolimits {

struct RCSoundWrapperToRefObject : engine::RefObject {
    std::shared_ptr<RCSound> sound;
};

}
