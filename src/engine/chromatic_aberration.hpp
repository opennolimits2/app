#pragma once

namespace engine {
struct ChromaticAberration {
    float scale = 1;
    float strength = 0;

    static ChromaticAberration& instance();
};
}
