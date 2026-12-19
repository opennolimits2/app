#include "engine/opengl/state_uniform_block.hpp"

namespace engine::opengl {
StateUniformBlock& StateUniformBlock::instance() {
    static StateUniformBlock block = {};
    return block;
}
}
