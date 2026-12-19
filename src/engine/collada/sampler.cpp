#include "engine/collada/document.hpp"

#include "engine/collada/model_conversion.hpp"

#include <array>
#include <memory>
#include <string>
#include <vector>

namespace engine::collada {
void Sampler::add_input(char const* semantic, std::string const& source_identifier) {
    inputs.push_back(std::make_unique<Input>());
    auto& input = *inputs.back();
    input.semantic.assign(semantic);
    input.source.assign("#");
    input.source.append(source_identifier.data(), source_identifier.size());
}
}
