#include "nolimits/main_run.hpp"

#include "engine/console_front_end.hpp"
#include "engine/engine_option.hpp"
#include "engine/log_file_console_front_end.hpp"
#include "engine/wildcard.hpp"
#include "nolimits/application.hpp"
#include "nolimits/main.hpp"
#include "nolimits/settings.hpp"
#include "nolimits/unit_system.hpp"
#include "nolimits/unit_system_calls.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <new>
#include <string>
#include <vector>

namespace nolimits {

void backup_settings() {
    settings_backup_instance()->assign(*mutable_settings());
}

void restore_settings() {
    mutable_settings()->assign(*settings_backup_instance());
}

std::string vidrestart_check_message(std::int32_t seconds) {
    std::string text("Keep new settings?\nReverting back in ");
    text.append(std::to_string(seconds));
    text.append(" seconds");
    return text;
}

void terminate_after_failed_start() {
    engine::abandon_console_front_ends();
    engine::set_engine_option(engine::EngineOption::crash_report, false);
    std::abort();
}

engine::FilePath& mutable_application_data_path() {
    static engine::FilePath path;
    return path;
}

engine::FilePath const& application_data_path() {
    return mutable_application_data_path();
}

engine::FilePath& mutable_cache_base_directory() {
    static engine::FilePath path;
    return path;
}

engine::FilePath const& cache_base_directory() {
    return mutable_cache_base_directory();
}

engine::FilePath& default_browser_directory() {
    static engine::FilePath path;
    return path;
}

engine::FilePath& desktop_directory() {
    static engine::FilePath path;
    return path;
}

engine::FilePath& downloads_directory() {
    static engine::FilePath path;
    return path;
}

engine::FilePath& update_installer_path() {
    static engine::FilePath path;
    return path;
}

bool update_installer_silent() {
    return false;
}

bool update_installer_target_directory() {
    return false;
}

std::unique_ptr<Settings>& settings_owner() {
    static std::unique_ptr<Settings> instance;
    return instance;
}

Settings* settings_instance() {
    return settings_owner().get();
}

Settings* mutable_settings() {
    return settings_instance();
}

std::unique_ptr<Settings>& settings_backup_owner() {
    static std::unique_ptr<Settings> instance;
    return instance;
}

Settings* settings_backup_instance() {
    return settings_backup_owner().get();
}

std::unique_ptr<UnitSystem>& unit_system() {
    static std::unique_ptr<UnitSystem> reference;
    return reference;
}

bool& timedemo_mode() {
    static bool enabled = false;
    return enabled;
}

bool& developer_mode_enabled() {
    static bool enabled = false;
    return enabled;
}

bool developer_mode() {
    return developer_mode_enabled();
}

bool& stereo_mode() {
    static bool enabled = false;
    return enabled;
}

bool& telemetry_server_enabled() {
    static bool enabled = false;
    return enabled;
}

bool& telemetry_server_set() {
    static bool set = false;
    return set;
}

std::uint16_t& telemetry_server_port() {
    static std::uint16_t port = 15151;
    return port;
}

bool telemetry_server_set_by_command_line() {
    return telemetry_server_set();
}

bool telemetry_server_enabled_by_command_line() {
    return telemetry_server_enabled();
}

std::uint16_t telemetry_server_port_by_command_line() {
    return telemetry_server_port();
}

Settings const* settings() {
    return settings_instance();
}

double UnitSystem::texture_size_to_unit(double repeats) const {
    if (!(repeats > 0.0)) {
        return 0.0;
    }
    return length_to_unit(std::fabs(repeats) < engine::negligible_magnitude<double> ? 1.0 : 1.0 / repeats);
}

double UnitSystem::texture_repeats_from_unit(double size) const {
    if (!(size > 0.0)) {
        return 0.0;
    }
    auto const length = length_from_unit(size);
    return std::fabs(length) < engine::negligible_magnitude<double> ? 1.0 : 1.0 / length;
}

bool UnitSystem::is_imperial() const {
    return imperial == 1;
}

engine::Vector3<double> UnitSystem::position_to_unit(engine::Vector3<double> const& position) const {
    auto const x = length_to_unit(position.x);
    auto const y = length_to_unit(position.y);
    auto const z = length_to_unit(position.z);
    return {.x = x, .y = y, .z = z};
}

engine::Vector3<double> UnitSystem::position_from_unit(engine::Vector3<double> const& position) const {
    auto const x = length_from_unit(position.x);
    auto const y = length_from_unit(position.y);
    auto const z = length_from_unit(position.z);
    return {.x = x, .y = y, .z = z};
}
}
