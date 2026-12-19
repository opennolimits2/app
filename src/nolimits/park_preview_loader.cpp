#include "nolimits/park_preview_loader.hpp"

#include "engine/bitmap_loader_and_saver.hpp"
#include "engine/file_path.hpp"
#include "engine/file_system.hpp"
#include "engine/string_tools.hpp"
#include "engine/wide_text.hpp"
#include "nolimits/coaster_style_id.hpp"
#include "nolimits/park_file_summary.hpp"
#include "nolimits/park_package.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <new>
#include <string>

namespace nolimits {
namespace {
constexpr std::size_t DESCRIPTION_LENGTH_LIMIT = 0x96;

}

bool ParkPreviewLoader::read_fallback_information(engine::JobState& job, engine::gui::PreviewInformation& information) {
    engine::FilePath const fallback_path("base:data/icons/document_park.png");
    if (!engine::gui::BitmapPreviewLoader::read_information(job, fallback_path, information)) {
        return false;
    }
    information.used_fallback = true;
    return true;
}

bool ParkPreviewLoader::read_package_information(engine::JobState& job, engine::FilePath const& path, engine::gui::PreviewInformation& information) {
    ParkPackage package;
    if (!package.open(job, path, false)) {
        return false;
    }
    auto summary = package.description;
    auto const details = shortened_description(package.description);
    for (auto const& entry : package.entries) {
        if (!entry.description.empty()) {
            summary.append("\n\nCoaster: ");
            summary.append(entry.name);
            summary.push_back('\n');
            summary.append(entry.description);
        }
        if (owner != nullptr && entry.has_style_id && static_cast<CoasterStyleId>(entry.style_id) == CoasterStyleId::vekoma_mk1101_v2) {
            owner->has_flagged_coaster_style = true;
        }
    }
    if (owner != nullptr) {
        owner->loading_panel_at_bottom = package.loading_panel_at_bottom;
    }
    auto const finish = [&](bool succeeded) {
        information.set_summary(summary);
        information.set_details(details);
        package.close();
        return succeeded;
    };
    if (reads_text_only) {
        return finish(true);
    }
    if (!detailed && package.embedded_preview_image.get() != nullptr) {
        information.set_bitmap(package.embedded_preview_image.get(), false);
        return finish(true);
    }
    if (!package.preview_image.text.empty()) {
        auto preview_path = package.files_prefix;
        if (!preview_path.append_path(package.preview_image)) {
            return finish(false);
        }
        auto const file = package.file_system->open(preview_path, true);
        if (file != nullptr) {
            auto const bitmap = engine::decode_bitmap(job, file.get());
            if (bitmap.get() == nullptr) {
                return finish(false);
            }
            information.set_bitmap(bitmap.get(), false);
            return finish(true);
        }
    }
    return finish(read_fallback_information(job, information));
}

bool ParkPreviewLoader::read_park_file_information(engine::JobState& job, engine::FilePath const& path, engine::gui::PreviewInformation& information) {
    auto const park_file = engine::open_file(path);
    if (park_file == nullptr) {
        return false;
    }
    std::string summary;
    auto const finish = [&](bool succeeded) {
        information.set_summary(summary);
        information.set_details(shortened_description(summary));
        return succeeded;
    };
    ParkFileSummary park_summary;
    if (!park_summary.read(park_file.get())) {
        return finish(read_fallback_information(job, information));
    }
    summary = park_summary.description;
    if (owner != nullptr) {
        owner->loading_panel_at_bottom = park_summary.loading_panel_at_bottom;
    }
    if (reads_text_only) {
        return finish(true);
    }
    if (!park_summary.preview_image_path.text.empty()) {
        auto const image_file = engine::open_file(park_summary.preview_image_path);
        if (image_file != nullptr) {
            auto const bitmap = engine::decode_bitmap(job, image_file.get());
            if (bitmap.get() == nullptr) {
                return finish(false);
            }
            information.set_bitmap(bitmap.get(), false);
            return finish(true);
        }
    }
    return finish(read_fallback_information(job, information));
}

std::string ParkPreviewLoader::shortened_description(std::string const& text) {
    std::wstring wide;
    engine::assign_wide_from_utf8(wide, text.c_str());
    for (std::size_t index = 0; index < wide.size(); ++index) {
        if (wide[index] == L'\n' || wide[index] == L'\r') {
            wide.resize(index);
            break;
        }
    }
    if (wide.size() > DESCRIPTION_LENGTH_LIMIT) {
        wide.resize(DESCRIPTION_LENGTH_LIMIT);
        for (auto index = wide.size(); index != 0; --index) {
            if (static_cast<std::uint32_t>(wide[index - 1]) > 0x20) {
                continue;
            }
            auto const whitespace = index - 1;
            wide.resize(whitespace + 3);
            wide[whitespace] = L'.';
            wide[whitespace + 1] = L'.';
            wide[whitespace + 2] = L'.';
            break;
        }
    }
    return engine::utf8_from_wide(wide);
}

ParkPreviewLoader::ParkPreviewLoader(bool detailed_preview, PreviewLoaderFactory::ExtendedParkData* owning_data)
    : BitmapPreviewLoader(false),
      owner(engine::IntrusivePointer<PreviewLoaderFactory::ExtendedParkData>::retained(owning_data)),
      detailed(detailed_preview) {
}

ParkPreviewLoader::~ParkPreviewLoader() = default;

bool ParkPreviewLoader::read_information(engine::JobState& job, engine::FilePath const& path, engine::gui::PreviewInformation& information) {
    engine::FilePath file_name_path;
    if (owner != nullptr) {
        owner->loading_panel_at_bottom = false;
        owner->has_flagged_coaster_style = false;
    }
    if (path.component_count() < 1) {
        return false;
    }
    std::string extension;
    path.get_file_name(file_name_path.text);
    file_name_path.get_extension(extension);
    engine::to_lower(extension);
    if (extension == ".nl2pkg") {
        return read_package_information(job, path, information);
    }
    if (extension == ".nl2park") {
        return read_park_file_information(job, path, information);
    }
    return false;
}

engine::IntrusivePointer<engine::RefObject> create_park_preview_loader(bool detailed, PreviewLoaderFactory::ExtendedParkData* owner) {
    return engine::IntrusivePointer<engine::RefObject>{new ParkPreviewLoader(detailed, owner)};
}
}
