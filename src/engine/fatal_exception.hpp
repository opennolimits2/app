#pragma once

#include <atomic>
#include <cstdint>
#include <exception>
#include <string>
#include <typeinfo>
#include <vector>

namespace engine {

struct RuntimeException;

void report_fatal_runtime_exception(RuntimeException const& exception);
void report_fatal_exception(std::exception const& exception);
void report_fatal_unknown_exception();

std::atomic<std::int32_t>& fatal_report_count();
std::uint8_t& fatal_shutdown_started();

std::uint8_t& fatal_shutdown_on_main_thread();

}
