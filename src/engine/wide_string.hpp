#pragma once

#include "engine/v_string_w.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace engine {
wchar_t* empty_wide_characters();

template <int inline_capacity>
struct TempStringTemplate : VStringW {
    TempStringTemplate();
    TempStringTemplate(TempStringTemplate const&) = delete;
    TempStringTemplate& operator=(TempStringTemplate const&) = delete;
    ~TempStringTemplate() override;

    std::size_t size() const override;
    wchar_t* c_str() const override;
    void reserve(std::size_t requested) override;
    void erase(std::size_t position, std::size_t count) override;
    void resize(std::size_t new_length) override;
    void set_character(std::size_t index, wchar_t character) override;
    TempStringTemplate& assign(wchar_t const* text) override;
    TempStringTemplate& assign_utf8(char const* text) override;
    TempStringTemplate& append_character(wchar_t character) override;
    TempStringTemplate& append(wchar_t const* text) override;

    std::array<wchar_t, inline_capacity> inline_characters;
};

extern template struct TempStringTemplate<256>;
}
