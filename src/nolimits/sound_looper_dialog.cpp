#include "nolimits/sound_looper_dialog.hpp"

#include "engine/file.hpp"
#include "engine/file_path.hpp"
#include "engine/file_system.hpp"
#include "engine/gui/combo_box_view.hpp"
#include "engine/gui/gui_data_exchange.hpp"
#include "engine/gui/gui_event.hpp"
#include "engine/gui/gui_message_dialog.hpp"
#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_view.hpp"
#include "engine/gui/gui_window.hpp"
#include "engine/job_state.hpp"
#include "engine/log_function.hpp"
#include "engine/sound_file.hpp"
#include "engine/sound_play_handle.hpp"
#include "engine/spline.hpp"
#include "engine/text_format.hpp"
#include "nolimits/chosen_files.hpp"
#include "nolimits/editor_commands.hpp"
#include "nolimits/editor_import_coaster.hpp"
#include "nolimits/main.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/multi_browser.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <new>
#include <string>
#include <utility>
#include <vector>

namespace nolimits {

namespace {

constexpr std::uint32_t WAVE_HEADER_SIZE = 0x24;
constexpr std::uint32_t FORMAT_CHUNK_SIZE = 0x10;
constexpr std::uint16_t WAVE_FORMAT_PCM = 1;
constexpr std::uint16_t WAVE_BLOCK_ALIGNMENT = 4;
constexpr std::uint8_t eight_bits = 8;
constexpr std::uint8_t sixteen_bits = 0x10;
constexpr auto UNSIGNED_BYTE_CENTER = -127.5f;
constexpr auto UNSIGNED_BYTE_RANGE = 127.5f;
constexpr auto SIGNED_SHORT_SCALE = 0x1p-15f;

float limit_sample(float value) {
    return value > -1.0f ? std::fmin(value, 1.0f) : -1.0f;
}

std::int16_t to_short_sample(float value) {
    auto const scaled = value * 32768.0f;
    auto const rounding = !(scaled >= 0.0f) ? -0.49999988f : 0.5f;
    auto converted = static_cast<std::int32_t>(scaled + rounding);
    converted = converted < INT16_MAX ? converted : INT16_MAX;
    converted = converted > INT16_MIN ? converted : INT16_MIN;
    return static_cast<std::int16_t>(converted);
}

}

CrossfadeFunction SoundLooperDialog::crossfade_function(std::int32_t selection) const {
    auto const count = crossfade_functions.size();
    if (selection >= 0 && static_cast<std::uint64_t>(static_cast<std::uint32_t>(selection)) < count) {
        return crossfade_functions[selection].function;
    }
    for (auto const& entry : crossfade_functions) {
        if (entry.is_default) {
            return entry.function;
        }
    }
    return CrossfadeFunction::sqrt;
}

SoundLooperDialog::SoundLooperDialog() {
    auto* entry = &crossfade_functions.emplace_back();
    entry->name.assign("Sqrt");
    entry->function = CrossfadeFunction::sqrt;
    entry->is_default = true;
    entry = &crossfade_functions.emplace_back();
    entry->name.assign("Linear");
    entry->function = CrossfadeFunction::linear;
    entry->is_default = false;
    entry = &crossfade_functions.emplace_back();
    entry->name.assign("Cubic");
    entry->function = CrossfadeFunction::cubic;
    entry->is_default = false;
    entry = &crossfade_functions.emplace_back();
    entry->name.assign("Quintic");
    entry->function = CrossfadeFunction::quintic;
    entry->is_default = false;
    engine::FilePath const layout_path("base:data/gui/editor/experimental/soundlooper.xml");
    load_path(layout_path, true);
    auto const combo_box = find_combo_box_view("crossfadefunction.combobox");
    if (combo_box.get() != nullptr) {
        combo_box->clear_items(false);
        for (auto const& function : crossfade_functions) {
            combo_box->add_item(function.name.c_str(), false);
        }
        combo_box->refresh_items();
    }
}

SoundLooperDialog::~SoundLooperDialog() {
    if (playback_handle != nullptr) {
        engine::SoundLockScope scope;
        engine::SoundLayer::instance()->stop(scope.lock, playback_handle.get());
        playback_handle.reset();
    }
}

void SoundLooperDialog::refresh_controls() {
    auto* const window = this;
    auto const has_frames = !frames.empty();
    auto const is_playing = playing;
    window->set_view_enabled("open.button", !has_frames);
    window->set_view_enabled("saveas.button", has_frames);
    window->set_view_enabled("close.button", has_frames);
    window->set_view_enabled("play.button", has_frames && !is_playing);
    window->set_view_enabled("stop.button", has_frames && is_playing);
    window->set_view_enabled("crossfade.slider", has_frames);
    double crossfade = 0;
    window->get_view_numeric("crossfade.slider", &crossfade);
    auto const percent = crossfade * 100.0;
    auto const whole = std::floor(percent);
    auto const tenths_source = (percent - whole) * 10.0;
    auto tenths = tenths_source;
    if (tenths_source >= 9.0) {
        tenths = 9.0;
    } else if (tenths_source <= 0.0) {
        tenths = 0.0;
    }
    auto const whole_value = static_cast<std::int32_t>(whole);
    auto const rounding = !(tenths >= 0.0) ? -0x1.ffffffffffffcp-2 : 0.5;
    auto const tenths_value = static_cast<std::int32_t>(tenths + rounding);
    std::string text;
    engine::format_text(text, "Crossfade %d.%d%%", whole_value, tenths_value);
    window->set_view_text_string("crossfade.label", &text);
}

void SoundLooperDialog::update_controls() {
    Dialog::update_controls();
    refresh_controls();
}

void SoundLooperDialog::exchange_data(engine::gui::DataExchange* exchange) {
    auto function = CrossfadeFunction::sqrt;
    for (auto const& selection : crossfade_selections) {
        if (selection.type == 0) {
            function = selection.function;
            break;
        }
    }
    std::int32_t selected = -1;
    std::int32_t index = 0;
    for (auto const& entry : crossfade_functions) {
        if (entry.function == function) {
            selected = index;
            break;
        }
        ++index;
    }
    if (selected < 0) {
        index = 0;
        for (auto const& entry : crossfade_functions) {
            if (entry.is_default) {
                selected = index;
                break;
            }
            ++index;
        }
    }
    exchange->integer("crossfadefunction.combobox", &selected);
    if (selected < 0 || static_cast<std::uint32_t>(selected) >= crossfade_functions.size()) {
        for (auto const& entry : crossfade_functions) {
            if (entry.is_default) {
                break;
            }
        }
    }
}

bool SoundLooperDialog::handle_object_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data) {
    using engine::gui::ViewEvent;
    auto const type = static_cast<ViewEvent>(data->type);
    if (type == ViewEvent::numeric_value_changed || type == ViewEvent::integer_value_changed) {
        auto const matches = type == ViewEvent::numeric_value_changed ? source->has_identifier("crossfade.slider")
                                                                      : source->has_identifier("crossfadefunction.combobox");
        if (!matches) {
            return false;
        }
        if (frames.empty()) {
            return true;
        }
        if (playing) {
            stop();
            play();
        }
        refresh_controls();
        return true;
    }
    if (type != ViewEvent::pressed) {
        return false;
    }
    if (source->has_identifier("open.button")) {
        open();
        return true;
    }
    if (source->has_identifier("saveas.button")) {
        save();
        return true;
    }
    if (source->has_identifier("close.button")) {
        close();
        refresh_controls();
        return true;
    }
    if (source->has_identifier("play.button")) {
        play();
        return true;
    }
    if (source->has_identifier("stop.button")) {
        stop();
        return true;
    }
    return false;
}

