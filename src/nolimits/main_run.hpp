#pragma once

#include "engine/display_mode.hpp"
#include "engine/custom_window_message.hpp"
#include "engine/file_path.hpp"
#include "engine/gui/gui_converter.hpp"
#include "engine/gui/gui_message_dialog.hpp"
#include "engine/gui/gui_types.hpp"
#include "engine/gui/gui_window.hpp"
#include "nolimits/editor_gizmo_library.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/multi_browser_library.hpp"
#include "nolimits/telemetry_message.hpp"
#include "engine/renderer.hpp"
#include "engine/ref_object.hpp"
#include "engine/job_state.hpp"
#include "engine/vector.hpp"

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace nolimits {
struct TelemetryWindowMessage : engine::CustomWindowMessage {
    explicit TelemetryWindowMessage(TelemetryCommand telemetry_command);

    bool completed = false;
    bool processing = false;
    bool cancelled = false;
    engine::FilePath path;
    TelemetryCommand command = TelemetryCommand::open_park;
    TelemetryResult result = TelemetryResult::handled;
    bool boolean_argument = false;
    std::array<std::int32_t, 4> seat{};
    engine::Vector3<float> camera_position;
    float camera_yaw = 0.0f;
    float camera_pitch = 0.0f;
    bool camera_walks = false;

    void deliver(TelemetryMessage& reply);
    void complete();
    void finish(TelemetryResult finished_result);
};

struct VidrestartCheckMessageDialog : engine::gui::MessageDialog {
    VidrestartCheckMessageDialog();

    void update(std::int32_t time) override;
    void answered_yes() override;
    void answered_no() override;

    std::uint32_t timestamp = 0;
    std::int32_t counter = 0;
};

std::string vidrestart_check_message(std::int32_t seconds);

struct MultiBrowserLibrary;

struct UnitSystem {
    std::int32_t imperial = 0;

    virtual ~UnitSystem() = default;
    virtual void format_length(double value, std::uint32_t precision, std::int32_t size, char* buffer) const = 0;
    virtual void format_speed(double value, std::uint32_t precision, std::int32_t size, char* buffer) const = 0;
    virtual char const* length_unit_name() const = 0;
    virtual char const* speed_unit_name() const = 0;
    virtual double length_to_unit(double value) const = 0;
    virtual double length_from_unit(double value) const = 0;
    virtual double speed_to_unit(double value) const = 0;
    virtual double speed_from_unit(double value) const = 0;
    virtual engine::gui::Converter* distance_converter() const = 0;
    virtual engine::gui::Converter* speed_converter() const = 0;
    virtual double acceleration_to_unit(double value) const = 0;
    virtual char const* acceleration_unit_name() const = 0;
    void format_value(std::uint64_t buffer_size, double value, double precision, char* buffer);
    double texture_size_to_unit(double repeats) const;
    double texture_repeats_from_unit(double size) const;
    bool is_imperial() const;
    engine::Vector3<double> position_to_unit(engine::Vector3<double> const& position) const;
    engine::Vector3<double> position_from_unit(engine::Vector3<double> const& position) const;
};

void initialize_application();
bool test_directory_access(engine::FilePath const& directory, bool write);
engine::FilePath& mutable_application_data_path();
engine::FilePath& mutable_cache_base_directory();
inline bool default_browser_directory_writable = false;
engine::FilePath& desktop_directory();
engine::FilePath& downloads_directory();
Settings* settings_instance();
Settings* settings_backup_instance();
std::unique_ptr<Settings>& settings_owner();
std::unique_ptr<Settings>& settings_backup_owner();
inline std::atomic<bool> head_mounted_user_present = false;
inline bool controller_input_active = false;
inline bool head_mounted_pointer_active = false;
std::unique_ptr<UnitSystem>& unit_system();
std::unique_ptr<UnitSystem> create_unit_system(bool imperial);
inline engine::IntrusivePointer<MultiBrowserLibrary> multi_browser_library_instance;

inline constexpr std::size_t EDITOR_HANDLE_MESH_SLOT_COUNT = 0x35;

inline std::array<engine::IntrusivePointer<engine::RefObject>, EDITOR_HANDLE_MESH_SLOT_COUNT> editor_handle_mesh_slots;
void backup_settings();
void restore_settings();
[[noreturn]] void terminate_after_failed_start();


engine::FilePath& update_installer_path();
bool update_installer_silent();
bool update_installer_target_directory();
}
