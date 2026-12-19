#include "nolimits/rail_connector_size_options.hpp"

#include "engine/runtime_exception.hpp"
#include "nolimits/rail_connector_size_option.hpp"

#include <cstdint>

namespace nolimits {
namespace {
constexpr std::uint32_t first_pipe_kind = 0x101;

constexpr std::uint32_t PIPE_KIND_COUNT = 2;
}

void RailConnectorSizeOptions::append_option(char const* name, double size, bool custom_size, bool is_default) {
    options.emplace_back(name, size, custom_size, is_default);
}

void RailConnectorSizeOptions::build_rail_connector_size_options(std::uint32_t kind) {
    options.clear();
    minimum = 0;
    maximum = 0;
    if (kind - first_pipe_kind >= PIPE_KIND_COUNT) {
        append_option("One fits all", 0, false, true);
        return;
    }
    append_option("For 20\" Pipe", 0.508, false, true);
    append_option("For 24\" Pipe", 0.6095999999999999, false, true);
    append_option("For 30\" Pipe", 0.762, false, false);
    append_option("For 36\" Pipe", 0.9144, false, false);
    append_option("For 42\" Pipe", 1.0668, false, false);
    append_option("For Custom Pipe", 0, true, false);
    minimum = 0.4064;
    maximum = 1.2191999999999998;
}

std::int32_t RailConnectorSizeOptions::option_index(std::int32_t kind, double size, bool custom_size_requested, double* result) {
    RailConnectorSizeOptions options;
    std::int32_t index = -1;
    double selected_size = 0;
    options.build_rail_connector_size_options(static_cast<std::uint32_t>(kind));
    if (options.options.size() > INT32_MAX) {
        engine::throw_runtime_exception("Too many size descriptors");
    }
    auto const count = static_cast<std::int32_t>(options.options.size());
    auto const find_default = [&] {
        for (std::int32_t position = 0; position != count; ++position) {
            if (options.options[position].is_default) {
                return position;
            }
        }
        return -1;
    };
    auto const find_custom_size = [&] {
        for (std::int32_t position = 0; position != count; ++position) {
            if (options.options[position].custom_size) {
                return position;
            }
        }
        return -1;
    };
    auto const find_size = [&] {
        for (std::int32_t position = 0; position != count; ++position) {
            if (options.options[position].size == size) {
                return position;
            }
        }
        return -1;
    };
    if (size == 0.0) {
        index = find_default();
        if (index != -1) {
            selected_size = options.options[index].size;
        }
    } else {
        index = custom_size_requested ? find_custom_size() : find_size();
        if (index == -1) {
            index = custom_size_requested ? find_size() : find_custom_size();
        }
        if (index != -1) {
            selected_size = size;
        }
    }
    *result = selected_size;
    return index;
}
}
