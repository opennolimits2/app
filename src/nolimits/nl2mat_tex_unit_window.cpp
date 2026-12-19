#include "nolimits/nl2mat_tex_unit_window.hpp"

#include "engine/file_path.hpp"
#include "engine/gui/combo_box_view.hpp"
#include "engine/gui/gui_object.hpp"
#include "engine/gui/gui_window.hpp"
#include "nolimits/main.hpp"
#include "nolimits/multi_browser.hpp"
#include "nolimits/nl2mat_deform_vertices_window.hpp"
#include "nolimits/nl2_mat_tc_mod_window.hpp"
#include "nolimits/nl2mat_wave_window.hpp"
#include "nolimits/help_browser.hpp"
#include "nolimits/texture_browser.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <initializer_list>
#include <vector>

namespace nolimits {
namespace {
constexpr std::size_t VIDEO_STREAM_TEXT_SIZE = 0x100;

constexpr std::size_t TC_MOD_NAME_SIZE = 0x1e;

constexpr std::int32_t TC_MOD_STAGE_LIMIT = 4;

constexpr std::int32_t animation_path_minimum = 1;

constexpr std::int32_t animation_path_maximum = 0;

constexpr std::int32_t CUBE_PATH_MINIMUM = 1;

constexpr std::int32_t CUBE_PATH_MAXIMUM = 6;

constexpr std::int32_t ENTITY_KEY_MINIMUM = 0;

constexpr std::int32_t ENTITY_KEY_MAXIMUM = 15;

constexpr std::uint32_t option_no_mipmap_bit = 1;

constexpr std::uint32_t option_no_compress_bit = 2;

constexpr std::uint32_t option_no_pic_mip_bit = 0;

constexpr std::uint32_t option_nearest_bit = 3;

constexpr std::uint32_t option_pom_tc_bit = 8;
}

void NL2MATTexUnitWindow::exchange_texture_option(engine::gui::DataExchange* exchange, char const* name, std::uint16_t* flags, std::uint32_t bit) {
    bool value = ((*flags >> bit) & 1) != 0;
    auto const original = value;
    exchange->check_box(name, &value);
    if (value != original) {
        *flags = static_cast<std::uint16_t>((*flags & ~(1u << bit)) | (static_cast<std::uint32_t>(value) << bit));
    }
}

void NL2MATTexUnitWindow::clear_numeric_for_all(std::initializer_list<char const*> names) {
    for (auto const* name : names) {
        set_view_numeric(name, 0.0);
    }
}

NL2MATTexUnitWindow::NL2MATTexUnitWindow(engine::FilePath const* base_path, std::int32_t index, bool pbr_workflow) : base(base_path), unit_index(index) {
    using engine::BumpMode;
    using engine::TcGen;
    using engine::TexUnitSource;
    unit.reset();
    source_choices.add_choice("", TexUnitSource::none, true);
    source_choices.add_choice("", TexUnitSource::material_texture, false);
    source_choices.add_choice("", TexUnitSource::map, false);
    source_choices.add_choice("", TexUnitSource::animated_map, false);
    source_choices.add_choice("", TexUnitSource::color_map, false);
    source_choices.add_choice("", TexUnitSource::forward_tex_coord, false);
    source_choices.add_choice("", TexUnitSource::cube_map, false);
    source_choices.add_choice("", TexUnitSource::water_normal_map, false);
    source_choices.add_choice("", TexUnitSource::entity_video, false);
    source_choices.add_choice("", TexUnitSource::entity, false);
    bump_mode_choices.add_choice("", BumpMode::none, true);
    bump_mode_choices.add_choice("", BumpMode::normal_gloss, false);
    bump_mode_choices.add_choice("", BumpMode::height_gloss, false);
    if (supports_parallax) {
        bump_mode_choices.add_choice("", BumpMode::normal_with_parallax, false);
    }
    tc_gen_choices.add_choice("", TcGen::base, true);
    tc_gen_choices.add_choice("", TcGen::lightmap_coord, false);
    tc_gen_choices.add_choice("", TcGen::environment, false);
    tc_gen_choices.add_choice("", TcGen::reflection, false);
    tc_gen_choices.add_choice("", TcGen::normal, false);
    tc_gen_choices.add_choice("", TcGen::vector, false);
    tc_gen_choices.add_choice("", TcGen::world_position, false);
    internal_format_choices.add_choice("Default: sRGB(A)", engine::TextureColorSpace::automatic, true);
    internal_format_choices.add_choice("Linear RGBA", engine::TextureColorSpace::linear_rgb, false);
    internal_format_choices.add_choice("Linear Grayscale (no alpha)", engine::TextureColorSpace::linear_gray, false);
    updating_tc_mod_controls = false;
    source_index = source_choices.index_from_value(TexUnitSource::none);
    animation_frequency = 0.0f;
    color = 0xff000000;
    clamps = false;
    entity_key = 0;
    bump_mode_index = bump_mode_choices.index_from_value(BumpMode::none);
    tc_gen_index = tc_gen_choices.index_from_value(TcGen::base);
    {
        engine::FilePath const layout_path("base:data/gui/editor/scenery/nl2mattexunitv2window.xml");
        load_path(layout_path, true);
    }
    auto* const window = this;
    {
        auto combo = window->find_combo_box_view("internalformat.combobox");
        if (combo.get() != nullptr) {
            combo->clear_items(false);
            for (auto const& choice : internal_format_choices.choices) {
                combo->add_item(choice.text.c_str(), false);
            }
            combo->refresh_items();
        }
    }
    std::array<char, VIDEO_STREAM_TEXT_SIZE> text;
    std::snprintf(text.data(), text.size(), "Video Stream Slot #%d\n", static_cast<int>(unit_index));
    window->set_view_text("videostream.radiobutton", text.data());
    if (pbr_workflow) {
        window->set_view_visible("bumpalphacomp1.label", false);
        window->set_view_visible("bumpalphacomp2.label", false);
    }
}

void NL2MATTexUnitWindow::help_requested() {
    HelpBrowser::open_page("pages/nl2mattextures.html");
}

void NL2MATTexUnitWindow::update_controls() {
    using engine::TexUnitSource;
    auto* const window = this;
    source_index = source_choices.index_from_value(unit.source);
    clamps = unit.wrap_mode == engine::WrapMode::clamp;
    bump_mode_index = bump_mode_choices.index_from_value(unit.bump_mode);
    tc_gen_index = tc_gen_choices.index_from_value(unit.tc_gen);
    entity_key = 0;
    switch (unit.source) {
    case TexUnitSource::map:
        if (unit.files.empty()) {
            path.clear();
        } else {
            path.assign(unit.files.front());
        }
        break;
    case TexUnitSource::animated_map:
        animation_frequency = unit.animation_frequency;
        animation_files.assign(unit.files.begin(), unit.files.end());
        break;
    case TexUnitSource::color_map:
        color = static_cast<std::uint32_t>(unit.source_value);
        break;
    case TexUnitSource::cube_map:
        cube_map_files.assign(unit.files.begin(), unit.files.end());
        break;
    case TexUnitSource::entity:
        entity_key = unit.source_value;
        if (unit.wrap_mode == engine::WrapMode::standard) {
            clamps = true;
        }
        break;
    default:
        break;
    }
    Dialog::update_controls();
    window->set_view_visible("bumpmodepom.radiobutton", supports_parallax);
    window->set_view_visible("pom1.label", supports_parallax);
    window->set_view_visible("pomheightfactor.textfield", supports_parallax);
    window->set_view_visible("usepomtc.checkbox", supports_parallax);
    update_source_controls();
    update_bump_controls();
    update_tc_gen_controls(false);
    update_tc_mod_controls();
}

void NL2MATTexUnitWindow::update_source_controls() {
    using engine::BumpMode;
    using engine::TexUnitSource;
    auto* const window = this;
    std::int32_t index = -1;
    if (!window->get_view_integer("maptype.radiogroup", &index)) {
        return;
    }
    auto const source = source_choices.value_at(index);
    if (!window->get_view_integer("bumpmode.radiogroup", &index)) {
        return;
    }
    auto const bump_mode = bump_mode_choices.value_at(index);
    auto const map = source == TexUnitSource::map;
    auto const animation = source == TexUnitSource::animated_map;
    auto const color_map = source == TexUnitSource::color_map;
    auto const cube = source == TexUnitSource::cube_map;
    auto const entity = source == TexUnitSource::entity;
    auto const option_source = source == TexUnitSource::material_texture || map || animation || cube || entity;
    auto const without_bump = bump_mode == BumpMode::none;
    window->set_view_enabled("type2dfile.textfield", map);
    window->set_view_enabled("type2dbrowse.button", map);
    if (!map) {
        window->set_view_string("type2dfile.textfield", "");
    }
    window->set_view_enabled("typeanimfiles.textfield", animation);
    window->set_view_enabled("typeanimbrowse.button", animation);
    window->set_view_enabled("typeanimfreq.textfield", animation);
    if (!animation) {
        window->set_view_string("typeanimfiles.textfield", "");
        window->set_view_numeric("typeanimfreq.textfield", 0.0);
    }
    window->set_view_enabled("typecolor.color", color_map);
    if (!color_map) {
        window->set_view_color("typecolor.color", 0xff000000);
    }
    auto const internal_format_enabled = without_bump && option_source;
    window->set_view_enabled("typecubefiles.textfield", cube);
    window->set_view_enabled("typecubebrowse.button", cube);
    if (!cube) {
        window->set_view_string("typecubefiles.textfield", "");
    }
    window->set_view_enabled("internalformat.combobox", internal_format_enabled);
    if (!internal_format_enabled) {
        window->set_view_integer("internalformat.combobox", internal_format_choices.index_from_value(engine::TextureColorSpace::automatic));
    }
    window->set_view_enabled("maptypeinternal.textfield", entity);
    if (!entity) {
        window->set_view_integer("maptypeinternal.textfield", 0);
    }
}

void NL2MATTexUnitWindow::update_bump_controls() {
    auto* const window = this;
    std::int32_t index = -1;
    if (!window->get_view_integer("bumpmode.radiogroup", &index)) {
        return;
    }
    if (bump_mode_choices.value_at(index) == engine::BumpMode::height_gloss) {
        window->set_view_enabled("bumpheightfactor.textfield", true);
        return;
    }
    window->set_view_enabled("bumpheightfactor.textfield", false);
    window->set_view_numeric("bumpheightfactor.textfield", 2.2);
}

void NL2MATTexUnitWindow::update_tc_gen_controls(bool reset_values) {
    using engine::TcGen;
    auto* const window = this;
    std::int32_t index = -1;
    if (!window->get_view_integer("tcgen.radiogroup", &index)) {
        return;
    }
    auto const tc_gen = tc_gen_choices.value_at(index);
    auto const vector = tc_gen == TcGen::vector;
    window->set_enabled_for_all(vector,
                                {"tcgensx.textfield", "tcgensy.textfield", "tcgensz.textfield", "tcgentx.textfield", "tcgenty.textfield", "tcgentz.textfield"});
    auto const keeps_values = !reset_values;
    if (tc_gen != TcGen::vector && !keeps_values) {
        clear_numeric_for_all(
            {"tcgensx.textfield", "tcgensy.textfield", "tcgensz.textfield", "tcgentx.textfield", "tcgenty.textfield", "tcgentz.textfield"});
    }
    auto const world = tc_gen == TcGen::world_position;
    window->set_enabled_for_all(world,
                                {"tcgenwsx.textfield", "tcgenwsy.textfield", "tcgenwsz.textfield", "tcgenwtx.textfield", "tcgenwty.textfield", "tcgenwtz.textfield"});
    if (world || keeps_values) {
        return;
    }
    clear_numeric_for_all(
        {"tcgenwsx.textfield", "tcgenwsy.textfield", "tcgenwsz.textfield", "tcgenwtx.textfield", "tcgenwty.textfield", "tcgenwtz.textfield"});
}

void NL2MATTexUnitWindow::update_tc_mod_controls() {
    if (updating_tc_mod_controls) {
        return;
    }
    updating_tc_mod_controls = true;
    auto* const window = this;
    std::array<char, TC_MOD_NAME_SIZE> name;
    for (std::int32_t stage = 0; stage < TC_MOD_STAGE_LIMIT; ++stage) {
        std::snprintf(name.data(), name.size(), "tcmod%d.button", static_cast<int>(stage));
        window->set_view_enabled(name.data(), unit.tc_mod_stage_count > stage);
        std::snprintf(name.data(), name.size(), "tcmod%d.checkbox", static_cast<int>(stage));
        window->set_view_enabled(name.data(), unit.tc_mod_stage_count == stage || unit.tc_mod_stage_count == stage + 1);
        window->set_view_boolean(name.data(), unit.tc_mod_stage_count > stage);
    }
    updating_tc_mod_controls = false;
}

bool NL2MATTexUnitWindow::confirm_close(engine::gui::DialogResult reason) {
    using engine::TexUnitSource;
    auto const confirmed = Dialog::confirm_close(reason);
    if (reason != engine::gui::DialogResult::accepted || !confirmed) {
        return confirmed;
    }
    auto const source = source_choices.value_at(source_index);
    if (clamps) {
        unit.wrap_mode = engine::WrapMode::clamp;
    } else if (source == TexUnitSource::entity) {
        unit.wrap_mode = engine::WrapMode::repeat;
    } else {
        unit.wrap_mode = engine::WrapMode::standard;
    }
    unit.bump_mode = bump_mode_choices.value_at(bump_mode_index);
    unit.tc_gen = tc_gen_choices.value_at(tc_gen_index);
    switch (source) {
    case TexUnitSource::map:
        unit.set_map(path);
        break;
    case TexUnitSource::animated_map:
        unit.set_animated_map(animation_frequency, animation_files);
        break;
    case TexUnitSource::color_map:
        unit.set_color_map(static_cast<std::int32_t>(color));
        break;
    case TexUnitSource::cube_map:
        unit.set_cube_map_files(cube_map_files);
        break;
    case TexUnitSource::entity:
        unit.set_entity(entity_key);
        break;
    default:
        unit.source = source;
        break;
    }
    return confirmed;
}

void NL2MATTexUnitWindow::exchange_data(engine::gui::DataExchange* exchange) {
    using namespace engine::gui;
    using engine::TcGen;
    using engine::TexUnitSource;
    exchange->integer("maptype.radiogroup", &source_index);
    exchange_texture_option(exchange, "optionnomipmap.checkbox", &unit.texture_flags, option_no_mipmap_bit);
    exchange_texture_option(exchange, "optionnocompress.checkbox", &unit.texture_flags, option_no_compress_bit);
    exchange_texture_option(exchange, "optionnopicmip.checkbox", &unit.texture_flags, option_no_pic_mip_bit);
    exchange_texture_option(exchange, "optionfixzeroalpha.checkbox", &unit.texture_flags, 4);
    exchange_texture_option(exchange, "optionfixalphatestmipmap.checkbox", &unit.texture_flags, 5);
    exchange_texture_option(exchange, "nearest.checkbox", &unit.texture_flags, option_nearest_bit);
    if (supports_parallax) {
        exchange_texture_option(exchange, "usepomtc.checkbox", &unit.texture_flags, option_pom_tc_bit);
        exchange->float_value("pomheightfactor.textfield", &unit.parallax_scale);
    }
    std::int32_t internal_format_index = internal_format_choices.index_from_value(unit.internal_format);
    exchange->integer("internalformat.combobox", &internal_format_index);
    unit.internal_format = internal_format_choices.value_at(internal_format_index);
    exchange->check_box("clamp.checkbox", &clamps);
    exchange->integer("bumpmode.radiogroup", &bump_mode_index);
    exchange->float_value("bumpheightfactor.textfield", &unit.height_scale);
    exchange->integer("tcgen.radiogroup", &tc_gen_index);
    engine::Vector3<float> vector_s{};
    engine::Vector3<float> vector_t{};
    engine::Vector3<float> world_s{};
    engine::Vector3<float> world_t{};
    auto const loaded_tc_gen = tc_gen_choices.value_at(tc_gen_index);
    if (loaded_tc_gen == TcGen::vector) {
        unit.get_tc_gen_s(vector_s);
        unit.get_tc_gen_s(vector_t);
    } else if (loaded_tc_gen == TcGen::world_position) {
        unit.get_tc_gen_s(world_s);
        unit.get_tc_gen_t(world_t);
    }
    exchange->float_value("tcgensx.textfield", &vector_s.x);
    exchange->float_value("tcgensy.textfield", &vector_s.y);
    exchange->float_value("tcgensz.textfield", &vector_s.z);
    exchange->float_value("tcgentx.textfield", &vector_t.x);
    exchange->float_value("tcgenty.textfield", &vector_t.y);
    exchange->float_value("tcgentz.textfield", &vector_t.z);
    exchange->float_value("tcgenwsx.textfield", &world_s.x);
    exchange->float_value("tcgenwsy.textfield", &world_s.y);
    exchange->float_value("tcgenwsz.textfield", &world_s.z);
    exchange->float_value("tcgenwtx.textfield", &world_t.x);
    exchange->float_value("tcgenwty.textfield", &world_t.y);
    exchange->float_value("tcgenwtz.textfield", &world_t.z);
    auto const stored_tc_gen = tc_gen_choices.value_at(tc_gen_index);
    if (stored_tc_gen == TcGen::world_position) {
        unit.tc_gen_s = world_s;
        unit.tc_gen_t = world_t;
    } else if (stored_tc_gen == TcGen::vector) {
        unit.tc_gen_s = vector_s;
        unit.tc_gen_t = vector_t;
    }
    std::int32_t map_type_index = 0;
    get_view_integer("maptype.radiogroup", &map_type_index);
    switch (source_choices.value_at(map_type_index)) {
    case TexUnitSource::map: {
        auto const flags = engine::gui::PathFieldFlag::validated | engine::gui::PathFieldFlag::forbids_blank;
        exchange->path("type2dfile.textfield", *base, &path, flags);
        break;
    }
    case TexUnitSource::animated_map: {
        exchange->path_list("typeanimfiles.textfield", *base, &animation_files);
        auto const flags = engine::gui::PathListFlag::forbids_empty_items | engine::gui::PathListFlag::at_least_minimum;
        exchange->validate_path_list_effect("typeanimfiles.textfield", flags, animation_path_minimum, animation_path_maximum);
        exchange->float_value("typeanimfreq.textfield", &animation_frequency);
        break;
    }
    case TexUnitSource::color_map:
        exchange->color("typecolor.color", &color);
        break;
    case TexUnitSource::cube_map: {
        exchange->path_list("typecubefiles.textfield", *base, &cube_map_files);
        auto const flags = engine::gui::PathListFlag::forbids_empty_items | engine::gui::PathListFlag::exactly_minimum | engine::gui::PathListFlag::exactly_maximum;
        exchange->validate_path_list_effect("typecubefiles.textfield", flags, CUBE_PATH_MINIMUM, CUBE_PATH_MAXIMUM);
        break;
    }
    case TexUnitSource::entity:
        exchange->integer("maptypeinternal.textfield", &entity_key);
        exchange->validate_integer_range_effect("maptypeinternal.textfield", ENTITY_KEY_MINIMUM, ENTITY_KEY_MAXIMUM, false);
        break;
    default:
        break;
    }
}

bool NL2MATTexUnitWindow::handle_object_event(engine::gui::GUIObject* source, engine::gui::ObjectEventData const* data) {
    if (data->type == static_cast<std::uint8_t>(engine::gui::ViewEvent::integer_value_changed)) {
        if (!source->has_identifier("maptype.radiogroup")) {
            if (!source->has_identifier("bumpmode.radiogroup")) {
                if (!source->has_identifier("tcgen.radiogroup")) {
                    return false;
                }
                update_tc_gen_controls(true);
                return true;
            }
            update_bump_controls();
        }
        update_source_controls();
        return true;
    }
    if (data->type == static_cast<std::uint8_t>(engine::gui::ViewEvent::boolean_value_changed)) {
        if (!source->has_identifier("tcmod0.checkbox") && !source->has_identifier("tcmod1.checkbox") && !source->has_identifier("tcmod2.checkbox") &&
            !source->has_identifier("tcmod3.checkbox")) {
            return false;
        }
        if (updating_tc_mod_controls) {
            return true;
        }
        auto const count = unit.tc_mod_stage_count;
        if (data->argument == 0) {
            if (count != 0) {
                unit.remove_tc_mod_stage(count - 1);
            }
        } else if (count <= TC_MOD_STAGE_LIMIT - 1) {
            unit.add_tc_mod_stage();
        }
        update_tc_mod_controls();
        return true;
    }
    if (data->type != static_cast<std::uint8_t>(engine::gui::ViewEvent::pressed)) {
        return false;
    }
    if (source->has_identifier("type2dbrowse.button")) {
        browse_map();
        return true;
    }
    if (source->has_identifier("typeanimbrowse.button")) {
        browse_animation_files();
        return true;
    }
    if (source->has_identifier("typecubebrowse.button")) {
        browse_cube_map_files();
        return true;
    }
    if (source->has_identifier("tcmod0.button")) {
        edit_tc_mod_stage(0);
        return true;
    }
    if (source->has_identifier("tcmod1.button")) {
        edit_tc_mod_stage(1);
        return true;
    }
    if (source->has_identifier("tcmod2.button")) {
        edit_tc_mod_stage(2);
        return true;
    }
    if (source->has_identifier("tcmod3.button")) {
        edit_tc_mod_stage(3);
        return true;
    }
    return false;
}

void NL2MATTexUnitWindow::browse_map() {
    engine::FilePath current;
    std::vector<engine::FilePath> chosen;
    get_view_path("type2dfile.textfield", *base, &current);
    auto* const browser = open_texture_browser("Material Base", base, true, true, false, false);
    if (browser->run(&chosen, false) != engine::gui::DialogResult::accepted || chosen.empty()) {
        return;
    }
    set_view_path("type2dfile.textfield", *base, chosen.front(), false, false);
}

void NL2MATTexUnitWindow::browse_animation_files() {
    std::vector<engine::FilePath> chosen;
    auto* const browser = open_texture_browser("Material Base", base, true, true, false, false);
    get_view_path_list("typeanimfiles.textfield", *base, &chosen);
    if (browser->run(&chosen, true) != engine::gui::DialogResult::accepted) {
        return;
    }
    set_view_path_list("typeanimfiles.textfield", *base, chosen, false, true);
}

void NL2MATTexUnitWindow::browse_cube_map_files() {
    std::vector<engine::FilePath> chosen;
    auto* const browser = open_texture_browser("Material Base", base, true, true, false, false);
    get_view_path_list("typecubefiles.textfield", *base, &chosen);
    if (browser->run(&chosen, true) != engine::gui::DialogResult::accepted) {
        return;
    }
    set_view_path_list("typecubefiles.textfield", *base, chosen, false, true);
}

void NL2MATTexUnitWindow::edit_tc_mod_stage(std::int32_t index) {
    engine::IntrusivePointer<NL2MatTCModWindow> const window{new NL2MatTCModWindow()};
    auto const* const stage = unit.tc_mod_stage(index);
    window->stage.parameters = stage->parameters;
    window->stage.type = stage->type;
    window->stage.wave_function = stage->wave_function;
    if (window->run_modal() == engine::gui::DialogResult::accepted) {
        unit.set_tc_mod_stage(index, window->stage);
    }
}
}
