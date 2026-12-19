#include "nolimits/play_fade_event.hpp"

#include "nolimits/main.hpp"
#include "nolimits/play.hpp"
#include "nolimits/play_event.hpp"

#include <cmath>

namespace nolimits {
bool PlayFadeEvent::update(float seconds) {
    if (!head_mounted_mode()) {
        continue_next = true;
        return true;
    }
    elapsed = elapsed + seconds;
    auto const time = elapsed;
    auto level = fade_in ? 1.0f : 0.0f;
    if (!(time >= 1.4f)) {
        auto const raw_level = fade_in ? (time + -0.59999996f) * 1.25f : time * -1.25f + 1.0f;
        level = raw_level > 0.0f ? std::fmin(raw_level, 1.0f) : 0.0f;
        set_screen_fade_level(level);
        set_screen_fade_enabled(false);
        return false;
    }
    set_screen_fade_level(level);
    set_screen_fade_enabled(fade_in);
    return true;
}
}
