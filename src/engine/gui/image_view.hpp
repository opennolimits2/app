#pragma once

#include "engine/bitmap.hpp"
#include "engine/file_path.hpp"
#include "engine/gui/bitmap_loader.hpp"
#include "engine/gui/gui_graphics.hpp"
#include "engine/gui/gui_html_view.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/gui/image_bitmap.hpp"
#include "engine/intrusive_pointer.hpp"

#include <cstdint>

namespace engine::gui {
struct ImageView : View {
    explicit ImageView(std::uint32_t flags);
    ~ImageView() override;

    char const* skin_class_name() const override;
    bool mouse_cursor(Point const* point, IntrusivePointer<SystemCursor>* cursor) override;
    void paint(Graphics* graphics) override;
    void size_changed(Size const* size) override;
    bool mouse_moved(Point const* point) override;
    bool mouse_button(MouseButton button, bool down, Point const* point, KeyModifier const* modifiers) override;
    IntrusivePointer<View> clone() override;
    ImageView* as_image_view() override;
    void string_value_changed() override;

    IntrusivePointer<BitmapLoader> bitmap_loader;
    IntrusivePointer<ImageBitmap> image;
    FilePath image_path_value;
    std::uint32_t image_flags = 0;
    float inversion_gamma = 1.0f;

    FilePath& image_path();
    IntrusivePointer<Bitmap> load_bitmap(JobState& job, FilePath const& path) const;
    void set_keep_proportions(bool keep_proportions);
    void set_low_quality_scale(bool low_quality_scale);
    void set_repeat_mode(bool repeat_mode);
    void release_scaled_bitmap();
    void set_hand_cursor(bool hand_cursor);
    void set_mouse_events(bool mouse_events);
    void set_alpha_blending(bool alpha_blending);
    void set_opaque(bool opaque);
    void set_fix_alpha(bool fix_alpha);
    void set_image(ImageBitmap* replacement);
    void set_bitmap_loader(BitmapLoader* replacement);
    bool load_path_image(JobState& job, FilePath const& path);

private:
    static Size fitted_size(BitmapSize const& source, std::int32_t width, std::int32_t height, bool keeps_proportions);
};
}
