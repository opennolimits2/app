#include "nolimits/multi_browser_library_category.hpp"

#include "engine/allege.hpp"
#include "engine/gui/gui_message_dialog.hpp"
#include "engine/gui/gui_string_edit_dialog.hpp"
#include "engine/string_tools.hpp"
#include "engine/text_format.hpp"
#include "engine/xml_tag_iterator.hpp"
#include "nolimits/main.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/multi_browser.hpp"
#include "nolimits/multi_browser_entry.hpp"
#include "nolimits/multi_browser_library.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace nolimits {
char const* MultiBrowserLibraryCategory::name_text() {
    return "Library";
}

void MultiBrowserLibraryCategory::refresh(bool) {}

bool MultiBrowserLibraryCategory::can_create_group() {
    return true;
}

bool MultiBrowserLibraryCategory::can_remove() {
    return true;
}

bool MultiBrowserLibraryCategory::can_add_entry() {
    return true;
}

char const* MultiBrowserLibraryCategory::add_entry_label() {
    return "Add Link";
}

bool MultiBrowserLibraryCategory::has_entry_filter() {
    return true;
}

bool MultiBrowserLibraryCategory::can_go_up() {
    return path.component_count() > 0;
}

bool MultiBrowserLibraryCategory::go_up() {
    auto const count = path.component_count();
    if (count >= 1) {
        path.reduce_to_directory();
    }
    return count > 0;
}

MultiBrowserEntry* MultiBrowserLibraryCategory::current_group() {
    auto* group = library->root.get();
    if (group == nullptr) {
        path.clear();
        return group;
    }
    auto const count = path.component_count();
    for (std::int32_t component_index = 0; component_index < count; ++component_index) {
        engine::FilePath component;
        path.get_components(component_index, 1, component.text);
        auto* found = group->find_child_group(component.text);
        if (found == nullptr) {
            path.clear();
            return library->root.get();
        }
        group = found;
    }
    return group;
}

std::int32_t MultiBrowserLibraryCategory::entry_count() {
    auto const* group = current_group();
    if (group == nullptr) {
        return 0;
    }
    ASSERT(group->is_group());
    return static_cast<std::int32_t>(group->children.size());
}

void MultiBrowserLibraryCategory::get_entry(std::int32_t index, MultiBrowserEntryDescription& description) {
    description.name.clear();
    description.path.clear();
    description.is_folder = false;
    auto const* group = current_group();
    if (group == nullptr || index < 0 || !group->is_group() || static_cast<std::int32_t>(group->children.size()) <= index) {
        return;
    }
    group->child_at(static_cast<std::uint32_t>(index))->describe(description);
}

char const* MultiBrowserLibraryCategory::path_prefix() {
    return "Library://";
}

bool MultiBrowserLibraryCategory::set_location(engine::FilePath const& location) {
    path.assign(location);
    current_group();
    return true;
}

engine::FilePath MultiBrowserLibraryCategory::location() {
    return path;
}

void MultiBrowserLibraryCategory::search_group(MultiBrowserEntry const* group, MultiBrowserSearchMatcher& matcher, MultiBrowserEntryDescription& description,
                                               std::vector<MultiBrowserEntryDescription>& results, std::vector<std::string> const& query_words,
                                               engine::gui::FileFilter const* file_filter) {
    if (group == nullptr) {
        return;
    }
    for (auto const& child : group->children) {
        if (child->is_group()) {
            search_group(child.get(), matcher, description, results, query_words, file_filter);
            continue;
        }
        child->describe(description);
        auto const score = matcher.score(description, query_words, file_filter);
        if (score > 0.0f) {
            description.score = score;
            results.push_back(description);
        }
    }
}

