#include "engine/object_corner.hpp"

#include "engine/file.hpp"
#include "engine/file_path.hpp"
#include "engine/file_system.hpp"
#include "engine/text_format.hpp"
#include "engine/wavefront_export.hpp"

#include <cstddef>
#include <cstdint>
#include <string>

namespace engine {
std::size_t ObjectCorner::as_index(std::int32_t value) {
    return static_cast<std::size_t>(static_cast<std::uint32_t>(value));
}

void ObjectCorner::write(File* file, std::string& text) const {
    format_text(text, " %zu/%zu/%zu", as_index(position), as_index(texture), as_index(normal));
    file->write_text(text.c_str(), false);
}
}
