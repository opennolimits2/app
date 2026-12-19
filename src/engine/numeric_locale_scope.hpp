#pragma once

#include <cstddef>
#include <string>

namespace engine {
struct NumericLocaleScope {
    std::string saved_locale;

    NumericLocaleScope();
    ~NumericLocaleScope();
    NumericLocaleScope(NumericLocaleScope const&) = delete;
    NumericLocaleScope& operator=(NumericLocaleScope const&) = delete;
};
}