void MultiBrowserLibraryCategory::search(engine::RefObject*, std::vector<MultiBrowserEntryDescription>& results, std::vector<std::string> const& query_words,
                                         engine::gui::FileFilter const* file_filter) {
    if (library == nullptr) {
        return;
    }
    MultiBrowserSearchMatcher matcher;
    MultiBrowserEntryDescription description;
    search_group(library->root.get(), matcher, description, results, query_words, file_filter);
}

void MultiBrowserLibraryCategory::open_entry(std::int32_t index) {
    auto const* group = current_group();
    if (group == nullptr || index < 0 || !group->is_group() || static_cast<std::int32_t>(group->children.size()) <= index) {
        return;
    }
    auto const* child = group->child_at(static_cast<std::uint32_t>(index));
    if (!child->is_group()) {
        return;
    }
    path.append_component(child->name.c_str());
}

std::string MultiBrowserLibraryCategory::current_path_text() {
    std::string text = "Library://";
    text.append(path.text.data(), path.text.size());
    return text;
}

bool MultiBrowserLibraryCategory::matches_entry_filter(engine::FilePath const& group_name, void const* file_filter) {
    auto const* group = current_group();
    if (group == nullptr || static_cast<std::int32_t>(group->children.size()) < 1) {
        return false;
    }
    auto const* child = group->find_child_group(group_name.text);
    if (child == nullptr) {
        return false;
    }
    return child->contains_matching_entry(file_filter);
}

bool MultiBrowserLibraryCategory::find_link_group(engine::FilePath const& link, MultiBrowserEntry const* group, engine::FilePath& group_path) const {
    auto const count = static_cast<std::int32_t>(group->children.size());
    for (std::int32_t index = 0; index < count; ++index) {
        auto const* child = group->children[static_cast<std::size_t>(index)].get();
        if (!child->is_group() && child->path.text == link.text) {
            return true;
        }
    }
    auto const saved = group_path;
    auto const groups = static_cast<std::int32_t>(group->children.size());
    for (std::int32_t index = 0; index < groups; ++index) {
        auto const* child = group->child_at(static_cast<std::uint32_t>(index));
        if (!child->is_group()) {
            continue;
        }
        group_path.assign(saved);
        group_path.append_component(child->name.c_str());
        if (find_link_group(link, child, group_path)) {
            return true;
        }
    }
    return false;
}

bool MultiBrowserLibraryCategory::can_open_path(engine::FilePath const& link) {
    engine::FilePath group_path;
    return find_link_group(link, library->root.get(), group_path);
}

void MultiBrowserLibraryCategory::set_path(engine::FilePath const& link) {
    engine::FilePath group_path;
    if (find_link_group(link, library->root.get(), group_path)) {
        path.assign(group_path);
    }
}

MultiBrowserLibraryCategory::MultiBrowserLibraryCategory(MultiBrowserLibrary* library, char const* path)
    : library(engine::IntrusivePointer<MultiBrowserLibrary>::retained(library)) {
    if (path != nullptr) {
        this->path.assign_text(path);
        current_group();
    }
}

MultiBrowserLibraryCategory::~MultiBrowserLibraryCategory() = default;

bool MultiBrowserLibraryCategory::create_group() {
    std::string group_name = "New Group";
    auto* group = current_group();
    if (group == nullptr || !group->is_group()) {
        path.clear();
        return false;
    }
    while (true) {
        auto buttons = engine::gui::StringEditFlag::trims_text | engine::gui::StringEditFlag::requires_file_name | engine::gui::StringEditFlag::requires_input;
        if (!engine::gui::StringEditDialog::show_modal(&buttons, "Add Group", "Group name:", group_name, 0x14)) {
            return false;
        }
        auto const count = static_cast<std::int32_t>(group->children.size());
        auto duplicate = false;
        for (std::int32_t index = 0; index < count; ++index) {
            auto const* child = group->child_at(static_cast<std::uint32_t>(index));
            if (child->is_group() && engine::compare_case_insensitive_utf8(child->name.c_str(), group_name.c_str()) == 0) {
                duplicate = true;
                break;
            }
        }
        if (!duplicate) {
            break;
        }
        auto const error_buttons = engine::gui::MessageDialogFlag::ok | engine::gui::MessageDialogFlag::error_icon;
        engine::gui::MessageDialog::show_modal("Error", "A group with the same name already exists", &error_buttons);
    }
    auto* created = new MultiBrowserEntry({}, MultiBrowserEntryFlag::group);
    created->name = group_name;
    engine::IntrusivePointer<MultiBrowserEntry> child{created};
    group->adopt_child(child);
    group->sort_entries();
    library->loaded = true;
    return true;
}

