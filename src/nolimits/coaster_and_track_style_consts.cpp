#include "nolimits/coaster_and_track_style_consts.hpp"

#include "engine/csv_helper.hpp"
#include "engine/error_object.hpp"
#include "engine/file.hpp"
#include "engine/file_path.hpp"
#include "engine/file_system.hpp"
#include "engine/job_state.hpp"
#include "engine/log_function.hpp"
#include "engine/mutex.hpp"
#include "engine/xml.hpp"
#include "engine/xml_tag_iterator.hpp"
#include "nolimits/track.hpp"
#include "nolimits/track_segment_build.hpp"
#include "nolimits/track_style.hpp"

#include <array>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace nolimits {
std::shared_ptr<CoasterAndTrackStyleConsts> find_coaster_and_track_style_consts() {
    static engine::Mutex lock;
    static std::weak_ptr<CoasterAndTrackStyleConsts> cache;
    lock.acquire();
    auto locked = cache.lock();
    if (locked != nullptr) {
        lock.release();
        return locked;
    }
    std::shared_ptr<CoasterAndTrackStyleConsts> result;
    try {
        result = std::make_shared<CoasterAndTrackStyleConsts>();
    } catch (...) {
        lock.release();
        throw;
    }
    locked.reset();
    cache = result;
    lock.release();
    return result;
}

bool CoasterAndTrackStyleConsts::parse_style(engine::JobState& job, engine::XMLTagElement const& style_tag, ConstsStyleTree& parsed_styles) {
    if (style_tag.name != "style") {
        job.add_error_formatted("unknown style tag detected: %s", style_tag.name.c_str());
        return false;
    }
    ConstsStyle style;
    if (!style_tag.get_attribute("name", style.name)) {
        job.add_error("no name in style tag found");
        return false;
    }
    if (style.name.empty()) {
        job.add_error("empty style name found");
        return false;
    }
    if (parsed_styles.contains(style.name)) {
        job.add_error_formatted("same style name found twice: %s", style.name.c_str());
        return false;
    }
    auto categories = style_tag.tag_elements();
    while (auto* const category = categories.next()) {
        if (category->name != "track") {
            job.add_error_formatted("unknown category tag detected: %s", category->name.c_str());
            return false;
        }
        if (style.track_seen) {
            job.add_error_formatted("multiple tracks detected in: %s", style.name.c_str());
            return false;
        }
        style.track_seen = true;
        auto types = category->tag_elements();
        while (auto* const type_tag = types.next()) {
            if (!style.parse_type(job, *type_tag)) {
                return false;
            }
        }
    }
    parsed_styles.emplace(style.name, style);
    return true;
}

void CoasterAndTrackStyleConsts::parse_consts_file(engine::JobState& job, ConstsStyleTree& parsed_styles) {
    engine::FilePath const path("base:data/coasterstyles/consts.xml");
    auto const file = engine::open_file(path);
    if (file == nullptr) {
        std::string text;
        path.get_text(text);
        job.add_error_formatted("file not found: %s", text.c_str());
        return;
    }
    engine::XMLDocumentScope document_scope;
    auto& document = document_scope.document;
    auto const error = document.load(file.get());
    if (error != nullptr) {
        job.add_load_error(error);
        return;
    }
    if (document.root == nullptr) {
        job.add_error("missing root");
        return;
    }
    if (document.root->name != "root") {
        job.add_error_formatted("invalid root name: %s", document.root->name.c_str());
        return;
    }
    auto style_tags = document.root->tag_elements();
    while (auto* const style_tag = style_tags.next()) {
        if (!parse_style(job, *style_tag, parsed_styles)) {
            return;
        }
    }
}

CoasterAndTrackStyleConsts::CoasterAndTrackStyleConsts() {
    engine::JobState job;
    parse_consts_file(job, styles);
}

ConstsType const* CoasterAndTrackStyleConsts::find_consts_type(char const* style_name, char const* type_name, ConstsTypeCategory category) const {
    auto const found = styles.find(std::string_view(style_name));
    if (found == styles.end()) {
        engine::log_error("Style not found in const table: %s\n", style_name);
        return nullptr;
    }
    if (!found->second.track_seen) {
        engine::log_error("Const table: style has no track: %s\n", style_name);
        return nullptr;
    }
    for (auto const& type : found->second.types) {
        if (type.category == category && std::string_view(type.name) == std::string_view(type_name)) {
            return &type;
        }
    }
    return nullptr;
}
}
