#include "engine/autodesk/texture_map_3ds.hpp"

#include "engine/autodesk/autodesk_reader.hpp"
#include "engine/file_path.hpp"
#include "engine/scene_model_loading.hpp"

#include <string>

namespace engine {
bool autodesk::TextureMap_3DS::has_file_name() const {
    return !file_name.empty();
}
}

namespace engine::autodesk {
void TextureMap_3DS::set_file_name(char const* text) {
    file_name.assign(text);
}
}