void SoundLooperDialog::open() {
    engine::JobState job;
    ChosenFiles chosen;
    close();
    engine::gui::FileDialogFlag const flags{};
    bool accepted = false;
    {
        engine::FilePath const directory;
        accepted = choose_existing_files("Select Sound File", nullptr, "nolimits::browsesoundfile", &directory, "All supported sound files|*.wav;*.ogg|WAV sound file (*.wav)|*.wav|Ogg-Vorbis sound file (*.ogg)|*.ogg||", &chosen.files, nullptr,
                                         &flags);
    }
    if (accepted && chosen.files.size() == 1) {
        auto const sound = engine::get_sound_file(job, chosen.files[0], engine::SoundLoadOption{});
        if (sound.get() != nullptr) {
            auto const buttons = engine::gui::MessageDialogFlag::ok | engine::gui::MessageDialogFlag::error_icon;
            if (!sound->open()) {
                engine::gui::MessageDialog::show_modal("Open", "Cannot open file", &buttons);
            } else {
                auto const samples = sound->total_samples();
                auto const format = sound->format();
                engine::log_notice("Loaded! Channels: %d; Bits: %d; Samples: %d; Rate: %d\n", static_cast<std::int32_t>(format.channels), static_cast<std::int32_t>(format.bits),
                                 static_cast<std::int32_t>(sound->total_samples()), static_cast<std::int32_t>(format.frequency));
                if (static_cast<std::uint32_t>(format.channels - 1) > 1 || (format.bits != sixteen_bits && format.bits != eight_bits) || samples == 0 ||
                    format.frequency == 0) {
                    engine::gui::MessageDialog::show_modal("Open", "Unsupported sound file format", &buttons);
                } else {
                    frequency = format.frequency;
                    stereo = format.channels == 2;
                    frames.resize(samples);
                    if (format.bits == eight_bits) {
                        for (std::uint64_t index = 0; index != samples; ++index) {
                            std::uint8_t sample[4];
                            sound->read(1, sample);
                            auto const is_stereo = stereo;
                            auto const left = limit_sample((static_cast<float>(sample[0]) + UNSIGNED_BYTE_CENTER) / UNSIGNED_BYTE_RANGE);
                            frames[index].left = left;
                            auto right = left;
                            if (is_stereo) {
                                right = limit_sample((static_cast<float>(sample[1]) + UNSIGNED_BYTE_CENTER) / UNSIGNED_BYTE_RANGE);
                            }
                            frames[index].right = right;
                        }
                    } else if (format.bits == sixteen_bits) {
                        for (std::uint64_t index = 0; index != samples; ++index) {
                            std::int16_t sample[2];
                            sound->read(1, sample);
                            auto const is_stereo = stereo;
                            auto const left = limit_sample(static_cast<float>(sample[0]) * SIGNED_SHORT_SCALE);
                            frames[index].left = left;
                            auto right = left;
                            if (is_stereo) {
                                right = limit_sample(static_cast<float>(sample[1]) * SIGNED_SHORT_SCALE);
                            }
                            frames[index].right = right;
                        }
                    }
                }
                sound->close();
            }
        }
    }
    refresh_controls();
}

