#pragma once

#include "engine/file_path.hpp"
#include "engine/gui/preview_information.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/job_state.hpp"
#include "engine/ref_object.hpp"
#include "engine/gui/bitmap_preview_loader.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace nolimits {

struct PreviewLoaderFactory {
    struct ExtendedParkData : engine::RefObject {
        bool loading_panel_at_bottom = false;
        bool has_flagged_coaster_style = false;
    };
};

struct ParkPreviewLoader : engine::gui::BitmapPreviewLoader {
    engine::IntrusivePointer<PreviewLoaderFactory::ExtendedParkData> owner;
    bool detailed = false;

    ParkPreviewLoader(bool detailed_preview, PreviewLoaderFactory::ExtendedParkData* owning_data);
    ~ParkPreviewLoader() override;
    bool read_information(engine::JobState& job, engine::FilePath const& path, engine::gui::PreviewInformation& information) override;
    bool read_package_information(engine::JobState& job, engine::FilePath const& path, engine::gui::PreviewInformation& information);
    bool read_park_file_information(engine::JobState& job, engine::FilePath const& path, engine::gui::PreviewInformation& information);

private:
    bool read_fallback_information(engine::JobState& job, engine::gui::PreviewInformation& information);
    static std::string shortened_description(std::string const& text);
};

engine::IntrusivePointer<engine::RefObject> create_park_preview_loader(bool detailed, PreviewLoaderFactory::ExtendedParkData* owner);

}