bool MultiBrowserLibraryCategory::remove_entries(std::vector<std::int32_t> const& indices) {
    std::string message;
    std::string name_text;
    engine::FilePath file_name;
    auto* group = current_group();
    if (group == nullptr || !group->is_group()) {
        return false;
    }
    if (indices.empty()) {
        return false;
    }
    std::vector<std::int32_t> remaining(indices);
    auto removed = false;
    while (!remaining.empty()) {
        auto const index = remaining.front();
        if (index >= 0 && index < static_cast<std::int32_t>(group->children.size())) {
            auto* child = group->child_at(static_cast<std::uint32_t>(index));
            if (!child->is_group()) {
                if (child->is_permanent()) {
                    child->path.get_file_name(file_name.text);
                    name_text = file_name.text;
                    engine::format_text(message, "'%s' is a permanent entry and cannot be removed", name_text.c_str());
                    auto const buttons = engine::gui::MessageDialogFlag::ok | engine::gui::MessageDialogFlag::info_icon;
                    engine::gui::MessageDialog::show_modal("Remove Entry", message.c_str(), &buttons);
                } else {
                    ASSERT(child->parent == group);
                    group->remove_child(child);
                    removed = true;
                }
            } else if (child->is_permanent()) {
                engine::format_text(message, "'%s' is a permanent group and cannot be removed", child->name.c_str());
                auto const buttons = engine::gui::MessageDialogFlag::ok | engine::gui::MessageDialogFlag::info_icon;
                engine::gui::MessageDialog::show_modal("Remove Group", message.c_str(), &buttons);
            } else {
                engine::format_text(message, "Do you really want to remove the group '%s' and all of its content?", child->name.c_str());
                auto const buttons = engine::gui::MessageDialogFlag::yes_no | engine::gui::MessageDialogFlag::question_icon;
                if (engine::gui::MessageDialog::show_modal("Remove Group", message.c_str(), &buttons) == engine::gui::DialogResult::answered_yes) {
                    ASSERT(child->parent == group);
                    group->remove_child(child);
                    removed = true;
                }
            }
        }
        remaining.erase(remaining.begin());
        for (auto& value : remaining) {
            if (value > index) {
                --value;
            }
        }
    }
    if (!removed) {
        return false;
    }
    library->loaded = true;
    return true;
}

std::int32_t MultiBrowserLibraryCategory::add_entry(engine::FilePath const& entry_path) {
    auto* group = current_group();
    if (group == nullptr) {
        return -1;
    }
    ASSERT(group->is_group());
    auto const count = static_cast<std::int32_t>(group->children.size());
    for (std::int32_t index = 0; index < count; ++index) {
        auto const* child = group->child_at(static_cast<std::uint32_t>(index));
        if (!child->is_group() && child->path.text == entry_path.text) {
            return -1;
        }
    }
    auto* created = new MultiBrowserEntry(entry_path, MultiBrowserEntryFlag{});
    engine::IntrusivePointer<MultiBrowserEntry> child{created};
    group->adopt_child(child);
    group->sort_entries();
    library->loaded = true;
    auto const total = static_cast<std::int32_t>(group->children.size());
    for (std::int32_t index = 0; index < total; ++index) {
        if (group->child_at(static_cast<std::uint32_t>(index)) == created) {
            return index;
        }
    }
    return -1;
}
}
