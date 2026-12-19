#include "engine/gui/ral_color_table.hpp"

#include "engine/color.hpp"
#include "engine/csv_helper.hpp"
#include "engine/file_path.hpp"
#include "engine/file_system.hpp"
#include "engine/gui/gui_state.hpp"
#include "engine/job_state.hpp"
#include "engine/locale_scope.hpp"

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <exception>
#include <memory>
#include <string>

namespace engine::gui {
bool RalColorTable::load(JobState& job) {
    colors.clear();
    FilePath const path("base:data/texts/ralcolors.csv");
    auto file = open_file(path);
    if (file == nullptr) {
        return false;
    }
    ClassicLocaleScope const locale;
    CSVHelper csv(&job);
    try {
        csv.set_delimiter(',');
        csv.open_for_reading(file.get(), true);
        std::string token;
        csv.read_token(&token);
        csv.read_delimiter(true);
        csv.read_token(&token);
        csv.read_delimiter(true);
        csv.read_token(&token);
        while (!csv.end_of_file()) {
            csv.read_new_line(true, true);
            if (csv.end_of_file()) {
                continue;
            }
            auto& entry = colors.emplace_back();
            csv.read_token(&token);
            if (token.starts_with("RAL ")) {
                token.erase(0, 4);
            }
            entry.code = std::atoi(token.c_str());
            csv.read_delimiter(true);
            csv.read_token(&entry.name);
            csv.read_delimiter(true);
            csv.read_token(&token);
            entry.color = PackedColor::from_hex_text(token, true);
        }
    } catch (std::exception const& exception) {
        job.add_error(exception.what());
        colors.clear();
        return false;
    }
    return true;
}

RalColor const* RalColorTable::find_by_color(std::uint32_t color) const {
    auto const found = std::ranges::find(colors, color, &RalColor::color);
    return found == colors.end() ? nullptr : &*found;
}

RalColor const* RalColorTable::find_by_code(std::int32_t code) const {
    auto const found = std::ranges::find(colors, code, &RalColor::code);
    return found == colors.end() ? nullptr : &*found;
}

RalColorTable* RalColorTable::instance(JobState& job) {
    auto* const state = GuiState::instance();
    if (state == nullptr) {
        return nullptr;
    }
    if (state->ral_colors == nullptr) {
        state->ral_colors = std::make_unique<RalColorTable>();
        state->ral_colors->load(job);
    }
    return state->ral_colors.get();
}
}
