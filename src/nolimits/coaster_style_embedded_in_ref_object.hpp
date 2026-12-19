#pragma once

#include "engine/ref_object.hpp"

#include <memory>

namespace nolimits {
struct CoasterStyle;

struct CoasterStyleEmbeddedInRefObject : engine::RefObject {
    explicit CoasterStyleEmbeddedInRefObject(std::shared_ptr<CoasterStyle> const& embedded);

    std::shared_ptr<CoasterStyle> style;
};
}
