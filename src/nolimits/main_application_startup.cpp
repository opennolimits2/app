#include "nolimits/main_application.hpp"

#include "engine/abstract_input.hpp"
#include "engine/fatal_exception.hpp"
#include "engine/runtime_exception.hpp"
#include "engine/system.hpp"
#include "nolimits/application.hpp"
#include "nolimits/startup_parameters.hpp"
#include "nolimits/version.hpp"

#include <cstdint>
#include <cstdlib>
#include <ctime>
#include <exception>
#include <memory>
#include <new>
#include <string>
#include <vector>

namespace nolimits {

void report_missing_graphics_driver() {
    engine::System::show_message_box(engine::System::MessageBoxStyle::ok | engine::System::MessageBoxStyle::warning, application_name,
                                   "No supported graphics driver found.");
}

void throw_out_of_memory() {
    throw std::bad_alloc();
}

std::int32_t run_application(std::vector<std::string> const* arguments) {
    complete_static_initialization();
    auto& parameters = startup_parameters();
    parameters.parse(*arguments);
    telemetry_server_enabled() = parameters.telemetry;
    telemetry_server_port() = parameters.telemetry_port;
    telemetry_server_set() = parameters.telemetry;
    if (parameters.developer) {
        developer_mode_enabled() = true;
    }
    std::set_new_handler(&throw_out_of_memory);
    std::srand(static_cast<std::uint32_t>(std::time(nullptr)));
    auto finished = false;
    try {
        if (auto const result = start_application_engine(arguments); result != 0) {
            return result;
        }
        check_installation(*arguments);
        Main::instance_owner() = std::make_unique<Main>();
        Main::instance()->run();
        finished = true;
    } catch (std::exception const& exception) {
        if (auto const* runtime = dynamic_cast<engine::RuntimeException const*>(&exception); runtime != nullptr) {
            engine::report_fatal_runtime_exception(*runtime);
        } else {
            engine::report_fatal_exception(exception);
        }
    } catch (...) {
        engine::report_fatal_unknown_exception();
    }
    if (finished) {
        Main::instance_owner().reset();
    }
    if (!finished) {
        static_cast<void>(Main::instance_owner().release());
    }
    return 0;
}
}
