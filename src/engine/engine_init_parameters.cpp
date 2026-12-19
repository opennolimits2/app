#include "engine/engine_init_parameters.hpp"

#include "engine/engine_initialization.hpp"
#include "engine/sound_layer.hpp"
#include "engine/sound_layer_impl.hpp"

#include <cstdint>
#include <memory>
#include <new>

namespace engine {

std::int32_t start_engine(EngineInitParameters const* parameters) {
    auto const sound_layer_requested = parameters->sound_layer_enabled;
    auto const result = initialize_engine(parameters);
    if (!sound_layer_requested || result != 0) {
        return result;
    }
    if (!parameters->sound_layer_enabled || SoundLayer::instance() != nullptr) {
        return result;
    }
    SoundLayer::instance_owner() = std::make_unique<SoundLayerImpl>();
    return result;
}

EngineInitParameters& EngineInitParameters::instance() {
    static EngineInitParameters parameters;
    return parameters;
}
}
