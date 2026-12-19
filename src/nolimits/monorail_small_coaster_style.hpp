#pragma once

#include "engine/file_path.hpp"
#include "nolimits/coaster_style.hpp"

namespace nolimits {
struct MonorailSmallCoasterStyle : CoasterStyle {
    using CoasterStyle::CoasterStyle;

    engine::FilePath style_file_name() const override;
};
}