void SoundLooperDialog::save() {
    if (frames.empty()) {
        return;
    }
    std::vector<std::int16_t> samples;
    bool stereo_output = false;
    std::uint32_t rate = 0;
    render(&samples, &stereo_output, &rate);
    std::uint64_t const channels = stereo_output ? 2 : 1;
    std::uint64_t const frame_count = samples.size() / channels;
    if (frame_count == 0) {
        return;
    }
    engine::FilePath path;
    bool accepted = false;
    {
        engine::FilePath const directory;
        accepted = choose_file("Save Sound File", ".wav", "nolimits::browsesoundfile", &directory, "WAV sound file (*.wav)|*.wav||", &path, nullptr);
    }
    if (!accepted) {
        return;
    }
    auto const reference = engine::open_normal_file(path);
    if (reference == nullptr) {
        return;
    }
    auto* const file = reference.get();
    if (file->open_for_writing()) {
        auto const data_bytes = static_cast<std::uint32_t>(static_cast<std::uint32_t>(frame_count) * static_cast<std::uint32_t>(channels)) << 1;
        file->write_text("RIFF", false);
        file->write_uint32(data_bytes + WAVE_HEADER_SIZE);
        file->write_text("WAVE", false);
        file->write_text("fmt ", false);
        file->write_uint32(FORMAT_CHUNK_SIZE);
        file->write_uint16(WAVE_FORMAT_PCM);
        file->write_uint16(static_cast<std::uint16_t>(channels));
        file->write_uint32(rate);
        file->write_uint32(static_cast<std::uint32_t>(channels) * rate * 2);
        file->write_uint16(WAVE_BLOCK_ALIGNMENT);
        file->write_uint16(0x10);
        file->write_text("data", false);
        file->write_uint32(data_bytes);
        std::size_t position = 0;
        for (std::uint64_t frame = 0; frame != frame_count; ++frame) {
            for (std::uint64_t channel = 0; channel != channels; ++channel) {
                file->write_uint16(static_cast<std::uint16_t>(samples[position]));
                ++position;
            }
        }
        file->close();
    }
}

void SoundLooperDialog::play() {
    if (frames.empty() || playing) {
        return;
    }
    if (playback_handle != nullptr) {
        engine::SoundLockScope scope;
        engine::SoundLayer::instance()->stop(scope.lock, playback_handle.get());
        playback_handle.reset();
    }
    std::uint32_t rate = 0;
    bool stereo_output = false;
    std::vector<std::int16_t> samples;
    render(&samples, &stereo_output, &rate);
    std::uint64_t const channel_count = stereo_output ? 2 : 1;
    std::uint64_t const sample_count = samples.size() / channel_count;
    auto* const layer = engine::SoundLayer::instance();
    if (layer != nullptr && sample_count != 0) {
        engine::JobState job;
        auto created = layer->create_static_sound_from_memory(job, reinterpret_cast<std::uint8_t const*>(samples.data()), sample_count,
                                                              stereo_output, rate, engine::SoundLoadOption{});
        playback_handle = std::move(created);
        if (playback_handle != nullptr) {
            engine::SoundLockScope scope;
            auto* const handle = playback_handle.get();
            layer->set_relative(scope.lock, handle, true);
            layer->set_gain(scope.lock, handle, 1.0f);
            layer->play(scope.lock, handle, true);
        }
    }
    playing = true;
    refresh_controls();
}

