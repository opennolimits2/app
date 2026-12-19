#include "nolimits/monorail_small_coaster_style.hpp"

#include "engine/file_path.hpp"
#include "nolimits/final_render_resources.hpp"

namespace nolimits {
engine::FilePath MonorailSmallCoasterStyle::style_file_name() const {
    return engine::FilePath("monorail_small/coasterstyle.xml");
}
}
