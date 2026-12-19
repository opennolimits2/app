#include "engine/htmlbrowser/history_entry.hpp"

namespace engine::htmlbrowser {
bool HistoryEntry::equals(HistoryEntry const& other) const {
    if (is_html != other.is_html) {
        return false;
    }
    if (base.text != other.base.text) {
        return false;
    }
    return location == other.location;
}
}
