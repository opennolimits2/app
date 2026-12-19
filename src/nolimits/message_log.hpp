#pragma once

#include "engine/entity.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/log_function.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace nolimits {

struct MessageLog {
    std::vector<std::string> errors;
    std::vector<std::string> warnings;
    std::string prefix;

    void add_error(char const* message);
    void add_warning(char const* message);
};

struct NLCoaster;

struct MessageLogOwner {
    engine::IntrusivePointer<engine::Entity> message_entity;
    MessageLog messages;
    NLCoaster* owner_coaster = nullptr;
};

void log_error(char const* prefix, char const* message);
void log_warning(char const* prefix, char const* message);

void log_message(engine::LogLevel level, char const* format, char const* text);
void log_message(char const* format, std::int32_t value);
void log_message(char const* format, std::int32_t index, double value);

}
