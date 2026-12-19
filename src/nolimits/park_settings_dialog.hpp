#pragma once

#include "engine/file_path.hpp"
#include "engine/gui/gui_dialog.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace engine::gui {
struct DataExchange;
struct GUIObject;
struct ObjectEventData;
}

namespace nolimits {
enum class LoadingPanelPosition;

struct ParkSettingsDialog : engine::gui::Dialog {
    explicit ParkSettingsDialog(bool name_read_only);

    void help_requested() override;
    bool handle_action(engine::gui::View* view) override;
    void exchange_data(engine::gui::DataExchange* exchange) override;
    void update_controls() override;

    std::string name;
    std::string author;
    std::string description;
    engine::FilePath preview_image;
    LoadingPanelPosition loading_position{};
    bool editable = false;
    bool demo_compatible = false;

    void update_preview_image();
    void browse_preview_image();

private:
    static void check_preview_image(engine::gui::DialogResult dialog_result, engine::FilePath& path);
    static std::int32_t rounded_dimension(float value);
};
}
