#include "nolimits/nativemethods/native_methods.hpp"

namespace nolimits {
SimulationLock::SimulationLock() : mutex(simulation_mutex()) {
    mutex.acquire();
}

SimulationLock::~SimulationLock() {
    mutex.release();
}
}
