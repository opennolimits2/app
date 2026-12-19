#include "nolimits/nativemethods/script_files.hpp"

#include "engine/binary_file.hpp"
#include "engine/file_system.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/job_state.hpp"
#include "engine/log_function.hpp"
#include "engine/material_shader.hpp"
#include "engine/string_w.hpp"
#include "engine/v_string_w.hpp"
#include "engine/video_stream.hpp"
#include "nolimits/foot_step_sound_loading.hpp"
#include "nolimits/main.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/nativemethods/native_methods.hpp"
#include "nolimits/nativemethods/script_resource_map.hpp"
#include "nolimits/park_read_chunks.hpp"
#include "nolimits/rc_sound.hpp"
#include "nolimits/rc_sound_wrapper_to_ref_object.hpp"
#include "nolimits/streamed_sound_wrapper.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <new>
#include <string>
#include <utility>
#include <vector>

namespace nolimits::nativemethods::com::nolimitscoaster {

namespace {

constexpr std::uint32_t FIRST_ARGUMENT = 0;
constexpr std::uint32_t SECOND_ARGUMENT = 1;
constexpr std::int32_t sound_flag_count = 8;
constexpr std::uint32_t legacy_flag_offset = 0xfeed5780;
constexpr std::uint32_t legacy_flag_count = 4;
constexpr std::size_t MAXIMUM_BYTE_ARRAY_LENGTH = 0x7ffffffe;

std::int32_t checked_sound_flags(VMState* state, std::int32_t flags, char const* message) {
    if (static_cast<std::uint32_t>(flags) < static_cast<std::uint32_t>(sound_flag_count)) {
        return flags;
    }
    if (legacy_park_first_threshold() == 0) {
        engine::log_leveled(engine::LogLevel::error, "%s\n", message);
        engine::nlvm::NativeContext const context{.state = state};
        engine::nlvm::throw_illegal_argument_exception(&context, "invalid flags parameter");
    }
    engine::log_leveled(engine::LogLevel::warning, "%s\n", message);
    auto const shifted = static_cast<std::uint32_t>(flags) + legacy_flag_offset;
    return shifted < legacy_flag_count ? static_cast<std::int32_t>(shifted) : flags;
}

enum class SoundFlag {
    ambient = 1u << 0,
    stereo = 1u << 1,
    music = 1u << 2,
};

bool has_sound_flag(std::int32_t flags, SoundFlag flag) {
    return (flags & static_cast<std::int32_t>(flag)) != 0;
}

RCSoundOption sound_options(std::int32_t flags) {
    RCSoundOption options = {};
    if (has_sound_flag(flags, SoundFlag::stereo)) {
        options |= RCSoundOption::stereo;
    }
    if (has_sound_flag(flags, SoundFlag::music)) {
        options |= RCSoundOption::music;
    }
    return options;
}

std::shared_ptr<RCSound> load_script_sound(RCSoundLayer* layer, engine::JobState* job, engine::FilePath const* path, std::int32_t flags) {
    auto const options = sound_options(flags);
    if (!has_sound_flag(flags, SoundFlag::ambient)) {
        return layer->load_sound(job, path, &options, 1.0f, 1.0f, 1.0f);
    }
    return layer->load_ambient_sound(job, path, &options, 1.0f, 1.0f, 1.0f);
}

void attach_static_sound(VMState* state, engine::nlvm::ProtectedReference& result, std::shared_ptr<RCSound>& sound) {
    result = state->native_create_instance(&static_sound_class_name());
    auto* const wrapper = new RCSoundWrapperToRefObject;
    wrapper->sound = std::move(sound);
    engine::IntrusivePointer<engine::RefObject> const owner{wrapper};
    state->native_attach_native_object(&static_sound_native_type(), result.handle, wrapper);
}

void attach_streamed_sound(VMState* state, engine::nlvm::ProtectedReference& result, std::shared_ptr<RCSound> const& sound) {
    auto* const source = sound.get();
    if (!source->relative) {
        source->relative = true;
        source->mark_changed(SoundChange::relative);
    }
    auto* const wrapper = new StreamedSoundWrapper(sound);
    engine::IntrusivePointer<engine::RefObject> const owner{wrapper};
    result = state->native_create_instance(&streamed_sound_class_name());
    state->native_attach_native_object(&streamed_sound_native_type(), result.handle, wrapper);
}

}

bool script_file_path_from_name(std::string const& name, engine::FilePath const& base_path, bool allows_hidden, bool allows_absolute,
                                engine::FilePath* path) {
    if (name.empty()) {
        return false;
    }
    auto previous_was_separator = false;
    for (auto const character : name) {
        if (character == '\\') {
            return false;
        }
        auto const is_separator = character == '/';
        if (previous_was_separator && is_separator) {
            return false;
        }
        previous_was_separator = is_separator;
    }
    if (!allows_absolute && name.front() == '/') {
        return false;
    }
    if (!allows_hidden && name.front() == '.') {
        return false;
    }
    if (name.back() == '/') {
        return false;
    }
    engine::FilePath requested;
    requested.set_text(name.c_str());
    if (requested.text.front() == '/' || requested.protocol_separator() != -1) {
        path->assign(requested);
        return true;
    }
    path->assign(base_path);
    return path->append_path(requested);
}

bool path_access_allowed(engine::FilePath const& base_path, bool restricted, engine::FilePath const& path) {
    if (!restricted) {
        return true;
    }
    std::string protocol;
    path.get_protocol(protocol);
    if (protocol == "base") {
        return false;
    }
    if (protocol != "park") {
        return true;
    }
    protocol.clear();
    base_path.get_protocol(protocol);
    return protocol == "park";
}

engine::FilePath const* script_resource_path(VMState* state, engine::nlvm::ProtectedReference const& identifier, bool restricted) {
    if (identifier.handle == 0) {
        engine::nlvm::NativeContext const context{.state = state};
        engine::nlvm::throw_illegal_argument_exception(&context, "resource id string is null");
    }
    engine::StringW key;
    state->native_get_string(identifier.handle, &key);
    auto const& resources = state->resources;
    engine::FilePath const* result = nullptr;
    if (auto const found = resources.find(key); found != resources.end()) {
        auto const& path = found->second;
        if (path_access_allowed(state->virtual_machine->resource_base_path, restricted, path)) {
            result = &path;
        }
    }
    return result;
}

engine::nlvm::ProtectedReference read_file_bytes(engine::FilePath const& path, VMState* state) {
    engine::nlvm::ProtectedReference result;
    engine::JobState job;
    std::vector<std::uint8_t> bytes;
    if (engine::load_binary_file(job, path, bytes)) {
        auto const count = std::min(bytes.size(), MAXIMUM_BYTE_ARRAY_LENGTH);
        result = state->native_create_byte_array(static_cast<std::int32_t>(count), count == 0 ? nullptr : bytes.data());
    }
    return result;
}

void static_sound_load_from_resource_id(VMState* state) {
    auto const identifier = state->native_get_reference_argument(FIRST_ARGUMENT);
    auto flags = state->native_get_int_argument(SECOND_ARGUMENT);
    engine::nlvm::ProtectedReference result;
    flags = checked_sound_flags(state, flags, "StaticSound.loadFromResourceId: invalid flags parameter");
    engine::JobState job;
    auto const* const path = script_resource_path(state, identifier, false);
    if (path != nullptr && RCSoundLayer::instance() != nullptr) {
        auto sound = load_script_sound(RCSoundLayer::instance(), &job, path, flags);
        if (sound != nullptr) {
            attach_static_sound(state, result, sound);
        }
    }
    state->native_return_reference(result);
}

void static_sound_intern_load_from_file(VMState* state) {
    auto const identifier = state->native_get_reference_argument(FIRST_ARGUMENT);
    auto flags = state->native_get_int_argument(SECOND_ARGUMENT);
    auto const allows_absolute = state->native_get_bool_argument(2);
    engine::nlvm::ProtectedReference result;
    engine::JobState job;
    engine::FilePath path;
    std::string name;
    flags = checked_sound_flags(state, flags, "StaticSound.loadFromFile: invalid flags parameter");
    state->native_get_utf8_string(identifier.handle, &name);
    auto const resolved = script_file_path_from_name(name, state->virtual_machine->resource_base_path, true, allows_absolute, &path);
    if (resolved && RCSoundLayer::instance() != nullptr) {
        std::string file_name;
        path.get_file_name(file_name);
        engine::StringW wide;
        wide.assign_utf8_string(file_name);
        wide.convert_to_lower_case();
        engine::StringW lower_case_name(std::move(wide));
        auto sound = load_script_sound(RCSoundLayer::instance(), &job, &path, flags);
        if (sound != nullptr) {
            attach_static_sound(state, result, sound);
        }
    }
    state->native_return_reference(result);
}

void streamed_sound_load_from_resource_id(VMState* state) {
    auto const identifier = state->native_get_reference_argument(FIRST_ARGUMENT);
    engine::nlvm::ProtectedReference result;
    engine::JobState job;
    auto const* const path = script_resource_path(state, identifier, false);
    if (path != nullptr && RCSoundLayer::instance() != nullptr && !path->text.empty()) {
        auto const sound = RCSoundLayer::instance()->load_streamed_sound(&job, path);
        if (sound != nullptr) {
            attach_streamed_sound(state, result, sound);
        }
    }
    state->native_return_reference(result);
}

void streamed_sound_intern_load_from_file(VMState* state) {
    auto const identifier = state->native_get_reference_argument(FIRST_ARGUMENT);
    auto const allows_absolute = state->native_get_bool_argument(SECOND_ARGUMENT);
    engine::nlvm::ProtectedReference result;
    engine::FilePath path;
    std::string name;
    state->native_get_utf8_string(identifier.handle, &name);
    auto const resolved = script_file_path_from_name(name, state->virtual_machine->resource_base_path, true, allows_absolute, &path);
    if (resolved && RCSoundLayer::instance() != nullptr) {
        engine::JobState job;
        if (!path.text.empty() && RCSoundLayer::instance() != nullptr) {
            auto const sound = RCSoundLayer::instance()->load_streamed_sound(&job, &path);
            if (sound != nullptr) {
                attach_streamed_sound(state, result, sound);
            }
        }
    }
    state->native_return_reference(result);
}

void streamed_video_intern_load_from_file(VMState* state) {
    auto const identifier = state->native_get_reference_argument(FIRST_ARGUMENT);
    auto const allows_absolute = state->native_get_bool_argument(SECOND_ARGUMENT);
    engine::nlvm::ProtectedReference result;
    if (identifier.handle != 0) {
        engine::FilePath path;
        std::string name;
        state->native_get_utf8_string(identifier.handle, &name);
        if (script_file_path_from_name(name, state->virtual_machine->resource_base_path, true, allows_absolute, &path)) {
            engine::JobState job;
            if (!path.text.empty()) {
                auto const opened = engine::open_file(path);
                if (opened != nullptr) {
                    engine::IntrusivePointer<engine::VideoStream> stream{new engine::VideoStream()};
                    stream->open_file(opened.get(), engine::VideoTextureMode::luma_and_interleaved_chroma, true);
                    if (stream->play_handle != nullptr) {
                        stream->enable_audio(true);
                    } else {
                        stream.reset();
                    }
                    result = state->native_create_instance(&streamed_video_class_name());
                    state->native_attach_native_object(&streamed_video_native_type(), result.handle, stream.get());
                }
            }
        }
    }
    state->native_return_reference(result);
}

void tools_intern_load_text_file(VMState* state) {
    engine::nlvm::ProtectedReference result;
    auto const identifier = state->native_get_reference_argument(FIRST_ARGUMENT);
    auto const allows_absolute = state->native_get_bool_argument(SECOND_ARGUMENT);
    std::string text;
    engine::FilePath path;
    state->native_get_utf8_string(identifier.handle, &text);
    auto const& base_path = state->virtual_machine->resource_base_path;
    if (script_file_path_from_name(text, base_path, true, allows_absolute, &path) && path_access_allowed(base_path, true, path)) {
        engine::JobState job;
        if (engine::load_text_file(job, path, text, true)) {
            result = state->native_create_string_from_utf8(text);
        }
    }
    state->native_return_reference(result);
}

void tools_load_text_file_from_resource_id(VMState* state) {
    engine::nlvm::ProtectedReference result;
    auto const identifier = state->native_get_reference_argument(FIRST_ARGUMENT);
    engine::JobState job;
    auto const* const path = script_resource_path(state, identifier, true);
    if (path != nullptr) {
        std::string text;
        if (engine::load_text_file(job, *path, text, true)) {
            engine::StringW wide;
            wide.assign_utf8_string(text);
            result = state->native_create_string(wide);
        }
    }
    state->native_return_reference(result);
}

void tools_intern_load_binary_file(VMState* state) {
    engine::nlvm::ProtectedReference result;
    auto const identifier = state->native_get_reference_argument(FIRST_ARGUMENT);
    auto const allows_absolute = state->native_get_bool_argument(SECOND_ARGUMENT);
    std::string name;
    engine::FilePath path;
    state->native_get_utf8_string(identifier.handle, &name);
    auto const& base_path = state->virtual_machine->resource_base_path;
    if (script_file_path_from_name(name, base_path, true, allows_absolute, &path) && path_access_allowed(base_path, true, path)) {
        result = read_file_bytes(path, state);
    }
    state->native_return_reference(result);
}

void tools_load_binary_file_from_resource_id(VMState* state) {
    engine::nlvm::ProtectedReference result;
    auto const identifier = state->native_get_reference_argument(FIRST_ARGUMENT);
    engine::JobState job;
    auto const* const path = script_resource_path(state, identifier, true);
    if (path != nullptr) {
        result = read_file_bytes(*path, state);
    }
    state->native_return_reference(result);
}

}
