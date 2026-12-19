#include "engine/prog_mesh_index_list.hpp"

#include "engine/allege.hpp"
#include "engine/prog_mesh_object.hpp"
#include "engine/shader.hpp"
#include "engine/vertex_buffer.hpp"

#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>

namespace engine {
namespace {
constexpr std::size_t FACE_COUNT_LIMIT = static_cast<std::size_t>(std::numeric_limits<std::ptrdiff_t>::max() / 3) + 1;
}

ProgMeshIndexList::ProgMeshIndexList(std::shared_ptr<Shader> const& shader, std::shared_ptr<VertexBuffer> const& vertex_buffer,
                                     ProgMeshSubObject const& sub_object)
    : layout(shader.get()->find_or_create_vertex_input_layout(vertex_buffer, 0)) {
    auto const face_count = sub_object.faces.size();
    if (face_count >= FACE_COUNT_LIMIT) {
        Tools::intern_error("Too many faces");
    }
    auto const index_total = static_cast<std::int32_t>(face_count * 3);
    indices.reserve(static_cast<std::uint32_t>(index_total));
    for (auto const& face : sub_object.faces) {
        indices.insert(indices.end(), face.vertices.begin(), face.vertices.end());
    }
    index_count = index_total;
}
}
