#include "nolimits/nativemethods/native_methods.hpp"

#include "engine/engine.hpp"
#include "engine/file.hpp"
#include "engine/file_path.hpp"
#include "engine/allege.hpp"
#include "engine/scalar_math.hpp"
#include "engine/string_tools.hpp"
#include "nolimits/block_system.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/entity_name_paths.hpp"
#include "nolimits/main.hpp"
#include "nolimits/park.hpp"
#include "nolimits/play.hpp"
#include "nolimits/scene_object.hpp"
#include "nolimits/scene_object_instance.hpp"
#include "nolimits/script_collection.hpp"
#include "nolimits/section.hpp"
#include "nolimits/special_track.hpp"

#include <cstddef>
#include <cstdint>
#include <new>
#include <string>
#include <vector>

namespace nolimits::nativemethods::com::nolimitscoaster {
namespace {
constexpr std::int64_t NO_INTEGER_PARAMETER = 0x80000000;
constexpr std::int32_t NO_SPECIAL_TRACK_INDEX = -1;
constexpr std::size_t QUALIFIED_NAME_COMPONENT_COUNT = 2;

struct ParameterArguments {
    std::uint32_t name_handle = 0;
    std::int32_t entity = 0;
};

ParameterArguments pop_parameter_arguments(VMState* state, SceneObject const& native) {
    auto const name_handle = state->native_pop_reference();
    auto const self = state->native_pop_reference();
    return {.name_handle = name_handle, .entity = state->native_get_int_field(self, &native.entity)};
}

std::string read_text(VMState* state, std::uint32_t handle) {
    std::string text;
    if (handle != 0) {
        state->native_get_utf8_string(handle, &text);
    }
    return text;
}

template <typename Accepts, typename Use>
void visit_script_parameter(VMState* state, std::int32_t entity, std::string const& name, Accepts accepts, Use use) {
    auto* const instance = scene_object_instance_for_entity(state, entity);
    if (instance == nullptr) {
        return;
    }
    SimulationLock const lock;
    for (auto const& parameter : instance->scene_object->data.scripts.parameters) {
        if (parameter.id != name) {
            continue;
        }
        if (!accepts(parameter.type)) {
            return;
        }
        use(parameter, instance->script_parameter_value(name));
        return;
    }
}

constexpr auto accepts_type(ScriptParameterType wanted) {
    return [wanted](ScriptParameterType type) { return type == wanted; };
}

std::int32_t named_entity(VMState* state, std::string const& path, void const* interface) {
    auto const entity = engine::entity_id_for_name(path);
    if (entity == 0) {
        return 0;
    }
    if (resolve_native_object(state, entity, interface) == nullptr) {
        return 0;
    }
    return static_cast<std::int32_t>(entity);
}

std::string coaster_entity_name(std::string const& coaster_name) {
    std::string path = "coaster/";
    path.append(escape_entity_name_component(coaster_name));
    return path;
}

std::int32_t find_coaster_entity(std::int32_t identifier, std::string const& name) {
    if (name.empty() && identifier == 0) {
        return 0;
    }
    auto* const play = Play::instance();
    if (play == nullptr) {
        return 0;
    }
    auto const& coasters = play->park->coasters;
    if (coasters.empty()) {
        return 0;
    }
    for (auto const& coaster : coasters) {
        if (identifier != 0 ? coaster->entity_id == identifier : coaster->name() == name) {
            return coaster->entity_id;
        }
    }
    return 0;
}

struct QualifiedName {
    std::string first;
    std::string second;
};

QualifiedName split_qualified_name(std::string const& text) {
    QualifiedName result;
    std::vector<std::string> components;
    split_entity_name_components(text.c_str(), components);
    if (components.size() == QUALIFIED_NAME_COMPONENT_COUNT) {
        result.first = components[0];
        result.second = components[1];
    }
    return result;
}

std::int32_t coaster_special_track_index_in_range(VMState* state, std::int32_t coaster_entity, std::int32_t index) {
    auto const* coaster = coaster_for_entity(state, static_cast<std::uint32_t>(coaster_entity));
    if (coaster == nullptr) {
        return NO_SPECIAL_TRACK_INDEX;
    }
    SimulationLock const lock;
    auto const count = static_cast<std::int32_t>(coaster->special_tracks.size());
    return index < count && index > -1 ? index : NO_SPECIAL_TRACK_INDEX;
}
}

void scene_object_intern_get_boolean_parameter(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const arguments = pop_parameter_arguments(state, method->native_object<SceneObject>());
    std::int32_t value = -1;
    if (auto const name = read_text(state, arguments.name_handle); !name.empty()) {
        visit_script_parameter(state, arguments.entity, name, accepts_type(ScriptParameterType::bool_value),
                               [&](ScriptParameter const& parameter, ScriptParameterValue const* stored) {
                                   if (stored == nullptr) {
                                       value = parameter.default_bool_value;
                                   } else {
                                       value = stored->bool_value;
                                   }
                               });
    }
    state->native_push_int(value);
    state->native_method = nullptr;
}

void scene_object_intern_get_coaster_parameter(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const arguments = pop_parameter_arguments(state, method->native_object<SceneObject>());
    std::int32_t coaster = 0;
    if (auto const name = read_text(state, arguments.name_handle); !name.empty()) {
        std::int32_t identifier = 0;
        std::string coaster_name;
        visit_script_parameter(state, arguments.entity, name, accepts_type(ScriptParameterType::coaster),
                               [&](ScriptParameter const&, ScriptParameterValue const* stored) {
                                   if (stored == nullptr) {
                                       return;
                                   }
                                   identifier = stored->identifiers[1];
                                   if (identifier == 0) {
                                       coaster_name = stored->string_value;
                                   }
                               });
        coaster = find_coaster_entity(identifier, coaster_name);
    }
    state->native_push_int(coaster);
    state->native_method = nullptr;
}

void scene_object_intern_get_double_parameter(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const arguments = pop_parameter_arguments(state, method->native_object<SceneObject>());
    auto value = engine::signaling_not_a_number();
    if (auto const name = read_text(state, arguments.name_handle); !name.empty()) {
        visit_script_parameter(state, arguments.entity, name, accepts_type(ScriptParameterType::double_value),
                               [&](ScriptParameter const& parameter, ScriptParameterValue const* stored) {
                                   value = stored == nullptr ? parameter.default_double : stored->double_value;
                               });
    }
    state->native_push_double(value);
    state->native_method = nullptr;
}

void scene_object_intern_get_integer_parameter(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const arguments = pop_parameter_arguments(state, method->native_object<SceneObject>());
    auto value = NO_INTEGER_PARAMETER;
    if (auto const name = read_text(state, arguments.name_handle); !name.empty()) {
        visit_script_parameter(state, arguments.entity, name, accepts_type(ScriptParameterType::int_value),
                               [&](ScriptParameter const& parameter, ScriptParameterValue const* stored) {
                                   value = stored == nullptr ? parameter.default_int : stored->integer_value;
                               });
    }
    state->native_push_long(value);
    state->native_method = nullptr;
}

void scene_object_intern_get_track_trigger_parameter(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const arguments = pop_parameter_arguments(state, method->native_object<SceneObject>());
    std::int32_t trigger = 0;
    if (auto const name = read_text(state, arguments.name_handle); !name.empty()) {
        std::string trigger_path;
        visit_script_parameter(state, arguments.entity, name, accepts_type(ScriptParameterType::trigger),
                               [&](ScriptParameter const&, ScriptParameterValue const* stored) {
                                   if (stored != nullptr) {
                                       trigger_path = stored->string_value;
                                   }
                               });
        if (!trigger_path.empty()) {
            auto const qualified = split_qualified_name(trigger_path);
            if (Play::instance() != nullptr && !qualified.first.empty() && !qualified.second.empty()) {
                auto path = coaster_entity_name(qualified.first);
                path.append("/trigger/");
                path.append(escape_entity_name_component(qualified.second));
                trigger = named_entity(state, path, track_trigger_interface());
            }
        }
    }
    state->native_push_int(trigger);
    state->native_method = nullptr;
}

void scene_object_intern_get_special_track_parameter_coaster(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const arguments = pop_parameter_arguments(state, method->native_object<SceneObject>());
    std::int32_t coaster = 0;
    if (auto const name = read_text(state, arguments.name_handle); !name.empty()) {
        std::int32_t identifier = 0;
        std::string special_track_path;
        visit_script_parameter(state, arguments.entity, name, accepts_type(ScriptParameterType::special_track),
                               [&](ScriptParameter const&, ScriptParameterValue const* stored) {
                                   if (stored == nullptr) {
                                       return;
                                   }
                                   identifier = stored->identifiers[1];
                                   if (identifier == 0) {
                                       special_track_path = stored->string_value;
                                   }
                               });
        coaster = identifier;
        if (identifier == 0 && !special_track_path.empty()) {
            auto const qualified = split_qualified_name(special_track_path);
            if (Play::instance() != nullptr && !qualified.first.empty()) {
                coaster = named_entity(state, coaster_entity_name(qualified.first), coaster_interface());
            }
        }
    }
    state->native_push_int(coaster);
    state->native_method = nullptr;
}

void scene_object_intern_get_special_track_parameter_special_track_index(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const& native = method->native_object<SceneObject>();
    auto const coaster_entity = state->native_pop_int();
    auto const arguments = pop_parameter_arguments(state, native);
    auto result = NO_SPECIAL_TRACK_INDEX;
    if (auto const name = read_text(state, arguments.name_handle); !name.empty()) {
        auto found = false;
        auto index = NO_SPECIAL_TRACK_INDEX;
        std::string special_track_path;
        visit_script_parameter(state, arguments.entity, name, accepts_type(ScriptParameterType::special_track),
                               [&](ScriptParameter const&, ScriptParameterValue const* stored) {
                                   if (stored == nullptr) {
                                       return;
                                   }
                                   found = true;
                                   index = stored->identifiers[2];
                                   if (index == NO_SPECIAL_TRACK_INDEX) {
                                       special_track_path = stored->string_value;
                                   }
                               });
        if (found && index != NO_SPECIAL_TRACK_INDEX) {
            result = coaster_special_track_index_in_range(state, coaster_entity, index);
        } else if (found) {
            engine::trim(special_track_path);
            if (!special_track_path.empty()) {
                auto const qualified = split_qualified_name(special_track_path);
                if (!qualified.second.empty()) {
                    if (auto const* coaster = coaster_for_entity(state, static_cast<std::uint32_t>(coaster_entity)); coaster != nullptr) {
                        SimulationLock const lock;
                        result = coaster->special_track_index_with_name(qualified.second);
                    }
                }
            }
        }
    }
    state->native_push_int(result);
    state->native_method = nullptr;
}

void scene_object_get_string_parameter(VMState* state, RuntimeMethod const* method) {
    state->enter_method_with_frame(method);
    auto const& native = method->native_object<SceneObject>();
    engine::nlvm::ProtectedReference result;
    auto const name_reference = state->native_get_reference_argument(1);
    auto const self = state->native_get_this_reference();
    auto const entity = state->native_get_int_field(self.handle, &native.entity);
    if (name_reference.handle != 0) {
        auto const name = read_text(state, name_reference.handle);
        if (!name.empty()) {
            auto found = false;
            std::string text;
            visit_script_parameter(state, entity, name, accepts_type(ScriptParameterType::string_value),
                                   [&](ScriptParameter const& parameter, ScriptParameterValue const* stored) {
                                       text = stored == nullptr ? parameter.default_text : stored->string_value;
                                       found = true;
                                   });
            if (found) {
                result = state->native_create_string_from_utf8(text);
            }
        }
    }
    state->native_return_reference(result);
}

void scene_object_intern_get_resource_path_for_parameter_id(VMState* state, RuntimeMethod const* method) {
    state->enter_method_with_frame(method);
    auto const& native = method->native_object<SceneObject>();
    engine::nlvm::ProtectedReference result;
    auto const identifier_reference = state->native_get_reference_argument(1);
    auto const self = state->native_get_this_reference();
    auto const entity = state->native_get_int_field(self.handle, &native.entity);
    if (identifier_reference.handle != 0) {
        auto const identifier = read_text(state, identifier_reference.handle);
        if (!identifier.empty()) {
            std::string path_text;
            visit_script_parameter(state, entity, identifier,
                                   [](ScriptParameterType type) { return type >= ScriptParameterType::resource_any && type <= ScriptParameterType::resource_video; },
                                   [&](ScriptParameter const& parameter, ScriptParameterValue const* stored) {
                                       path_text = stored == nullptr ? parameter.resource_path.text : stored->path_value.text;
                                   });
            engine::trim(path_text);
            if (!path_text.empty()) {
                engine::FilePath const path(path_text);
                if (engine::File::path_exists(path)) {
                    result = state->native_create_string_from_utf8(path_text);
                }
            }
        }
    }
    state->native_return_reference(result);
}

void scene_object_intern_get_block_parameter_coaster_and_section_id(VMState* state, RuntimeMethod const* method) {
    state->native_method = method;
    auto const arguments = pop_parameter_arguments(state, method->native_object<SceneObject>());
    std::int64_t result = 0;
    if (auto const name = read_text(state, arguments.name_handle); !name.empty()) {
        std::uint32_t coaster_entity = 0;
        std::uint32_t section = 0;
        std::string block_path;
        visit_script_parameter(state, arguments.entity, name, accepts_type(ScriptParameterType::block_section),
                               [&](ScriptParameter const&, ScriptParameterValue const* stored) {
                                   if (stored == nullptr) {
                                       return;
                                   }
                                   if (stored->identifiers[1] == 0 || stored->identifiers[0] == 0) {
                                       block_path = stored->string_value;
                                       return;
                                   }
                                   section = static_cast<std::uint32_t>(stored->identifiers[0]);
                                   coaster_entity = static_cast<std::uint32_t>(stored->identifiers[1]);
                               });
        if (coaster_entity != 0 && section != 0) {
            if (auto* const coaster = coaster_for_entity(state, coaster_entity); coaster != nullptr) {
                SimulationLock const lock;
                if (auto const* const block_system = coaster->block_system.get(); block_system != nullptr) {
                    auto const& nodes = block_system->nodes;
                    auto const size = nodes.size();
                    if (static_cast<std::int32_t>(size) >= 1) {
                        auto const total = static_cast<std::uint32_t>(size);
                        for (std::size_t position = 0; position != total; ++position) {
                            ASSERT(position != size);
                            auto const* const node_section = nodes[position]->section;
                            if (node_section == nullptr || node_section->station_id.value != static_cast<std::int32_t>(section)) {
                                continue;
                            }
                            result = static_cast<std::int64_t>((static_cast<std::uint64_t>(section) << 32) | coaster_entity);
                            break;
                        }
                    }
                }
            }
        } else if (!block_path.empty()) {
            auto const qualified = split_qualified_name(block_path);
            if (Play::instance() != nullptr && !qualified.first.empty()) {
                auto const coaster_entity_from_name = named_entity(state, coaster_entity_name(qualified.first), coaster_interface());
                if (coaster_entity_from_name != 0) {
                    if (auto* const coaster = coaster_for_entity(state, static_cast<std::uint32_t>(coaster_entity_from_name)); coaster != nullptr) {
                        SimulationLock const lock;
                        if (auto const* const block_system = coaster->block_system.get(); block_system != nullptr) {
                            auto const& nodes = block_system->nodes;
                            auto const size = nodes.size();
                            if (static_cast<std::int32_t>(size) >= 1) {
                                auto const total = static_cast<std::uint32_t>(size);
                                for (std::size_t position = 0; position != total; ++position) {
                                    ASSERT_VECTOR_INDEX(position, size);
                                    auto const* const node_section = nodes[position]->section;
                                    if (node_section == nullptr || node_section->section_settings()->name() != qualified.second) {
                                        continue;
                                    }
                                    auto const found_section = static_cast<std::uint32_t>(node_section->station_id.value);
                                    result = static_cast<std::int64_t>((static_cast<std::uint64_t>(found_section) << 32) |
                                                                       static_cast<std::uint32_t>(coaster_entity_from_name));
                                    break;
                                }
                            }
                        }
                    }
                }
            }
        }
    }
    state->native_push_long(result);
    state->native_method = nullptr;
}

void scene_object_intern_get_block_parameter_block_name(VMState* state, RuntimeMethod const* method) {
    state->enter_method_with_frame(method);
    auto const& native = method->native_object<SceneObject>();
    engine::nlvm::ProtectedReference result;
    auto const name_reference = state->native_get_reference_argument(1);
    auto const self = state->native_get_this_reference();
    auto const entity = state->native_get_int_field(self.handle, &native.entity);
    if (name_reference.handle != 0) {
        auto const name = read_text(state, name_reference.handle);
        if (!name.empty()) {
            auto found = false;
            std::string block_path;
            visit_script_parameter(state, entity, name, accepts_type(ScriptParameterType::block_section),
                                   [&](ScriptParameter const&, ScriptParameterValue const* stored) {
                                       found = true;
                                       if (stored != nullptr) {
                                           block_path = stored->string_value;
                                       }
                                   });
            if (found) {
                engine::trim(block_path);
                if (!block_path.empty()) {
                    auto const qualified = split_qualified_name(block_path);
                    if (!qualified.second.empty()) {
                        result = state->native_create_string_from_utf8(qualified.second);
                    }
                }
            }
        }
    }
    state->native_return_reference(result);
}
}
