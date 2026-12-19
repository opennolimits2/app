#include "engine/htmlbrowser/h_anchor.hpp"

#include <cstdint>
#include <string>

namespace engine::htmlbrowser {

HAnchor::HAnchor(std::string const& name) : anchor_name(name) {}

HAnchor::~HAnchor() = default;

bool HAnchor::find_anchor(std::string const& name, std::int32_t* x, std::int32_t* y) {
    if (anchor_name != name) {
        return false;
    }
    *x = rect.x;
    *y = rect.y;
    return true;
}

}