void SoundLooperDialog::stop() {
    if (frames.empty() || !playing) {
        return;
    }
    if (playback_handle != nullptr) {
        {
            engine::SoundLockScope scope;
            engine::SoundLayer::instance()->stop(scope.lock, playback_handle.get());
        }
        if (playback_handle != nullptr) {
            engine::SoundLockScope scope;
            engine::SoundLayer::instance()->stop(scope.lock, playback_handle.get());
            playback_handle.reset();
        }
    }
    playing = false;
    refresh_controls();
}

void SoundLooperDialog::close() {
    if (playing) {
        playing = false;
    }
    frames.clear();
    stereo = false;
    frequency = 0;
    if (playback_handle != nullptr) {
        engine::SoundLockScope scope;
        engine::SoundLayer::instance()->stop(scope.lock, playback_handle.get());
        playback_handle.reset();
    }
    set_view_numeric("crossfade.slider", 0.0);
}

void SoundLooperDialog::render(std::vector<std::int16_t>* samples, bool* stereo_output, std::uint32_t* frequency_output) {
    samples->clear();
    *stereo_output = false;
    *frequency_output = 0;
    if (frames.empty()) {
        return;
    }
    *stereo_output = stereo;
    *frequency_output = frequency;
    std::vector<SoundLooperFrame> mixed;
    float slider = 0;
    get_view_float("crossfade.slider", &slider);
    auto const total = static_cast<std::uint64_t>(frames.size());
    slider = slider > 0.0f ? std::fmin(slider, 1.0f) : 0.0f;
    auto const fade_limit = static_cast<std::uint64_t>(static_cast<float>(total) * 0.5f * slider);
    auto const half = total >> 1;
    auto const fade = half < fade_limit ? half : fade_limit;
    auto const doubled_fade = fade << 1;
    auto const middle = total - doubled_fade;
    auto const mixed_count = middle + fade;
    mixed.reserve(mixed_count);
    std::int32_t selection;
    auto function = CrossfadeFunction::linear;
    if (get_view_integer("crossfadefunction.combobox", &selection)) {
        function = crossfade_function(selection);
    }
    if (fade != 0) {
        auto const fade_size = static_cast<float>(fade);
        for (std::uint64_t index = 0; index != fade; ++index) {
            auto& mixed_frame = mixed.emplace_back();
            auto position = (static_cast<float>(index) + 0.5f) / fade_size;
            position = position > 0.0f ? std::fmin(position, 1.0f) : 0.0f;
            auto const remaining = 1.0f - position;
            auto fade_in = position;
            auto fade_out = remaining;
            if (function == CrossfadeFunction::sqrt) {
                fade_in = std::pow(position, 0.5f);
                fade_out = std::pow(remaining, 0.5f);
            } else if (function == CrossfadeFunction::cubic) {
                fade_in = engine::Spline::fade_cubic_with_clamp(position);
                fade_out = 1.0f - fade_in;
            } else if (function == CrossfadeFunction::quintic) {
                fade_in = engine::Spline::fade_quintic_with_clamp(position);
                fade_out = 1.0f - fade_in;
            }
            auto const& head = frames[index];
            auto const& tail = frames[mixed_count + index];
            mixed_frame.left = limit_sample(head.left * fade_in + fade_out * tail.left);
            mixed_frame.right = limit_sample(head.right * fade_in + fade_out * tail.right);
        }
    }
    if (total != doubled_fade) {
        for (std::uint64_t index = 0; index != middle; ++index) {
            auto& mixed_frame = mixed.emplace_back();
            auto const& source = frames[index + fade];
            mixed_frame.left = limit_sample(source.left);
            mixed_frame.right = limit_sample(source.right);
        }
    }
    if (!mixed.empty()) {
        float peak = 0;
        for (auto const& mixed_frame : mixed) {
            auto const left = std::fabs(mixed_frame.left);
            peak = left > peak ? left : peak;
            auto const right = std::fabs(mixed_frame.right);
            peak = right > peak ? right : peak;
        }
        if (peak > 0.0f) {
            for (auto& mixed_frame : mixed) {
                mixed_frame.left = mixed_frame.left / peak;
                mixed_frame.right = mixed_frame.right / peak;
            }
        }
    }
    auto const count = mixed.size();
    if (stereo) {
        samples->reserve(count * 2);
        for (auto const& mixed_frame : mixed) {
            samples->push_back(to_short_sample(mixed_frame.left));
            samples->push_back(to_short_sample(mixed_frame.right));
        }
        return;
    }
    samples->reserve(count);
    for (auto const& mixed_frame : mixed) {
        samples->push_back(to_short_sample(mixed_frame.left));
    }
}

}
