#pragma once

#include "engine/error_object.hpp"
#include "engine/file_path.hpp"
#include "engine/matrix.hpp"
#include "nolimits/element.hpp"
#include "nolimits/element_vertex.hpp"
#include "nolimits/park_file.hpp"

#include <vector>

namespace nolimits {
struct ElementDraft {
    std::vector<ElementVertex> vertices;
    std::vector<ElementRollFrame> roll_frames;

    void transform_element_draft(bool mirror, engine::Matrix4x3rm<double> const& placement, bool full_orientation, bool reverse, double scale);

private:
    void transform_vertices(engine::Matrix4x3rm<double> const& matrix);
    void transform_roll_frames(engine::Matrix4x3rm<double> const& matrix);
    void reverse_draft();
};
}
