#include "nolimits/lua/lua_scripts.hpp"

#include "engine/file.hpp"
#include "engine/file_system_manager.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/external_ride_camera.hpp"
#include "nolimits/lua/block_binding.hpp"
#include "nolimits/lua/coaster_binding.hpp"
#include "nolimits/lua/external_ride_view_binding.hpp"
#include "nolimits/lua/math3d_binding.hpp"
#include "nolimits/lua/scene_object_binding.hpp"
#include "nolimits/lua/scene_object_element_binding.hpp"
#include "nolimits/lua/scene_object_light_binding.hpp"
#include "nolimits/lua/section_binding.hpp"
#include "nolimits/lua/simulation_binding.hpp"
#include "nolimits/lua/special_track_binding.hpp"
#include "nolimits/lua/tools_binding.hpp"
#include "nolimits/lua/train_binding.hpp"
#include "nolimits/play_view.hpp"
#include "nolimits/scene_object.hpp"
#include "nolimits/scene_object_instance.hpp"
#include "nolimits/script.hpp"
#include "nolimits/script_collection.hpp"

#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace nolimits::lua {

namespace {

struct LuaScript {
    std::string name;
    std::string source;
    std::string directory;
    NLCoaster* coaster = nullptr;
    sol::environment environment;
    std::vector<sol::protected_function> tick_handlers;
};

std::mutex& scripts_mutex() {
    static auto* const mutex = new std::mutex;
    return *mutex;
}

std::unordered_map<void const*, LuaScript>& scripts() {
    static auto* const instances = new std::unordered_map<void const*, LuaScript>;
    return *instances;
}

sol::state& lua_state() {
    static auto* const state = [] {
        auto* const created = new sol::state;
        created->open_libraries(sol::lib::base, sol::lib::math, sol::lib::string, sol::lib::table, sol::lib::package);
        sol::table const types = created->create_table();
        created->registry()["engine_types"] = types;
        bind_math3d(*created, types);
        bind_tools(*created);
        bind_simulation(*created, types);
        bind_scene_object(types);
        bind_scene_object_element(types);
        bind_scene_object_light(types);
        bind_coaster(types);
        bind_block(types);
        bind_section(types);
        bind_special_track(types);
        bind_train(types);
        bind_external_ride_view(types);
        return created;
    }();
    return *state;
}

void report_error(LuaScript const& script, sol::error const& error) {
    std::fprintf(stderr, "lua: %s: %s\n", script.name.c_str(), error.what());
}

std::optional<std::string> read_engine_file(std::string const& name) {
    engine::FilePath path;
    path.text = name;
    auto const opened = engine::FileSystemManager::instance().open_file(path);
    if (opened == nullptr || !opened->open_for_reading()) {
        return std::nullopt;
    }
    std::string source(static_cast<std::size_t>(opened->size()), '\0');
    source.resize(opened->read(source.data(), 1, source.size()));
    opened->close();
    return source;
}

std::optional<std::string> read_override_file(std::filesystem::path const& path) {
    std::ifstream stream(path);
    if (!stream) {
        return std::nullopt;
    }
    return std::string(std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>());
}

std::string install_relative(std::string const& path) {
    auto const colon = path.find(':');
    if (colon != std::string::npos) {
        return path.substr(colon + 1);
    }
    auto const parks = path.rfind("/parks/");
    return parks == std::string::npos ? path : path.substr(parks + 1);
}

std::optional<LuaScript> find_lua_script(ScriptCollection const& collection) {
    for (auto const& script : collection.scripts) {
        auto const name = script.class_path.text + "/" + script.class_name;
        std::optional<std::string> source;
        std::string directory;
        if (script.class_name.ends_with(".lua")) {
            source = read_engine_file(name);
        } else if (auto const* const root = std::getenv("NL2_LUA_SCRIPTS")) {
            auto const folder = std::filesystem::path(root) / install_relative(script.class_path.text);
            source = read_override_file(folder / (script.class_name + ".lua"));
            directory = folder.string();
        }
        if (source) {
            return LuaScript{.name = name, .source = std::move(*source), .directory = std::move(directory), .coaster = nullptr, .environment = {}, .tick_handlers = {}};
        }
    }
    return std::nullopt;
}

void add_to_package_path(sol::state& state, std::string const& directory) {
    if (directory.empty()) {
        return;
    }
    auto const entry = directory + "/?.lua;";
    std::string const path = state["package"]["path"];
    if (path.find(entry) == std::string::npos) {
        state["package"]["path"] = entry + path;
    }
}

template <typename BindContext>
bool run_script(LuaScript& script, BindContext const& bind_context) {
    auto& state = lua_state();
    add_to_package_path(state, script.directory);
    script.environment = sol::environment(state, sol::create, state.globals());
    bind_context(script.environment);
    script.environment["on_event"] = [&script](std::string const& event, sol::protected_function handler) {
        if (event != "tick") {
            throw sol::error("Unknown event '" + event + "'");
        }
        script.tick_handlers.push_back(std::move(handler));
    };
    auto const result = state.safe_script(script.source, script.environment, sol::script_pass_on_error, script.name);
    if (!result.valid()) {
        report_error(script, result);
        return false;
    }
    return true;
}

bool run_tick_handlers(LuaScript const& script, float delta_seconds) {
    for (auto const& handler : script.tick_handlers) {
        auto const result = handler(delta_seconds);
        if (!result.valid()) {
            report_error(script, result);
            return false;
        }
    }
    return true;
}

void forget_script(LuaScript const& script) {
    if (script.coaster != nullptr) {
        forget_block_system_controller(script.coaster);
    }
}

}

