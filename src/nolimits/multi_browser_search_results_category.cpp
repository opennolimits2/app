#include "nolimits/multi_browser_search_results_category.hpp"

#include "engine/allege.hpp"

#include <cstddef>
#include <cstdint>
#include <string>

namespace nolimits {
char const* MultiBrowserSearchResultsCategory::path_prefix() {
    return "Search://";
}

char const* MultiBrowserSearchResultsCategory::name_text() {
    return "Search Results";
}

void MultiBrowserSearchResultsCategory::refresh(bool) {}

std::int32_t MultiBrowserSearchResultsCategory::entry_count() {
    auto const count = results.size();
    ASSERT(count < std::size_t(INT32_MAX));
    return static_cast<std::int32_t>(count);
}

void MultiBrowserSearchResultsCategory::get_entry(std::int32_t index, MultiBrowserEntryDescription& description) {
    auto const position = static_cast<std::size_t>(static_cast<std::uint32_t>(index));
    ASSERT_VECTOR_INDEX(position, results.size());
    description = results[position];
}

void MultiBrowserSearchResultsCategory::open_entry(std::int32_t) {}

void MultiBrowserSearchResultsCategory::set_path(engine::FilePath const&) {}

bool MultiBrowserSearchResultsCategory::can_open_path(engine::FilePath const&) {
    return false;
}

std::string MultiBrowserSearchResultsCategory::current_path_text() {
    std::string text = path_prefix();
    text.append(query);
    return text;
}
}
