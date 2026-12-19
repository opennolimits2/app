#include "engine/locale_scope.hpp"

#include <clocale>
#include <cstring>

namespace engine {

ClassicLocaleScope::ClassicLocaleScope() {
    auto const* current = std::setlocale(LC_ALL, nullptr);
    if (std::strcmp(current, "C") == 0) {
        return;
    }
    saved_locale.assign(current);
    std::setlocale(LC_ALL, "C");
}

ClassicLocaleScope::~ClassicLocaleScope() {
    if (saved_locale.empty()) {
        return;
    }
    std::setlocale(LC_ALL, saved_locale.c_str());
}

}
