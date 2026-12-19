#include "nolimits/element_vertex.hpp"

#include "engine/matrix.hpp"
#include "nolimits/main_application.hpp"

#include <vector>

namespace nolimits {

void append_element_vertex(std::vector<ElementVertex>& vertices, double x, double y, double z, double weight, bool strict) {
    vertices.push_back(ElementVertex{.position = {.x = x, .y = y, .z = z, .w = weight}, .strict = strict});
}

}
