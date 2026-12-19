#pragma once

#include "engine/gui/gui_dialog.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <random>
#include <vector>

namespace engine::gui {
struct DataExchange;
struct GUIObject;
}

namespace nolimits {
struct Park;

struct GenerateTerrainDialog : engine::gui::Dialog {
    GenerateTerrainDialog();

    bool handle_pressed(engine::gui::GUIObject* source) override;
    void help_requested() override;
    void exchange_data(engine::gui::DataExchange* exchange) override;
    void update_controls() override;

    double roughness;
    double water_percentage;
    double maximum_height;
    double smoothing_passes;
    double perlin_size;
    double perlin_persistence;
    std::int32_t mode = 0;
    engine::IntrusivePointer<Park> park;
    std::vector<float> heights;
    std::int32_t width = 0;
    std::int32_t depth = 0;

    void release_heights();
    void generate();
    void erode();
    void generate_diamond_square(float inverse_roughness, std::mt19937& random);
    void generate_perlin(float scale, float persistence, std::mt19937& random);
    void filter(float factor);
    void update_preview();
    void erode_step();
};

}
