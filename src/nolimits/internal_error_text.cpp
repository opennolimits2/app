#include "nolimits/internal_error_text.hpp"

#include "engine/text_format.hpp"

#include <string>

namespace nolimits {

std::string internal_error_text(char const* description) {
    std::string text;
    engine::format_text(text, "Internal error (%s)", description);
    return text;
}

}
