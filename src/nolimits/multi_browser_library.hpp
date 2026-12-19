#pragma once

#include "engine/file_path.hpp"
#include "engine/gui/directory_listing.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"
#include "nolimits/multi_browser_entry.hpp"

#include <cstdint>
#include <map>

namespace engine {
struct XMLTagElement;
struct XMLTagIterator;
}

namespace nolimits {
struct MultiBrowserLibrary : engine::RefObject {
    MultiBrowserLibrary();
    ~MultiBrowserLibrary() override;

    engine::IntrusivePointer<MultiBrowserEntry> root;
    engine::FilePath file_path;
    bool loaded = false;

    void save(engine::JobState& job_state) const;
    void load(engine::JobState& job_state, engine::FilePath const& path);
    bool load_group(engine::XMLTagElement const* group_tag, MultiBrowserEntry* group) const;
    engine::IntrusivePointer<MultiBrowserEntry> load_entry(engine::XMLTagElement const* entry_tag) const;
    void add_permanent_link(engine::FilePath const& group_path, engine::FilePath const& link_path, std::string const& synonym, std::string const& tags);
    void save_group(engine::XMLTagElement* parent, MultiBrowserEntry const* group) const;

private:
    static engine::XMLTagIterator all_tag_elements(engine::XMLTagElement const* tag);
};
}
