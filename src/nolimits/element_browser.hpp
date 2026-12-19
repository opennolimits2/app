#pragma once

#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"
#include "engine/gui/bitmap_preview_loader.hpp"

#include <string>

namespace nolimits {
struct MultiBrowserDialog;

struct ElementPreviewLoader : engine::gui::BitmapPreviewLoader {
    using BitmapPreviewLoader::BitmapPreviewLoader;

    bool read_information(engine::JobState& job, engine::FilePath const& path, engine::gui::PreviewInformation& information) override;

private:
    template <typename Element>
    bool read_element_information(engine::JobState& job, engine::FilePath const& path, engine::gui::PreviewInformation& information,
                                  engine::IntrusivePointer<engine::Bitmap> Element::*preview_member, std::string Element::*name_member);
};

MultiBrowserDialog* open_element_browser(char const* category, engine::FilePath const& base, bool select_base);
}
