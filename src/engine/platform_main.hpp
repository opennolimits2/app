#pragma once

#include <cstdint>
#include <initializer_list>
#include <string>
#include <string_view>
#include <vector>

namespace engine {

using ApplicationMain = std::int32_t(std::vector<std::string> const* arguments);

std::int32_t run_platform_main(ApplicationMain* application, std::int32_t argument_count, char** arguments, std::initializer_list<std::string_view> opened_file_extensions);

}
