#pragma once

#include "engine/gui/gui_dialog.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/ref_object.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace engine {
struct SoundPlayHandle;
}

namespace engine::gui {
struct DataExchange;
struct GUIObject;
struct ObjectEventData;
}

namespace nolimits {
struct SoundLooperFrame {
    float left = 0;
    float right = 0;
};

enum class CrossfadeFunction {
    sqrt,
    linear,
    cubic,
    quintic,
};

struct CrossfadeFunctionEntry {
    std::string name;
    CrossfadeFunction function = CrossfadeFunction::sqrt;
    bool is_default = false;
};

struct CrossfadeSelection {
    std::uint8_t type = 0;
    CrossfadeFunction function = CrossfadeFunction::sqrt;
};

struct SoundLooperDialog : engine::gui::Dialog {
    SoundLooperDialog();
    ~SoundLooperDialog() override;

    using engine::gui::Dialog::handle_object_event;
    bool handle_object_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data) override;
    void exchange_data(engine::gui::DataExchange* exchange) override;
    void update_controls() override;

    std::vector<SoundLooperFrame> frames;
    std::uint32_t frequency = 0;
    std::vector<CrossfadeFunctionEntry> crossfade_functions;
    std::vector<CrossfadeSelection> crossfade_selections;
    bool stereo = false;
    bool playing = false;
    engine::IntrusivePointer<engine::SoundPlayHandle> playback_handle;

    void refresh_controls();
    void open();
    void save();
    void play();
    void stop();
    void close();
    void render(std::vector<std::int16_t>* samples, bool* stereo_output, std::uint32_t* frequency_output);
    CrossfadeFunction crossfade_function(std::int32_t selection) const;
};

}
