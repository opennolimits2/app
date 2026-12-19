#include "nolimits/main_run.hpp"

#include "engine/file.hpp"
#include "engine/file_path.hpp"
#include "engine/renderer.hpp"
#include "engine/system.hpp"
#include "nolimits/main.hpp"
#include "nolimits/telemetry_client.hpp"
#include "nolimits/telemetry_message.hpp"

#include <atomic>
#include <cstdint>
#include <string>

namespace nolimits {

void TelemetryWindowMessage::complete() {
    std::atomic_ref{completed}.store(true, std::memory_order_release);
    std::atomic_ref{processing}.store(false, std::memory_order_release);
}

void TelemetryWindowMessage::finish(TelemetryResult finished_result) {
    result = finished_result;
    complete();
}

bool& attraction_mode() {
    static bool enabled = false;
    return enabled;
}

TelemetryWindowMessage::TelemetryWindowMessage(TelemetryCommand telemetry_command) : command(telemetry_command) {
}

namespace {
constexpr std::uint32_t REPLY_WAIT_LIMIT = 0x3e8;
}

void TelemetryWindowMessage::deliver(TelemetryMessage& reply) {
    auto* const renderer = engine::Renderer::instance();
    auto delivered = false;
    if (renderer != nullptr) {
        renderer->post_message(this);
        std::uint32_t waited = 1;
        for (;;) {
            engine::System::sleep(1);
            if (std::atomic_ref{completed}.load(std::memory_order_acquire)) {
                delivered = true;
                break;
            }
            auto const still_processing = std::atomic_ref{processing}.load(std::memory_order_acquire);
            auto const next = waited + 1;
            if (still_processing || waited < REPLY_WAIT_LIMIT) {
                waited = next;
                continue;
            }
            std::atomic_ref{cancelled}.store(true,std::memory_order_release);
            break;
        }
    }
    if (delivered) {
        reply.set_result(result);
    } else {
        reply.set_error("Application is busy");
    }
}
}
