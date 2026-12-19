#pragma once

#include "engine/engine_option.hpp"
#include "engine/fatal_error.hpp"
#include "engine/file_path.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/log_file_console_front_end.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace nolimits {

std::uint32_t version_number();
void get_version_text(std::string& text);
inline bool static_initialization_completed = false;
void complete_static_initialization();
void check_folder(engine::FilePath const& path, bool report_only);
void check_data_version();
inline engine::IntrusivePointer<engine::LogFileConsoleFrontEnd> log_file_front_end;
void open_log_file();
void check_installation(std::vector<std::string> const& arguments);
std::int32_t start_application_engine(std::vector<std::string> const* arguments);

}
