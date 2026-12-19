#include "engine/collada/collada_document.hpp"

#include "engine/calendar_time.hpp"
#include "engine/collada/collada_conversion.hpp"
#include "engine/collada/model_conversion.hpp"
#include "engine/collada/scene_conversion.hpp"
#include "engine/engine_init_parameters.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/text_format.hpp"

#include <array>
#include <cstddef>
#include <memory>
#include <string>
#include <vector>

namespace engine {
collada::Image const* ColladaDocument::find_image(char const* identifier) const {
    for (auto const& image : images) {
        if (image->id == identifier) {
            return image.get();
        }
    }
    return nullptr;
}

void ColladaDocument::export_asset() {
    asset = std::make_unique<collada::Asset>();
    auto& created_asset = *asset;
    created_asset.authoring_tool = std::make_unique<std::string>();
    created_asset.authoring_tool->assign(EngineInitParameters::instance().application_name);
    CalendarTime time;
    time.set_to_current_time();
    std::string timestamp;
    format_text(timestamp, "%04d-%02d-%02dT%02d:%02d:%02d", time.year, time.month, time.day, time.hour, time.minute, time.second);
    created_asset.created = std::make_unique<std::string>(timestamp);
    created_asset.modified = std::make_unique<std::string>(timestamp);
    created_asset.unit = std::make_unique<collada::Unit>();
    created_asset.unit->meters = 1.0;
    created_asset.unit->name.assign("meter");
    created_asset.up_axis = std::make_unique<collada::UpAxis>(collada::UpAxis::y_up);
    *created_asset.up_axis = collada::UpAxis::y_up;
}
}

void engine::ColladaDocument::collect_image_paths(ModelLoader const* loader, std::vector<FilePath>* paths, bool name_only) const {
    FilePath path;
    auto const count = images.size();
    paths->clear();
    paths->reserve(count);
    for (std::size_t index = 0; index != count; ++index) {
        auto const& image = *images[index];
        if (image.init_from.empty()) {
            continue;
        }
        if (collada::resolve_image_location(image.init_from, path, name_only, loader)) {
            paths->push_back(path);
        }
    }
}
