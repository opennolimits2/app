#include "nolimits/multi_browser_library.hpp"

#include "engine/error_object.hpp"
#include "engine/file_path.hpp"
#include "engine/job_state.hpp"
#include "engine/string_tools.hpp"
#include "engine/xml.hpp"
#include "engine/xml_element.hpp"
#include "engine/xml_tag_iterator.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/main.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/main_run.hpp"
#include "nolimits/multi_browser.hpp"
#include "nolimits/multi_browser_entry.hpp"
#include "nolimits/packages.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace nolimits {

engine::XMLTagIterator MultiBrowserLibrary::all_tag_elements(engine::XMLTagElement const* tag) {
    auto const* first = tag->children.data();
    return {.position = first, .end = first + tag->children.size(), .name = nullptr};
}

MultiBrowserLibrary::~MultiBrowserLibrary() = default;

MultiBrowserLibrary::MultiBrowserLibrary()
    : root(new MultiBrowserEntry({}, MultiBrowserEntryFlag::permanent | MultiBrowserEntryFlag::group)) {}

bool file_path_less(engine::FilePath const& left, engine::FilePath const& right) {
    engine::FilePath left_name;
    engine::FilePath right_name;
    std::string left_extension;
    std::string right_extension;
    left.get_file_name(left_name.text);
    left_name.get_extension(left_extension);
    left_name.remove_extension();
    right.get_file_name(right_name.text);
    right_name.get_extension(right_extension);
    right_name.remove_extension();
    auto order = left_name.compare_case_insensitive(right_name);
    if (order == 0) {
        order = engine::compare_case_insensitive_utf8(left_extension.c_str(), right_extension.c_str());
    }
    return order == -1;
}

engine::IntrusivePointer<MultiBrowserEntry> MultiBrowserLibrary::load_entry(engine::XMLTagElement const* entry_tag) const {
    engine::IntrusivePointer<MultiBrowserEntry> entry;
    auto iterator = all_tag_elements(entry_tag);
    while (auto const* element = iterator.next()) {
        if (element->name != "path") {
            continue;
        }
        auto const* text = element->text();
        if (text == nullptr) {
            continue;
        }
        engine::FilePath entry_path;
        entry_path.set_text(text->c_str());
        entry.reset(new MultiBrowserEntry(entry_path, MultiBrowserEntryFlag{}));
        return entry;
    }
    return entry;
}

bool MultiBrowserLibrary::load_group(engine::XMLTagElement const* group_tag, MultiBrowserEntry* group) const {
    auto loaded = true;
    auto iterator = all_tag_elements(group_tag);
    while (auto const* element = iterator.next()) {
        if (element->name == "group") {
            if (element->children.empty()) {
                continue;
            }
            auto* created = new MultiBrowserEntry({}, MultiBrowserEntryFlag::group);
            engine::IntrusivePointer<MultiBrowserEntry> child{created};
            if (!load_group(element, created)) {
                loaded = false;
                continue;
            }
            group->adopt_child(child);
            continue;
        }
        if (element->name == "name") {
            auto const* text = element->text();
            if (text == nullptr) {
                loaded = false;
                continue;
            }
            group->name = *text;
            continue;
        }
        if (element->name == "entry") {
            auto child = load_entry(element);
            if (child.get() == nullptr) {
                loaded = false;
                continue;
            }
            group->adopt_child(child);
        }
    }
    return loaded;
}

void MultiBrowserLibrary::add_permanent_link(engine::FilePath const& group_path, engine::FilePath const& link_path, std::string const& synonym,
                                             std::string const& tags) {
    engine::FilePath component;
    auto group = root;
    auto const count = group_path.component_count();
    for (std::int32_t component_index = 0; component_index < count; ++component_index) {
        group_path.get_components(component_index, 1, component.text);
        auto child = engine::IntrusivePointer<MultiBrowserEntry>::retained(group->find_child_group(component.text));
        if (child.get() == nullptr) {
            auto* created = new MultiBrowserEntry({}, MultiBrowserEntryFlag::group);
            child = engine::IntrusivePointer<MultiBrowserEntry>{created};
            created->name = component.text;
            group->adopt_child(child);
        }
        child->flags |= MultiBrowserEntryFlag::permanent;
        if (child.get() != group.get()) {
            group = engine::IntrusivePointer<MultiBrowserEntry>::retained(child.get());
        }
    }
    auto const entries = static_cast<std::int32_t>(group->children.size());
    for (std::int32_t index = 0; index < entries; ++index) {
        auto const* entry = group->children[static_cast<std::size_t>(index)].get();
        if (!entry->is_group() && entry->path.text == link_path.text) {
            return;
        }
    }
    engine::IntrusivePointer<MultiBrowserEntry> const link{new MultiBrowserEntry(link_path, MultiBrowserEntryFlag::permanent)};
    link->name = synonym;
    link->tags = tags;
    group->adopt_child(link);
    if (root != nullptr) {
        root->sort_entries();
    }
}

void MultiBrowserLibrary::save_group(engine::XMLTagElement* parent, MultiBrowserEntry const* group) const {
    if (!group->contains_removable_entry()) {
        return;
    }
    auto* tag = parent->add_tag_element("group");
    tag->add_tag_element("name")->add_text(group->name);
    auto const count = static_cast<std::int32_t>(group->children.size());
    if (count < 1) {
        return;
    }
    for (std::int32_t index = 0; index < count; ++index) {
        auto const* child = group->child_at(static_cast<std::uint32_t>(index));
        if (child->is_group() || child->is_permanent()) {
            continue;
        }
        tag->add_tag_element("entry")->add_tag_element("path")->add_text(child->path.text);
    }
    auto const groups = static_cast<std::int32_t>(group->children.size());
    for (std::int32_t index = 0; index < groups; ++index) {
        auto const* child = group->child_at(static_cast<std::uint32_t>(index));
        if (child->is_group()) {
            save_group(tag, child);
        }
    }
}

void MultiBrowserLibrary::load(engine::JobState& job_state, engine::FilePath const& path) {
    auto* group = root.get();
    for (auto const& child : group->children) {
        child->parent = nullptr;
    }
    group->children.clear();
    group->parent = nullptr;
    loaded = true;
    file_path.assign(path);
    if (!path.text.empty()) {
        engine::XMLDocument document;
        auto not_found = false;
        engine::FilePath fallback_path;
        path.with_suffix("_previous", fallback_path);
        auto error = document.load_with_fallback(job_state, path, not_found, &fallback_path);
        if (error != nullptr) {
            if (!not_found) {
                job_state.add_load_error(error);
            }
            error.reset();
        } else if (document.root != nullptr && document.root->name == "root") {
            auto libraries = document.root->tag_elements("library");
            if (auto const* library_tag = libraries.next()) {
                auto groups = library_tag->tag_elements("group");
                while (auto const* group_tag = groups.next()) {
                    load_group(group_tag, root.get());
                }
            }
        }
    }
    if (root != nullptr) {
        root->sort_entries();
    }
}

void MultiBrowserLibrary::save(engine::JobState& job_state) const {
    if (file_path.text.empty()) {
        return;
    }
    if (root == nullptr) {
        return;
    }
    engine::XMLDocumentScope scope;
    scope.document.latin1 = false;
    auto* const library_tag = scope.document.create_root("root")->add_tag_element("library");
    save_group(library_tag, root.get());
    scope.document.format("  ");
    engine::FilePath previous_path;
    file_path.with_suffix("_previous", previous_path);
    scope.document.save_with_backup(job_state, file_path, &previous_path);
}
}
