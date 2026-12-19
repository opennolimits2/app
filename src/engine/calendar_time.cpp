#include "engine/calendar_time.hpp"

#include "engine/system.hpp"

#include <ctime>

namespace engine {
void CalendarTime::set_to_current_time() {
    std::tm local;
    System::current_local_time(nullptr, &local, nullptr, nullptr);
    year = local.tm_year + 1900;
    month = local.tm_mon + 1;
    day = local.tm_mday;
    hour = local.tm_hour;
    minute = local.tm_min;
    second = local.tm_sec;
}
}
