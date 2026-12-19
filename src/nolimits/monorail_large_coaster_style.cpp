#include "nolimits/monorail_large_coaster_style.hpp"

#include "engine/file_path.hpp"
#include "nolimits/final_render_resources.hpp"

namespace nolimits {
engine::FilePath MonorailLargeCoasterStyle::style_file_name() const {
    return engine::FilePath("monorail_large/coasterstyle.xml");
}
}
