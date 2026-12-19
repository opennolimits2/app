#pragma once

#include "engine/bitmap.hpp"
#include "engine/file_path.hpp"
#include "engine/gui/gui_dialog.hpp"
#include "engine/gui/gui_event.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/job_state.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace engine {
struct Model;
struct StandardMesh;
struct XMLTagElement;
}

namespace nolimits {
struct AltpacLamp {
    bool on;
    std::uint8_t alpha;
};

struct AltpacStep {
    std::vector<AltpacLamp> lamps;
    std::uint64_t unique_index = 0;
};

constexpr std::int32_t ALTPAC_MAXIMUM_GRID_WIDTH = 32;
constexpr std::int32_t ALTPAC_MAXIMUM_GRID_HEIGHT = 8;

enum class AltpacMode {
    lamps = 0,
    colors = 1,
};

struct AltpacDialogImpl : engine::gui::Dialog {
    AltpacDialogImpl();
    ~AltpacDialogImpl() override;

    using engine::gui::Dialog::handle_object_event;
    bool handle_object_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data) override;
    void help_requested() override;
    void update(std::int32_t time) override;
    void update_controls() override;

    engine::IntrusivePointer<engine::gui::Window> preview_window;
    std::vector<AltpacStep> steps;
    std::int32_t current_step = -1;
    std::int32_t grid_width;
    std::int32_t grid_height;
    std::uint64_t frame_index = 0;
    std::uint32_t last_frame_time = 0;
    engine::IntrusivePointer<engine::Bitmap> on_image;
    engine::IntrusivePointer<engine::Bitmap> off_image;
    engine::IntrusivePointer<engine::Bitmap> scaled_off_image;
    engine::IntrusivePointer<engine::Bitmap> scaled_on_image;
    engine::IntrusivePointer<engine::Bitmap> bulb_image;
    std::int32_t speed = 10;
    AltpacMode mode;
    bool updating_controls = false;
    std::vector<std::int32_t> grid_widths;
    std::vector<std::int32_t> grid_heights;
    std::array<std::array<std::uint32_t, ALTPAC_MAXIMUM_GRID_HEIGHT>, ALTPAC_MAXIMUM_GRID_WIDTH> colors;

    void load_setup(engine::FilePath const& path);
    void refresh_controls();
    void show_preview();
    void draw_preview();
    void fill_step(bool value);
    void randomize_step();
    void rotate_step_left();
    void rotate_step_right();
    void add_step();
    void remove_step();
    void resize_grid(std::int32_t width_index, std::int32_t height_index);
    void choose_image(engine::gui::GUIObject* source, engine::IntrusivePointer<engine::Bitmap>& target);
    void choose_and_load_setup();
    void choose_and_save_setup();
    void generate(bool lamp_array_only);
    void fill_step_bitmap(bool lamp_array_only, AltpacStep const* step, engine::Bitmap* bitmap) const;
    void build_off_map(engine::Bitmap* result, std::int32_t columns, std::int32_t rows) const;
    void delete_existing_files(engine::FilePath const& directory);
    void generate_scene_object(engine::JobState& job, engine::FilePath const& directory);
    void generate_altpac_bulb_model(engine::JobState& job, engine::FilePath const& path, std::int32_t width, std::int32_t height) const;
    std::string identifier_prefix() const;

private:
    void fill_choices(char const* name, std::vector<std::int32_t> const& choices);
    static float channel_fraction(std::uint32_t color, std::uint32_t shift);
    static float blended_channel(std::uint32_t lamp_color, std::uint32_t bulb_color, std::uint32_t off_color, std::uint32_t shift);
    static std::int32_t floor_power_of_two(std::int32_t extent);
    static void reduce_extent(std::int32_t cells, std::int32_t& candidate, std::int32_t& total);
    static void initialize_solid_bitmap(engine::IntrusivePointer<engine::Bitmap>& target, engine::gui::Window* target_window, char const* name, std::uint32_t color);
    static std::int32_t closest_choice(std::vector<std::int32_t> const& choices, std::int32_t target);
    static void take_embedded_bitmap(engine::gui::Window* target_window, engine::JobState& job, engine::XMLTagElement* tag, char const* tag_name,
                                     char const* view_name, engine::IntrusivePointer<engine::Bitmap>& target);
    void add_color_tags(engine::XMLTagElement* setup) const;
    static void add_entry(engine::StandardMesh* mesh, std::int32_t index, engine::RefObject* material, std::int32_t first, std::int32_t second,
                          std::int32_t third);
};

struct AltpacDialog {
    engine::IntrusivePointer<AltpacDialogImpl> impl;

    AltpacDialog();
    AltpacDialog(AltpacDialog const&) = delete;
    AltpacDialog& operator=(AltpacDialog const&) = delete;
    ~AltpacDialog();
    void show();
    static void on_generate_special();
};

engine::IntrusivePointer<engine::Model> altpac_create_model();
}
