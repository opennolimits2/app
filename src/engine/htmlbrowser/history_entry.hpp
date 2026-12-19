#pragma once

#include "engine/file_path.hpp"
#include "engine/htmlbrowser/h_visible_style.hpp"

#include <cstdint>
#include <string>

namespace engine::htmlbrowser {
struct HistoryEntry {
    bool equals(HistoryEntry const& other) const;

    std::string location;
    FilePath base;
    bool is_html = false;
};
}
