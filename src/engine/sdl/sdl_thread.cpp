#include "engine/fatal_exception.hpp"
#include "engine/runtime_exception.hpp"
#include "engine/thread.hpp"

#include <exception>

namespace engine {

void* Thread::run(void* argument) {
    auto* thread = static_cast<Thread*>(argument);
    try {
        auto* runnable = thread->runnable.get();
        if (runnable != nullptr) {
            runnable->run();
        }
    } catch (std::exception const& exception) {
        auto const* runtime_exception = dynamic_cast<RuntimeException const*>(&exception);
        if (runtime_exception != nullptr) {
            report_fatal_runtime_exception(*runtime_exception);
        } else {
            report_fatal_exception(exception);
        }
    } catch (...) {
        report_fatal_unknown_exception();
    }
    return nullptr;
}

}
