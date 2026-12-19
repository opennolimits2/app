#include "engine/collada/document.hpp"

#include "engine/collada/model_conversion.hpp"

#include <array>
#include <memory>
#include <string>

namespace engine::collada {
void Shading::attach_texture(std::string const& image_identifier) {
    diffuse.color.reset();
    diffuse.texture = std::make_unique<Texture>();
    diffuse.texture->texture = image_identifier;
    diffuse.texture->texture.append("-sampler");
    diffuse.texture->texcoord.assign("CHANNEL0");
}
}
