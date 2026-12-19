#include "nolimits/edit_view_draw_options.hpp"

namespace nolimits {
void EditViewDrawOptions::reset() {
    control_polygon = true;
    wireframe_track = true;
    vertices = true;
    roll_points = true;
    separators = true;
    additional = true;
    overlay = false;
    terrain = true;
    scenery = true;
    supports = true;
    support_nodes = true;
    spaths = true;
}
}
