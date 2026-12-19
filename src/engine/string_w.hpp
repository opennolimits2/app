#pragma once

#include "engine/v_string_w.hpp"

#include <array>
#include <cstddef>
#include <string>

namespace engine {
struct StringW : VStringW {
    StringW();
    explicit StringW(VStringW const& other);
    StringW(StringW&& other) noexcept;
    explicit StringW(std::string const& text);
    StringW(StringW const&) = delete;
    StringW& operator=(StringW const&) = delete;
    ~StringW() override;

    std::size_t size() const override;
    wchar_t* c_str() const override;
    void reserve(std::size_t requested) override;
    void erase(std::size_t position, std::size_t count) override;
    void resize(std::size_t new_length) override;
    void set_character(std::size_t index, wchar_t character) override;
    void insert_character(std::size_t position, wchar_t character) override;
    void insert(std::size_t position, wchar_t const* text) override;
    StringW& assign(wchar_t const* text) override;
    StringW& assign_utf8(char const* text) override;
    StringW& append_character(wchar_t character) override;
    StringW& append(wchar_t const* text) override;
    StringW& assign_moved(StringW& other);

private:
    static std::size_t grown_capacity(std::size_t current_capacity, std::size_t needed);
    static std::size_t initial_capacity(std::size_t needed);
};
}
