#include "nolimits/final_render_model_materials.hpp"

#include "engine/color.hpp"
#include "engine/fast_atof.hpp"
#include "engine/file_path.hpp"
#include "engine/hsb_color.hpp"
#include "engine/job_state.hpp"
#include "engine/model.hpp"
#include "engine/shader_program.hpp"
#include "engine/standard_mesh.hpp"
#include "engine/string_tools.hpp"
#include "nolimits/coaster_style_settings.hpp"
#include "nolimits/final_render_element.hpp"
#include "nolimits/final_render_model_flags.hpp"
#include "nolimits/final_render_resources.hpp"
#include "nolimits/material_cache.hpp"
#include "nolimits/material_texture_path.hpp"
#include "nolimits/track_lod_materials.hpp"
#include "nolimits/wheel_material_cache.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <new>
#include <string>
#include <string_view>
#include <utility>

namespace nolimits {
namespace {
constexpr std::uint32_t box_mapping_material_flag = 0x80000;
constexpr std::uint32_t chrome_cleared_flags = 0xfffcffff;
constexpr std::uint32_t chrome_flags = 0x10000;
constexpr std::uint32_t chrome_light_dependent_flags = 0x10100;
constexpr std::uint32_t unlit_flag = 0x100;
constexpr std::uint32_t inside_flag = 0x200;
constexpr std::uint32_t occluder_flags = 0x300;
constexpr std::uint32_t inverse_occluder_flags = 0x4200;
constexpr std::uint32_t shrunk_flag = 0x40000;
constexpr std::uint32_t LIGHT_DEPENDENT_FLAG_SHIFT = 13;
constexpr std::uint32_t file_options = 0x1e;
constexpr std::uint32_t texture_set_options = 0x1f;
constexpr std::uint32_t physically_based_extended_options = 0x40;
constexpr std::uint32_t TEXTURE_SET_LIMIT = 0x62;
constexpr std::uint16_t texture_set_flag = 0x10;
constexpr std::uint16_t light_dependent_option = 0x1;
constexpr std::uint16_t new_specular_option = 0x2;
constexpr std::uint16_t tie_texture_flag = 0x20;
constexpr std::uint16_t tie_file_flags = 0x28;
constexpr std::int32_t DIGIT_SUM_LIMIT = 0x210;
constexpr std::int32_t CAR_TEXTURE_NAME_CAPACITY = 100;
constexpr float MAXIMUM_CHANNEL = 255.0F;
constexpr engine::Vector4<float> CHROME_SURFACE_PARAMETERS = {.x = 1.0F, .y = 0.3F, .z = 0.0F, .w = 0.0F};

struct Request {
    engine::JobState* context;
    PathTable* style;
    engine::Model* model;
    CoasterStyleSettings const* settings;
    FinalRenderModelFlags const* flags;
    std::shared_ptr<engine::Texture> const* fallback_texture;
    engine::Material* material;
    bool light_dependent;
    bool ties_without_color_map;
    bool ties_as_flat_color;
    std::uint16_t material_flags;
};

struct PartMaterial {
    char const* prefix;
    std::uint32_t CoasterStyleSettings::* color;
    std::uint8_t option;
    bool FinalRenderModelFlags::* required;
};

struct TrackTypePartMaterial {
    char const* prefix;
    std::uint32_t CoasterStyleSettings::* color;
};

struct TextureSetPart {
    char const* prefix;
    std::uint32_t CoasterStyleSettings::* color;
    std::uint8_t option;
    bool FinalRenderModelFlags::* required;
};

constexpr std::array TRACK_TYPE_PARTS = {
    TrackTypePartMaterial{"TIE", &CoasterStyleSettings::tie_color},
    TrackTypePartMaterial{"MAIN", &CoasterStyleSettings::main_color},
    TrackTypePartMaterial{"RAIL", &CoasterStyleSettings::rail_color},
    TrackTypePartMaterial{"SUPPORT", &CoasterStyleSettings::support_color},
};

constexpr std::array COLORED_PARTS = {
    PartMaterial{"CAR", &CoasterStyleSettings::car_color, 7, nullptr},
    PartMaterial{"CHASSIS", &CoasterStyleSettings::chassis_color, 0, &FinalRenderModelFlags::chassis_materials},
    PartMaterial{"ACCENT", &CoasterStyleSettings::accent_color, 7, &FinalRenderModelFlags::accent_materials},
    PartMaterial{"AKZENT", &CoasterStyleSettings::second_accent_color, 7, &FinalRenderModelFlags::second_accent_materials},
    PartMaterial{"NYLON", &CoasterStyleSettings::nylon_color, 9, &FinalRenderModelFlags::nylon_materials},
    PartMaterial{"GUIDE", &CoasterStyleSettings::second_wheel_color, 9, &FinalRenderModelFlags::second_wheel_materials},
    PartMaterial{"FLOOR", &CoasterStyleSettings::floor_color, 9, &FinalRenderModelFlags::floor_materials},
    PartMaterial{"SEAT", &CoasterStyleSettings::seat_color, 9, nullptr},
    PartMaterial{"HARNESS", &CoasterStyleSettings::harness_color, 9, nullptr},
    PartMaterial{"GEAR", &CoasterStyleSettings::gear_color, 0, nullptr},
    PartMaterial{"TUNNEL", &CoasterStyleSettings::tunnel_color, 0, nullptr},
    PartMaterial{"HANDRAILS", &CoasterStyleSettings::handrails_color, 0, nullptr},
    PartMaterial{"CATWALK", &CoasterStyleSettings::catwalk_color, 0, nullptr},
};

constexpr std::array BLEND_PARTS_BEFORE_DIFFUSE = {
    PartMaterial{"BLENDTIE", &CoasterStyleSettings::tie_color, 0, nullptr},
    PartMaterial{"BLENDSUPPORT", &CoasterStyleSettings::support_color, 0, nullptr},
    PartMaterial{"BLENDRAIL", &CoasterStyleSettings::rail_color, 0, nullptr},
    PartMaterial{"BLENDMAIN", &CoasterStyleSettings::main_color, 0, nullptr},
    PartMaterial{"BLENDHARNESS", &CoasterStyleSettings::harness_color, 9, nullptr},
    PartMaterial{"BLENDGEAR", &CoasterStyleSettings::gear_color, 0, nullptr},
    PartMaterial{"BLENDSEAT", &CoasterStyleSettings::seat_color, 9, nullptr},
    PartMaterial{"BLENDCAR", &CoasterStyleSettings::car_color, 7, nullptr},
    PartMaterial{"BLENDCHASSIS", &CoasterStyleSettings::chassis_color, 0, &FinalRenderModelFlags::chassis_materials},
    PartMaterial{"BLENDACCENT", &CoasterStyleSettings::accent_color, 7, &FinalRenderModelFlags::accent_materials},
    PartMaterial{"BLENDAKZENT", &CoasterStyleSettings::second_accent_color, 7, &FinalRenderModelFlags::second_accent_materials},
    PartMaterial{"BLENDNYLON", &CoasterStyleSettings::nylon_color, 9, &FinalRenderModelFlags::nylon_materials},
    PartMaterial{"BLENDGUIDE", &CoasterStyleSettings::second_wheel_color, 9, &FinalRenderModelFlags::second_wheel_materials},
    PartMaterial{"BLENDFLOOR", &CoasterStyleSettings::floor_color, 9, &FinalRenderModelFlags::floor_materials},
};

constexpr std::array BLEND_PARTS_AFTER_DIFFUSE = {
    PartMaterial{"BLENDHANDRAILS", &CoasterStyleSettings::handrails_color, 0, nullptr},
    PartMaterial{"BLENDCATWALK", &CoasterStyleSettings::catwalk_color, 0, nullptr},
};

constexpr std::array TEXTURE_PARTS = {
    PartMaterial{"TEXTIE", &CoasterStyleSettings::tie_color, 0, nullptr},
    PartMaterial{"TEXMAIN", &CoasterStyleSettings::main_color, 0, nullptr},
    PartMaterial{"TEXRAIL", &CoasterStyleSettings::rail_color, 0, nullptr},
    PartMaterial{"TEXSUPPORT", &CoasterStyleSettings::support_color, 0, nullptr},
    PartMaterial{"TEXCAR", &CoasterStyleSettings::car_color, 7, nullptr},
    PartMaterial{"TEXCHASSIS", &CoasterStyleSettings::chassis_color, 0, &FinalRenderModelFlags::chassis_materials},
    PartMaterial{"TEXACCENT", &CoasterStyleSettings::accent_color, 7, &FinalRenderModelFlags::accent_materials},
    PartMaterial{"TEXAKZENT", &CoasterStyleSettings::second_accent_color, 7, &FinalRenderModelFlags::second_accent_materials},
    PartMaterial{"TEXNYLON", &CoasterStyleSettings::nylon_color, 9, &FinalRenderModelFlags::nylon_materials},
    PartMaterial{"TEXGUIDE", &CoasterStyleSettings::second_wheel_color, 9, &FinalRenderModelFlags::second_wheel_materials},
    PartMaterial{"TEXFLOOR", &CoasterStyleSettings::floor_color, 9, &FinalRenderModelFlags::floor_materials},
    PartMaterial{"TEXHARNESS", &CoasterStyleSettings::harness_color, 9, nullptr},
    PartMaterial{"TEXSEAT", &CoasterStyleSettings::seat_color, 9, nullptr},
    PartMaterial{"TEXGEAR", &CoasterStyleSettings::gear_color, 0, nullptr},
    PartMaterial{"TEXTUNNEL", &CoasterStyleSettings::tunnel_color, 0, nullptr},
    PartMaterial{"TEXHANDRAILS", &CoasterStyleSettings::handrails_color, 0, nullptr},
    PartMaterial{"TEXCATWALK", &CoasterStyleSettings::catwalk_color, 0, nullptr},
};

constexpr std::array NUMBERED_TEXTURE_FILTER = {
    "MAIN", "RAIL", "TIE", "SUPPORT", "CAR", "CHASSIS", "GEAR", "HARNESS", "SEAT", "ACCENT", "NYLON",
};

constexpr std::array NUMBERED_TEXTURE_PARTS = {
    TextureSetPart{"MAIN", &CoasterStyleSettings::main_color, 0, nullptr},
    TextureSetPart{"RAIL", &CoasterStyleSettings::rail_color, 0, nullptr},
    TextureSetPart{"TIE", &CoasterStyleSettings::tie_color, 0, nullptr},
    TextureSetPart{"SUPPORT", &CoasterStyleSettings::support_color, 0, nullptr},
    TextureSetPart{"CAR", &CoasterStyleSettings::car_color, 7, nullptr},
    TextureSetPart{"CHASSIS", &CoasterStyleSettings::chassis_color, 0, &FinalRenderModelFlags::chassis_materials},
    TextureSetPart{"GEAR", &CoasterStyleSettings::gear_color, 0, nullptr},
    TextureSetPart{"HARNESS", &CoasterStyleSettings::harness_color, 9, nullptr},
    TextureSetPart{"SEAT", &CoasterStyleSettings::seat_color, 9, nullptr},
    TextureSetPart{"ACCENT", &CoasterStyleSettings::accent_color, 7, &FinalRenderModelFlags::accent_materials},
    TextureSetPart{"AKZENT", &CoasterStyleSettings::second_accent_color, 7, &FinalRenderModelFlags::second_accent_materials},
    TextureSetPart{"NYLON", &CoasterStyleSettings::nylon_color, 9, &FinalRenderModelFlags::nylon_materials},
    TextureSetPart{"GUIDE", &CoasterStyleSettings::second_wheel_color, 9, &FinalRenderModelFlags::second_wheel_materials},
    TextureSetPart{"FLOOR", &CoasterStyleSettings::floor_color, 9, &FinalRenderModelFlags::floor_materials},
};

engine::Material* as_material(engine::IntrusivePointer<engine::RefObject> const& reference) {
    return static_cast<engine::Material*>(reference.get());
}

engine::IntrusivePointer<engine::RefObject> as_object_reference(engine::IntrusivePointer<engine::Material>&& reference) {
    return engine::IntrusivePointer<engine::RefObject>{static_cast<engine::RefObject*>(reference.release_ownership())};
}

void mark_shader_unlit(engine::Material* material) {
    auto* const program = material->shader_program.get();
    if (program != nullptr) {
        program->options |= engine::ShaderProgramOption::mask_sun_with_vertex_alpha;
    }
}

engine::IntrusivePointer<engine::RefObject> colored(Request const& request, std::uint8_t wear_index, std::uint32_t color, std::uint16_t flags) {
    return cached_colored_material(request.style, request.context, wear_index, color, &flags);
}

engine::IntrusivePointer<engine::RefObject> from_file(Request const& request, MaterialTexturePath const& texture, std::uint16_t flags) {
    return cached_file_material(request.style, request.context, *request.fallback_texture, &texture, &flags);
}

engine::IntrusivePointer<engine::RefObject> tie_material(Request const& request, MaterialTexturePath const& texture) {
    if (!request.ties_without_color_map) {
        return from_file(request, texture, request.material_flags | tie_file_flags);
    }
    if (!request.ties_as_flat_color) {
        return from_file(request, texture, request.material_flags | tie_texture_flag);
    }
    return colored(request, texture.wear_index, texture.adjusted_color, request.material_flags | tie_texture_flag);
}

engine::IntrusivePointer<engine::RefObject> model_file(Request const& request, engine::FilePath const* texture, std::uint8_t option, std::uint32_t color) {
    std::uint16_t const flags = request.material_flags;
    if (texture->text.empty()) {
        std::uint16_t const colored_flags = flags;
        return as_object_reference(flagged_colored_material(request.context, option, color, &colored_flags));
    }
    MaterialTexturePath file;
    file.path.assign(*texture);
    file.surface_type = option;
    file.color = color;
    request.model->source_path.resolve_relative(file.path, file.path);
    std::uint32_t const options = file_options;
    std::uint16_t const file_flags = flags;
    return file.loaded_file_material(request.context, {}, options, file_flags);
}

engine::IntrusivePointer<engine::RefObject> style_texture(Request const& request, std::uint8_t option, std::uint32_t index, std::uint32_t color) {
    engine::IntrusivePointer<engine::RefObject> output;
    std::uint16_t flags = request.material_flags;
    style_texture_material(&output, request.context, option, index, request.settings, color, &flags);
    return output;
}

engine::IntrusivePointer<engine::RefObject> automatic_material(Request const& request, std::string const& name, bool overridden) {
    auto const& settings = *request.settings;
    auto const* const text = name.c_str();
    auto const* const body = text + 4;
    auto const wear_type = settings.wear_type;
    engine::PackedColor color;
    auto tinted = true;
    auto const* suffix = text + name.size();
    auto const starts_with_part = [&](std::string_view part) {
        if (!engine::starts_with(body, part.data())) {
            return false;
        }
        suffix = body + part.size();
        return true;
    };
    if (starts_with_part("MAIN")) {
        color.channels = settings.main_color;
    } else if (starts_with_part("SUPPORT")) {
        color.channels = settings.support_color;
    } else if (starts_with_part("TIE")) {
        tinted = false;
        color.channels = settings.tie_color;
    } else if (starts_with_part("HANDRAILS")) {
        color.channels = settings.handrails_color;
    } else if (starts_with_part("RAIL")) {
        color.channels = settings.rail_color;
    } else {
        color.channels = overridden ? settings.internal_color : request.material->color;
    }
    color.set_alpha(0xff);
    if (engine::starts_with(suffix, "RAILROADPLANK")) {
        MaterialTexturePath texture;
        engine::FilePath path("base:data/experimental/railroad/tie");
        texture.path.assign_moved(path);
        texture.texture_group |= 1;
        texture.surface_type = 5;
        texture.wear_index = 6;
        texture.color = color.channels;
        texture.adjusted_color = color.channels;
        return tie_material(request, texture);
    }
    if (engine::starts_with(suffix, "WOODEN") || engine::starts_with(suffix, "MINETRAIN")) {
        if (engine::starts_with(suffix, "MINETRAIN")) {
            color.channels = 0xff283c46;
        }
        auto const texture = wooden_tie_texture_path(wear_type, color.channels);
        return tie_material(request, texture);
    }
    auto const defers_to_name = !settings.no_paint || tinted;
    auto const unpainted = (!defers_to_name && settings.no_paint_metal) || engine::starts_with(body, "NOPAINTMETAL");
    auto const texture = unpainted ? unpainted_tie_texture_path(wear_type) : steel_tie_texture_path(wear_type, color.channels);
    return tie_material(request, texture);
}

engine::IntrusivePointer<engine::RefObject> cached_wheel(Request const& request, bool static_wheel) {
    auto const light_dependent = request.light_dependent;
    auto* const cache = wheel_material_cache.get();
    engine::IntrusivePointer<engine::RefObject> WheelMaterialCache::* slot;
    if (static_wheel) {
        slot = light_dependent ? &WheelMaterialCache::static_wheel_light_dependent : &WheelMaterialCache::static_wheel;
    } else {
        slot = light_dependent ? &WheelMaterialCache::wheel_light_dependent : &WheelMaterialCache::wheel;
    }
    auto const guarded = !static_wheel || light_dependent;
    if ((!guarded || cache != nullptr) && cache->*slot == nullptr) {
        std::uint16_t const flags = request.material_flags;
        auto created = engine::Material::create();
        auto* const material = created.get();
        material->color = 0xffffffff;
        material->set_specular(0xff000000, 1);
        material->set_name_text(static_wheel ? "STATICWHEEL" : "WHEEL");
        auto program = engine::make_shader_program();
        program->options |= engine::ShaderProgramOption::linear_shading;
        program->set_color_from_standard_lighting();
        auto* const unit = program->tex_unit(0);
        unit->set_tc_gen_base();
        unit->set_entity(static_wheel ? 1 : 0);
        unit->wrap_mode = engine::WrapMode::clamp;
        program->shader_core.assign("result = mul(tex0, color);");
        material->set_shader_program(program);
        if ((flags & light_dependent_option) != 0) {
            material->flags |= unlit_flag;
            mark_shader_unlit(material);
        }
        (cache->*slot).reset(created.release_ownership());
    }
    return cache->*slot;
}

engine::IntrusivePointer<engine::RefObject> numbered_texture_material(Request const& request, std::string const& name) {
    auto const* const text = name.c_str();
    auto const& flags = *request.flags;
    if (!flags.train_model) {
        return {};
    }
    if (!engine::starts_with(text, "TEX")) {
        return {};
    }
    if (name.size() < 6) {
        return {};
    }
    if (!engine::is_digit(static_cast<std::uint8_t>(text[3])) || !engine::is_digit(static_cast<std::uint8_t>(text[4]))) {
        return {};
    }
    auto const* const suffix = text + 5;
    auto known = false;
    for (auto const* prefix : NUMBERED_TEXTURE_FILTER) {
        known = known || engine::starts_with(suffix, prefix);
    }
    if (!known) {
        return {};
    }
    auto const digit_sum = static_cast<std::int32_t>(text[3]) * 10 + static_cast<std::int32_t>(text[4]);
    auto const base = digit_sum <= DIGIT_SUM_LIMIT ? -0x210 : -0x211;
    auto const index = static_cast<std::uint32_t>(base + digit_sum);
    for (auto const& part : NUMBERED_TEXTURE_PARTS) {
        if (part.required != nullptr && flags.*part.required == 0) {
            continue;
        }
        if (engine::starts_with(suffix, part.prefix)) {
            return style_texture(request, part.option, index, request.settings->*part.color);
        }
    }
    return {};
}

engine::IntrusivePointer<engine::RefObject> select_replacement(Request const& request, std::string const& name, bool overridden) {
    auto const& settings = *request.settings;
    auto const& flags = *request.flags;
    auto const* const text = name.c_str();
    auto const light_dependent = request.light_dependent;
    auto const wear_type = settings.wear_type;
    if (static_cast<std::uint32_t>(static_cast<std::uint8_t>(text[0])) - 'A' > 25) {
        return {};
    }
    if (engine::starts_with(text, "INSIDE")) {
        auto replacement = as_object_reference(request.material->clone());
        auto* const created = as_material(replacement);
        created->flags |= unlit_flag;
        if (light_dependent) {
            mark_shader_unlit(created);
        }
        return replacement;
    }
    if (engine::starts_with(text, "OCCLUDER")) {
        auto replacement = as_object_reference(request.material->clone());
        auto* const created = as_material(replacement);
        auto const original_flags = created->flags;
        created->flags = original_flags | inside_flag;
        if (light_dependent) {
            created->flags = original_flags | occluder_flags;
            mark_shader_unlit(created);
        }
        return replacement;
    }
    if (engine::starts_with(text, "INVOCCLUDER")) {
        auto replacement = as_object_reference(request.material->clone());
        auto* const created = as_material(replacement);
        created->flags |= inverse_occluder_flags;
        return replacement;
    }
    if (engine::starts_with(text, "CHROME")) {
        auto* const created = new engine::Material();
        engine::IntrusivePointer<engine::RefObject> replacement{created};
        auto const cleared_flags = created->flags & chrome_cleared_flags;
        created->color = 0xffffffff;
        created->flags = cleared_flags | chrome_flags;
        created->surface_parameters = CHROME_SURFACE_PARAMETERS;
        if (light_dependent) {
            created->flags = cleared_flags | chrome_light_dependent_flags;
            mark_shader_unlit(created);
        }
        return replacement;
    }
    if (is_automatic_material_name(name)) {
        return automatic_material(request, name, overridden);
    }
    for (auto const& part : TRACK_TYPE_PARTS) {
        if (engine::starts_with(text, part.prefix)) {
            std::uint8_t wear_index = 3;
            switch (wear_type) {
            case WearType::light:
                wear_index = 2;
                break;
            case WearType::heavy:
                wear_index = 4;
                break;
            default:
                break;
            }
            return colored(request, wear_index, settings.*part.color, request.material_flags);
        }
    }
    for (auto const& part : COLORED_PARTS) {
        if (part.required != nullptr && flags.*part.required == 0) {
            continue;
        }
        if (engine::starts_with(text, part.prefix)) {
            return colored(request, part.option, settings.*part.color, request.material_flags);
        }
    }
    if (engine::starts_with(text, "LIGHTOFF") && settings.light_color != 0xff000000) {
        engine::PackedColor dimmed{.channels = settings.light_color};
        engine::HsbColor hsb;
        dimmed.hsb(&hsb);
        hsb.brightness = std::fmax(hsb.brightness * 0.6f, 0.02f);
        dimmed.set_hsb(hsb.hue, hsb.saturation, hsb.brightness);
        auto result = engine::Material::create();
        auto program = engine::make_shader_program();
        program->options |= engine::ShaderProgramOption::reflection | engine::ShaderProgramOption::linear_shading |
                            engine::ShaderProgramOption::pbr_metallic_workflow;
        program->extended_options |= physically_based_extended_options;
        program->set_color_from_standard_lighting();
        program->metallic = 0.0f;
        program->roughness = 0.2f;
        std::int32_t color_unit = -1;
        std::int32_t texture_unit = -1;
        program->add_tex_unit(&color_unit)->set_color_map(static_cast<std::int32_t>(dimmed.channels));
        auto const& texture = request.material->texture;
        if (!texture.text.empty()) {
            auto* const unit = program->add_tex_unit(&texture_unit);
            engine::FilePath resolved;
            request.model->source_path.resolve_relative(texture, resolved);
            unit->set_map(resolved);
            unit->set_tc_gen_base();
        }
        if (texture_unit != -1) {
            program->shader_core.append("result.xyz = mul(tex0, tex1); result.w = 1;");
            program->shader_core.append("tmp0.x = sub(1, tex1.x);");
            program->shader_core.append("roughness = mul(0.5, tmp0.x);");
        } else {
            program->shader_core.append("result.xyz = tex0; result.w = 1;");
        }
        result->set_shader_program(program);
        return as_object_reference(std::move(result));
    }
    if (engine::starts_with(text, "LIGHTON") && settings.light_color != 0xff000000) {
        auto result = engine::Material::create();
        auto program = engine::make_shader_program();
        auto const red = static_cast<float>(settings.light_color & 0xff);
        auto const green = static_cast<float>((settings.light_color >> 8) & 0xff);
        auto const blue = static_cast<float>((settings.light_color >> 16) & 0xff);
        program->set_constant_color(red / MAXIMUM_CHANNEL, green / MAXIMUM_CHANNEL, blue / MAXIMUM_CHANNEL);
        result->set_shader_program(program);
        return as_object_reference(std::move(result));
    }
    for (auto const& part : BLEND_PARTS_BEFORE_DIFFUSE) {
        if (part.required != nullptr && flags.*part.required == 0) {
            continue;
        }
        if (engine::starts_with(text, part.prefix)) {
            return model_file(request, &request.material->texture, part.option, settings.*part.color);
        }
    }
    if (flags.diffuse_color_blend_materials && engine::starts_with(text, "BLENDDIFFCOL")) {
        engine::PackedColor color;
        color.channels = request.material->color;
        color.set_alpha(0xff);
        return model_file(request, &request.material->texture, 0, color.channels);
    }
    if (engine::starts_with(text, "BLENDTUNNEL")) {
        auto replacement = model_file(request, &request.material->texture, 0, settings.tunnel_color);
        if (engine::starts_with(text, "BLENDTUNNELINSIDE")) {
            mark_material_unlit(as_material(replacement));
        }
        return replacement;
    }
    for (auto const& part : BLEND_PARTS_AFTER_DIFFUSE) {
        if (engine::starts_with(text, part.prefix)) {
            return model_file(request, &request.material->texture, part.option, settings.*part.color);
        }
    }
    for (auto const& part : TEXTURE_PARTS) {
        if (part.required != nullptr && flags.*part.required == 0) {
            continue;
        }
        if (engine::starts_with(text, part.prefix)) {
            if (flags.train_model) {
                return style_texture(request, part.option, 0, settings.*part.color);
            }
            return model_file(request, &request.material->texture, part.option, settings.*part.color);
        }
    }
    if (engine::starts_with(text, "TEXSET")) {
        std::uint16_t const texture_set_flags = request.material_flags;
        if (request.material->texture.text.empty()) {
            std::uint16_t const colored_flags = texture_set_flags;
            return as_object_reference(flagged_colored_material(request.context, 0, 0xff808080, &colored_flags));
        }
        MaterialTexturePath file;
        file.path.assign(request.material->texture);
        file.surface_type = 0;
        file.color = 0xffffffff;
        request.model->source_path.resolve_relative(file.path, file.path);
        std::uint32_t const options = texture_set_options;
        std::uint16_t const file_flags = texture_set_flags;
        return file.loaded_file_material(request.context, {}, options, file_flags);
    }
    auto const wheel = engine::starts_with(text, "WHEEL");
    if (wheel && flags.train_model) {
        return cached_wheel(request, false);
    }
    if (engine::starts_with(text, "STATICWHEEL")) {
        return cached_wheel(request, true);
    }
    return numbered_texture_material(request, name);
}
}

engine::FilePath car_texture_file_name(std::int32_t number) {
    std::array<char, CAR_TEXTURE_NAME_CAPACITY> buffer;
    std::snprintf(buffer.data(), buffer.size(), "cartexture_%02d.png", number);
    engine::FilePath path(std::string(buffer.data()));
    return path;
}

void mark_material_unlit(engine::Material* material) {
    material->flags |= unlit_flag;
    mark_shader_unlit(material);
}

bool is_automatic_material_name(std::string const& name) {
    if (name.size() <= 6) {
        return false;
    }
    auto const* const body = name.c_str();
    if (!engine::starts_with(body, "AUTO")) {
        return false;
    }
    auto const* const part = body + 4;
    if (engine::starts_with(part, "TIE") || engine::starts_with(part, "MAIN") || engine::starts_with(part, "RAIL") ||
        engine::starts_with(part, "SUPPORT") || engine::starts_with(part, "METAL") || engine::starts_with(part, "HANDRAILS")) {
        return true;
    }
    return engine::starts_with(part, "NOPAINTMETAL");
}

void apply_box_texture_mapping(engine::Model* model, TextureMappingOptions const& options) {
    auto maps_automatically = false;
    for (auto const& entry : model->materials) {
        auto const* const material = static_cast<engine::Material const*>(entry.get());
        if ((material->flags & box_mapping_material_flag) != 0 || is_automatic_material_name(material->name)) {
            maps_automatically = true;
            break;
        }
    }
    if (!maps_automatically) {
        return;
    }
    auto const mesh_count = static_cast<std::int32_t>(model->mesh_count());
    for (std::int32_t index = 0; index < mesh_count; ++index) {
        auto const mesh = model->mesh_reference(index);
        if (auto* const editable_mesh = mesh->as_editable_mesh()) {
            apply_box_texture_mapping(editable_mesh, options);
        }
    }
}

void style_texture_material(engine::IntrusivePointer<engine::RefObject>* output, engine::JobState* context, std::uint8_t option, std::uint32_t index,
                            CoasterStyleSettings const* settings, std::uint32_t color, std::uint16_t* flags) {
    auto const key = index > TEXTURE_SET_LIMIT ? 0U : index;
    engine::FilePath resolved;
    auto found = false;
    for (auto const& entry : settings->entries) {
        if (static_cast<std::uint32_t>(entry.index) != key) {
            continue;
        }
        resolved.assign(entry.path);
        found = !resolved.text.empty();
        break;
    }
    if (!found) {
        auto number = car_texture_file_name(static_cast<std::int32_t>(key + 1));
        resolved.assign_moved(number);
        if (resolved.text.c_str()[0] != '/' && resolved.protocol_separator() == -1) {
            engine::FilePath relative(std::move(resolved));
            resolved.assign(settings->path);
            resolved.append_path(relative);
        }
    }
    auto& content = context->content();
    auto const saved_flag = content.errors_as_warnings;
    content.errors_as_warnings = found || saved_flag;
    *flags |= texture_set_flag;
    MaterialTexturePath file;
    file.path.assign_moved(resolved);
    file.surface_type = option;
    file.color = color;
    std::uint32_t const options = file_options;
    std::uint16_t const file_flags = *flags;
    try {
        auto result = file.loaded_file_material(context, {}, options, file_flags);
        *output = std::move(result);
    } catch (...) {
        content.errors_as_warnings = saved_flag;
        throw;
    }
    content.errors_as_warnings = saved_flag;
}

void create_final_render_objects_from_model(engine::JobState* job_state, PathTable* render_style, engine::Model* model,
                                            CoasterStyleSettings* style_settings, FinalRenderModelFlags* flags,
                                            std::shared_ptr<engine::Texture> fallback_texture) {
    std::string local_name;
    auto const& settings = *style_settings;
    auto const count = static_cast<std::int32_t>(model->material_count());
    if (count < 1) {
        return;
    }
    Request request = {
        .context = job_state,
        .style = render_style,
        .model = model,
        .settings = style_settings,
        .flags = flags,
        .fallback_texture = &fallback_texture,
        .material = nullptr,
        .light_dependent = false,
        .ties_without_color_map = (flags->ties_without_color_map | flags->train_model) != 0,
        .ties_as_flat_color = (flags->ties_as_flat_color | flags->train_model) != 0,
        .material_flags = 0,
    };
    for (auto index = count - 1; index >= 0; --index) {
        auto held = model->material_reference(index);
        auto* const material = as_material(held);
        request.material = material;
        request.light_dependent = flags->sky_light_varies || ((material->flags >> LIGHT_DEPENDENT_FLAG_SHIFT) & 1) != 0;
        request.material_flags = static_cast<std::uint16_t>((flags->new_specular ? new_specular_option : 0) |
                                                             (request.light_dependent ? light_dependent_option : 0));
        std::string const* name = &material->name;
        auto overridden = false;
        if (material->name == "INTERNAL0" && !settings.text.empty()) {
            local_name = settings.text;
            name = &local_name;
            overridden = true;
        }
        auto replacement = select_replacement(request, *name, overridden);
        if (replacement.get() == nullptr && request.light_dependent) {
            replacement = as_object_reference(material->clone());
            mark_material_unlit(as_material(replacement));
        }
        if (replacement.get() != nullptr) {
            auto* const created = as_material(replacement);
            if ((created->flags & shrunk_flag) == 0) {
                created->shrink_to_fit();
            }
            model->replace_material(held.get(), replacement.get(), flags->insert_missing_materials);
            replacement.reset();
            if (replacement.get() != nullptr) {
                replacement.reset();
            }
        }
    }
}
}
