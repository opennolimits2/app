#include "nolimits/paths.hpp"

#include "engine/item_list.hpp"

namespace nolimits {

template <typename Add>
void Paths::load_materials(engine::JobState& job, engine::FilePath const& path, char const* list_tag, bool ignore_missing_file, Add add) {
    engine::ItemList items{.list_tag = list_tag, .item_tag = "item"};
    if (!items.load(job, path, ignore_missing_file)) {
        return;
    }
    auto base_directory = path;
    base_directory.reduce_to_directory();
    engine::FilePath item_path;
    for (auto const& item : items.items) {
        item_path.assign_string(item);
        if (item_path.is_relative()) {
            item_path.assign(base_directory);
            item_path.append_component(item.c_str());
        }
        add(item_path);
    }
}

void Paths::load_curb_materials(engine::JobState& job, engine::FilePath const& path) {
    load_materials(job, path, "curbmaterials", false, [this, &job](engine::FilePath const& item_path) {
        add_curb_material(job, item_path);
    });
}

void Paths::load_path_materials(engine::JobState& job, engine::FilePath const& path, bool requires_file) {
    load_materials(job, path, "pathmaterials", !requires_file, [this, &job](engine::FilePath const& item_path) {
        add_path_material(job, item_path);
    });
}

}
