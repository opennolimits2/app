#include "engine/date_time.hpp"

#include "engine/scalar_math.hpp"

#include <cstdint>

namespace engine {

namespace {

constexpr std::uint32_t DOS_YEAR_ORIGIN = 1980;

}

std::uint32_t DateTime::get_packed_fields() const {
    return packed_fields;
}

std::uint32_t DateTime::get_year() const {
    return year;
}

void DateTime::set_year(std::uint32_t value) {
    year = value;
}

void DateTime::set_second(std::uint32_t value) {
    packed_fields = with_bit_field(packed_fields, value, 0, 6);
}

void DateTime::set_minute(std::uint32_t value) {
    packed_fields = with_bit_field(packed_fields, value, 6, 6);
}

void DateTime::set_hour(std::uint32_t value) {
    packed_fields = with_bit_field(packed_fields, value, 12, 5);
}

void DateTime::set_day(std::uint32_t value) {
    packed_fields = with_bit_field(packed_fields, value, 17, 5);
}

void DateTime::set_month(std::uint32_t value) {
    packed_fields = with_bit_field(packed_fields, value, 22, 4);
}

void DateTime::set_from_dos(std::uint16_t date, std::uint16_t time) {
    auto const second = time & 0x1fu;
    auto const minute_and_hour = static_cast<std::uint32_t>(time >> 5) & 0x7ffu;
    auto const day_and_month = date & 0x1ffu;
    packed_fields = second | (minute_and_hour << 6) | (day_and_month << 17);
    year = (static_cast<std::uint32_t>(date >> 9) + DOS_YEAR_ORIGIN) & 0xfffu;
}

std::uint16_t DateTime::dos_date() const {
    auto const day_and_month = (packed_fields >> 17) & 0x1ffu;
    return static_cast<std::uint16_t>(((year - DOS_YEAR_ORIGIN) << 9) | day_and_month);
}

std::uint16_t DateTime::dos_time() const {
    auto const minute_and_hour = (packed_fields >> 1) & 0xffe0u;
    auto const second = packed_fields & 0x3fu;
    return static_cast<std::uint16_t>(minute_and_hour | second);
}

}
