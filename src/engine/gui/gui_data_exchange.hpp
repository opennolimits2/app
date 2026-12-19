#pragma once

#include "engine/file_path.hpp"
#include "engine/gui/gui_converter.hpp"
#include "engine/gui/path_field_flag.hpp"
#include "engine/gui/path_list_flag.hpp"
#include "engine/intrusive_pointer.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace engine {
struct Bitmap;
}

namespace engine::gui {
struct Window;
struct View;

enum class DataExchangeDirection {
    to_controls,
    from_controls,
    validate,
};

struct DataExchange {
    IntrusivePointer<Window> window;
    std::string view_name;
    DataExchangeDirection direction = DataExchangeDirection::to_controls;
    bool valid = false;

    bool targets_view(char const* name) const;
    void check_box(char const* name, bool* value);
    void enabled(char const* name, bool* enabled);
    void integer(char const* name, std::int32_t* value);
    void short_value(char const* name, std::uint16_t* value);
    void byte(char const* name, std::uint8_t* value);
    void boolean(char const* name, bool* value);
    void color(char const* name, std::uint32_t* value);
    void float_value(char const* name, float* value);
    void double_value(char const* name, double* value);
    void converted_float(char const* name, float* value, Converter* converter);
    void converted_double(char const* name, double* value, Converter* converter);
    void set_label_text(char const* name, char const* text);
    void path(char const* name, FilePath* value);
    void path(char const* name, FilePath const& base, FilePath* value, PathFieldFlag flags);
    void path_list(char const* name, FilePath const& base, std::vector<FilePath>* paths);
    void path_list(char const* name, FilePath const& base, std::span<FilePath> paths);
    void string(char const* name, std::string* value, bool trim_text);
    void image(char const* name, engine::Bitmap* bitmap);
    void validate_string_length_effect(char const* name, std::size_t minimum_length, bool trim_text);
    void validate_path_effect(char const* name, bool allows_blank, bool allows_protocol, bool allows_directories);
    void validate_path_list_effect(char const* name, PathListFlag flags, std::int32_t minimum, std::int32_t maximum);
    void validate_integer_range_effect(char const* name, std::int32_t minimum, std::int32_t maximum, bool clamp);
    bool exchanges_view(char const* name) const;
    std::int32_t exchange_integral(char const* name, std::int32_t value);
    bool exchanges_value(char const* name) const;
    bool validates_view(char const* name) const;
    void report_validation(View* view, bool is_valid, char const* reason);
    void validate_with_callback(char const* name, bool (*validator)(void* user, View* view, std::string* message), void* user);
    void validate_number_range_effect(char const* name, double minimum, double maximum);
    void validate_number_range_effect(char const* name, double minimum, double maximum, Converter const* converter);
    void validate_number_minimum_effect(char const* name, double minimum);
    void validate_not_zero_effect(char const* name);
    void validate_integer_not_zero_effect(char const* name);

private:
    void reject_input(View& view, char const* reason);
    static void warn(char const* title, std::string const& text);
    static void reveal_view(View* view);
    static bool validate_path_list_entries(void* rules_pointer, View* view, std::string* message);
};

IntrusivePointer<View> find_view_to_validate(DataExchange* exchange, char const* name);
void validate_sign_effect(DataExchange* exchange, char const* name, bool allows_zero);
}
