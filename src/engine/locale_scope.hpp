#pragma once

#include <string>

namespace engine {
struct ClassicLocaleScope {
    std::string saved_locale;

    ClassicLocaleScope();
    ~ClassicLocaleScope();
    ClassicLocaleScope(ClassicLocaleScope const&) = delete;
    ClassicLocaleScope& operator=(ClassicLocaleScope const&) = delete;
};
}