bool create_scene_object_script(SceneObjectInstance* instance) {
    auto lua_script = find_lua_script(instance->scene_object->data.scripts);
    if (!lua_script) {
        return false;
    }
    std::lock_guard const lock(scripts_mutex());
    scripts().insert_or_assign(instance, std::move(*lua_script));
    return true;
}

void start_scene_object_script(SceneObjectInstance* instance) {
    std::lock_guard const lock(scripts_mutex());
    auto const entry = scripts().find(instance);
    if (entry == scripts().end()) {
        return;
    }
    auto const started = run_script(entry->second, [instance](sol::environment& environment) {
        environment["scene_object"] = SceneObject{.instance = instance};
    });
    if (!started) {
        scripts().erase(entry);
    }
}

void stop_scene_object_script(SceneObjectInstance* instance) {
    std::lock_guard const lock(scripts_mutex());
    scripts().erase(instance);
}

bool start_coaster_script(NLCoaster* coaster) {
    auto lua_script = find_lua_script(coaster->script_collection);
    if (!lua_script) {
        return false;
    }
    lua_script->coaster = coaster;
    std::lock_guard const lock(scripts_mutex());
    forget_block_system_controller(coaster);
    auto& script = scripts().insert_or_assign(coaster, std::move(*lua_script)).first->second;
    auto const started = run_script(script, [coaster](sol::environment& environment) {
        environment["coaster"] = Coaster{.coaster = coaster};
    });
    if (!started) {
        forget_script(script);
        scripts().erase(coaster);
    }
    return true;
}

void dispatch_coaster_events(NLCoaster* coaster) {
    std::lock_guard const lock(scripts_mutex());
    if (scripts().contains(coaster)) {
        dispatch_block_system_events(coaster);
    }
}

void stop_all_scripts() {
    std::lock_guard const lock(scripts_mutex());
    for (auto const& [key, script] : scripts()) {
        forget_script(script);
    }
    scripts().clear();
    created_external_ride_cameras().clear();
}

void tick() {
    std::lock_guard const lock(scripts_mutex());
    if (scripts().empty()) {
        return;
    }
    auto const delta_seconds = current_tick_seconds();
    for (auto entry = scripts().begin(); entry != scripts().end();) {
        if (run_tick_handlers(entry->second, delta_seconds)) {
            ++entry;
        } else {
            forget_script(entry->second);
            entry = scripts().erase(entry);
        }
    }
}

}
