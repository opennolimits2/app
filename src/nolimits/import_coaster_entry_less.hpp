#pragma once

#include "engine/gui/gui_dialog.hpp"
#include "nolimits/import_coaster_dialog.hpp"

#include <string>

namespace nolimits {
struct ImportCoasterEntryLess {
    bool operator()(ImportCoasterEntry const& left, ImportCoasterEntry const& right) const {
        return left.name < right.name;
    }
};
}
