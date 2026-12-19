#include "nolimits/dynamic_skybox_runnable.hpp"

#include "nolimits/dynamic_skybox_computation.hpp"

namespace nolimits {
void DynamicSkyboxRunnable::run() {
    computation->compute();
}
}
