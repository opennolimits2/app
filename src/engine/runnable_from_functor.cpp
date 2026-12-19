#include "engine/runnable_from_functor.hpp"

#include "engine/thread.hpp"

#include <functional>

namespace engine {
RunnableFromFunctor::RunnableFromFunctor(std::function<void()> const& functor) : function(functor) {
}

void RunnableFromFunctor::run() {
    function();
}
}
