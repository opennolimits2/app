#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace nolimits {
template <typename Value>
struct EnumChoice {
    std::string text;
    Value value{};
    bool is_default = false;
};

template <typename Value>
struct EnumAlias {
    Value from{};
    Value to{};
};

template <typename Value>
struct EnumChoices {
    std::vector<EnumChoice<Value>> choices;
    std::vector<EnumAlias<Value>> aliases;

    void add_choice(char const* text, Value value, bool is_default) {
        choices.emplace_back();
        auto& choice = choices.back();
        choice.text.assign(text);
        choice.value = value;
        choice.is_default = is_default;
    }

    void add_alias(Value from, Value to) {
        aliases.emplace_back();
        auto& alias = aliases.back();
        alias.from = from;
        alias.to = to;
    }

    Value resolve_alias(Value value) const {
        for (auto const& alias : aliases) {
            if (alias.from == value) {
                return alias.to;
            }
        }
        return value;
    }

    std::int32_t index_from_value(Value value) const {
        auto const resolved = resolve_alias(value);
        std::int32_t index = 0;
        for (auto const& choice : choices) {
            if (choice.value == resolved) {
                return index;
            }
            ++index;
        }
        index = 0;
        for (auto const& choice : choices) {
            if (choice.is_default) {
                return index;
            }
            ++index;
        }
        return -1;
    }

    Value value_at(std::int32_t index) const {
        if (index >= 0 && static_cast<std::size_t>(static_cast<std::uint32_t>(index)) < choices.size()) {
            return choices[static_cast<std::size_t>(index)].value;
        }
        for (auto const& choice : choices) {
            if (choice.is_default) {
                return choice.value;
            }
        }
        return Value{};
    }
};
}
