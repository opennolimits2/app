#pragma once

#include <type_traits>

template <typename Enum>
inline constexpr bool is_flag_enum = false;

template <typename Enum>
concept FlagEnum = std::is_enum_v<Enum> && is_flag_enum<Enum>;

template <FlagEnum Enum>
constexpr Enum operator|(Enum left, Enum right) {
    using Underlying = std::underlying_type_t<Enum>;
    return static_cast<Enum>(static_cast<Underlying>(left) | static_cast<Underlying>(right));
}

template <FlagEnum Enum>
constexpr Enum operator&(Enum left, Enum right) {
    using Underlying = std::underlying_type_t<Enum>;
    return static_cast<Enum>(static_cast<Underlying>(left) & static_cast<Underlying>(right));
}

template <FlagEnum Enum>
constexpr Enum operator^(Enum left, Enum right) {
    using Underlying = std::underlying_type_t<Enum>;
    return static_cast<Enum>(static_cast<Underlying>(left) ^ static_cast<Underlying>(right));
}

template <FlagEnum Enum>
constexpr Enum operator~(Enum value) {
    using Underlying = std::underlying_type_t<Enum>;
    return static_cast<Enum>(static_cast<Underlying>(~static_cast<Underlying>(value)));
}

template <FlagEnum Enum>
constexpr Enum& operator|=(Enum& left, Enum right) {
    return left = left | right;
}

template <FlagEnum Enum>
constexpr Enum& operator&=(Enum& left, Enum right) {
    return left = left & right;
}

template <FlagEnum Enum>
constexpr Enum& operator^=(Enum& left, Enum right) {
    return left = left ^ right;
}

template <FlagEnum Enum>
constexpr bool has_flag(Enum value, Enum flag) {
    return (value & flag) != Enum{};
}

template <FlagEnum Enum>
constexpr Enum with_flag(Enum value, Enum flag, bool enabled) {
    return enabled ? value | flag : value & ~flag;
}
