#include "nolimits/nl2mat_editor_window.hpp"

#include "engine/intrusive_pointer.hpp"
#include "nolimits/main.hpp"
#include "nolimits/nl2mat_deform_vertices_window.hpp"

#include <cstddef>
#include <cstdint>
#include <string>

namespace nolimits {

namespace {

constexpr std::int32_t MAXIMUM_DEFORM_VERTICES_STAGES = 2;

}

void NL2MATEditorWindow::add_deform_vertices() {
    if (program->deform_vertices_stage_count > MAXIMUM_DEFORM_VERTICES_STAGES) {
        return;
    }
    engine::IntrusivePointer<NL2MATDeformVerticesWindow> const window{new NL2MATDeformVerticesWindow()};
    if (window->run_modal() == engine::gui::DialogResult::accepted) {
        auto const count = program->deform_vertices_stage_count;
        program->set_deform_vertices_stage_count(count + 1);
        program->deform_vertices_stages[static_cast<std::size_t>(count)] = window->stage;
        mark_modified();
        update_enabled_controls();
    }
}

}
