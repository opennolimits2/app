#pragma once

#include <cstddef>
#include <cstdint>

namespace engine {
struct DateTime {
    std::uint32_t packed_fields = 0;
    std::uint32_t year = 0;

    std::uint32_t get_packed_fields() const;
    std::uint32_t get_year() const;
    void set_year(std::uint32_t value);
    void set_second(std::uint32_t value);
    void set_minute(std::uint32_t value);
    void set_hour(std::uint32_t value);
    void set_day(std::uint32_t value);
    void set_month(std::uint32_t value);
    void set_from_dos(std::uint16_t date, std::uint16_t time);
    std::uint16_t dos_date() const;
    std::uint16_t dos_time() const;
};
}
