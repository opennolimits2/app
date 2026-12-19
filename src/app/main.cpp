#include "engine/sdl/sdl_framebuffer_snapshot.hpp"
#include "nolimits/main_application.hpp"
#include "engine/platform_main.hpp"

#include <SDL3/SDL_main.h>

int main(int argument_count, char** arguments) {
    engine::sdl::install_framebuffer_snapshot();
    return engine::run_platform_main(&nolimits::run_application, argument_count, arguments, {".nl2park", ".nl2pkg"});
}
