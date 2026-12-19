#pragma once

#include "engine/temp_memory.hpp"

#include <cstddef>
#include <cstdint>
#include <string>

namespace engine {

struct UnicodeCharacter;

struct VStringC {
    virtual ~VStringC() = default;
    virtual void assign(std::string const& source) = 0;
    virtual void clear() = 0;
    virtual std::size_t get_length() const = 0;
    virtual bool is_empty() const = 0;
    virtual void append_character(char character) = 0;
    virtual void append(char const* suffix) = 0;
    virtual void append_string(std::string const& suffix);
    virtual void append_text(VStringC const* other);
    virtual char const* c_str() const = 0;
    virtual void to_lower();
    virtual void to_upper();

private:
    template <bool (UnicodeCharacter::*converts)() const, std::uint32_t (UnicodeCharacter::*conversion)() const>
    void convert_case();
};

template <std::size_t inline_capacity>
struct TempCString : VStringC {
    TempCString();
    TempCString(TempCString const&) = delete;
    TempCString& operator=(TempCString const&) = delete;

    void assign(std::string const& source) override;
    void clear() override;
    std::size_t get_length() const override;
    bool is_empty() const override;
    void append_character(char character) override;
    void append(char const* suffix) override;
    char const* c_str() const override;

    AutoTempMemory<inline_capacity> memory;
    char* text = reinterpret_cast<char*>(memory.inline_storage.data());
    std::size_t length = 0;
};

extern template struct TempCString<128>;

}
