#pragma once

#include "engine/bitmap.hpp"
#include "engine/file_path.hpp"
#include "engine/gui/bitmap_loader.hpp"
#include "engine/gui/gui_html_view.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/gui/gui_views.hpp"
#include "engine/gui/image_bitmap.hpp"
#include "engine/gui/image_view.hpp"
#include "engine/intrusive_pointer.hpp"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <vector>

namespace engine::gui {
struct ImageMapView : ImageView {
    ImageMapView();
    ~ImageMapView() override;

    char const* skin_class_name() const override;
    void set_integer_value(std::int32_t new_value) override;
    ImageMapView* as_image_map_view() override;

    std::vector<ImageMapEntry> value_images;

    void reserve_images(std::size_t count);
    void load_image(JobState& job, FilePath const& path, std::int32_t value);
    void set_value_image(Bitmap* bitmap, std::int32_t value);
    ImageBitmap* image_for_value(std::int32_t value) const;
    bool pixel_at(Point const* point, std::uint32_t* color) const;
};
}
