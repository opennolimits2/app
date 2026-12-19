#include "nolimits/play.hpp"

namespace nolimits {

void set_screen_fade_level(float level) {
    screen_fade_level() = level;
}

void set_screen_fade_enabled(bool enabled) {
    screen_fade_enabled() = enabled;
}

}
