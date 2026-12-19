#include "nolimits/main_run.hpp"

#include "engine/job_state.hpp"
#include "engine/renderer.hpp"
#include "engine/system.hpp"
#include "engine/wildcard.hpp"
#include "nolimits/main.hpp"
#include "nolimits/settings.hpp"
#include "nolimits/setup_dialog.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <string>

namespace nolimits {
namespace {
constexpr std::int32_t VIDRESTART_LAST_COUNTDOWN_STEP = 9;
}

VidrestartCheckMessageDialog::VidrestartCheckMessageDialog()
    : MessageDialog("Setting change", vidrestart_check_message(10).c_str(), engine::gui::MessageDialogFlag::yes_no | engine::gui::MessageDialogFlag::question_icon) {
    timestamp = static_cast<std::uint32_t>(engine::System::milliseconds());
    set_fires_update_events(true);
}

void VidrestartCheckMessageDialog::answered_yes() {
    backup_settings();
    engine::JobState job;
    mutable_settings()->save(job);
}

void VidrestartCheckMessageDialog::answered_no() {
    restore_settings();
    engine::Renderer::instance()->quit(2);
}

void VidrestartCheckMessageDialog::update(std::int32_t time) {
    auto const now = static_cast<std::uint32_t>(time);
    if (now - timestamp < 0x3e8u) {
        return;
    }
    timestamp = now;
    auto const elapsed = counter;
    counter = elapsed + 1;
    if (elapsed >= VIDRESTART_LAST_COUNTDOWN_STEP) {
        request_close(engine::gui::DialogResult::answered_no);
        return;
    }
    auto const text = vidrestart_check_message(VIDRESTART_LAST_COUNTDOWN_STEP - elapsed);
    layout_text(text.c_str());
}
}
