#include "nolimits/multi_browser.hpp"

#include "engine/gui/abstract_preview_image_manager.hpp"
#include "engine/xml_tag_iterator.hpp"
#include "nolimits/main.hpp"

#include <cstdint>
#include <vector>

namespace nolimits {
bool MultiBrowserCategory::can_create_group() {
    return false;
}

bool MultiBrowserCategory::create_group() {
    return false;
}

char const* MultiBrowserCategory::create_group_label() {
    return "New Group";
}

bool MultiBrowserCategory::can_go_up() {
    return false;
}

bool MultiBrowserCategory::go_up() {
    return false;
}

bool MultiBrowserCategory::can_remove() {
    return false;
}

bool MultiBrowserCategory::can_add_to_favorites() {
    return true;
}

bool MultiBrowserCategory::can_rate() {
    return false;
}

bool MultiBrowserCategory::can_redownload() {
    return false;
}

bool MultiBrowserCategory::remove_entries(std::vector<std::int32_t> const&) {
    return false;
}

bool MultiBrowserCategory::rate_entry(std::int32_t) {
    return false;
}

bool MultiBrowserCategory::redownload_entry(std::int32_t) {
    return false;
}

char const* MultiBrowserCategory::remove_label(bool) {
    return "Remove";
}

char const* MultiBrowserCategory::remove_tooltip() {
    return "Remove a custom link from the library";
}

bool MultiBrowserCategory::can_add_entry() {
    return false;
}

char const* MultiBrowserCategory::add_entry_label() {
    return "Add";
}

std::int32_t MultiBrowserCategory::add_entry(engine::FilePath const&) {
    return -1;
}

void MultiBrowserCategory::reset_path() {}

bool MultiBrowserCategory::has_entry_filter() {
    return false;
}

bool MultiBrowserCategory::matches_entry_filter(engine::FilePath const&, void const*) {
    return false;
}

char const* MultiBrowserCategory::path_prefix() {
    return "";
}

bool MultiBrowserCategory::set_location(engine::FilePath const&) {
    return false;
}

engine::FilePath MultiBrowserCategory::location() {
    return {};
}

engine::IntrusivePointer<engine::RefObject> MultiBrowserCategory::start_search() {
    return {};
}

void MultiBrowserCategory::search(engine::RefObject*, std::vector<MultiBrowserEntryDescription>&, std::vector<std::string> const&,
                                  engine::gui::FileFilter const*) {}

namespace {
constexpr std::int32_t file_system_category_type = -3;
}

bool MultiBrowserCategory::entry_out_of_range(std::int32_t index) {
    return index < 0 || index >= entry_count();
}

bool MultiBrowserCategory::has_file_system_type() const {
    return type == file_system_category_type;
}
}
