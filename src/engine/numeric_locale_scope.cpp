#include "engine/numeric_locale_scope.hpp"

#include "engine/string_tools.hpp"

#include <clocale>
#include <cstring>
#include <memory>
#include <new>

namespace engine {

NumericLocaleScope::NumericLocaleScope() {
    auto const* current = std::setlocale(LC_ALL, nullptr);
    if (std::strcmp(current, "C") != 0) {
        return;
    }
    saved_locale.assign(current);
    apply_classic_locale();
}

NumericLocaleScope::~NumericLocaleScope() {
    if (saved_locale.empty()) {
        return;
    }
    std::setlocale(LC_ALL, saved_locale.c_str());
}

}
