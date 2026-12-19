#include "nolimits/final_render_resources.hpp"

namespace nolimits {

engine::FilePath nolimits2_resource_path() {
    engine::FilePath path;
    path.append_component("nolimits2");
    return path;
}

}
