#include "engine/lowlevelshader/local_frame.hpp"

#include "engine/allege.hpp"
#include "engine/lowlevelshader/low_level_shader_parser_tools.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace engine::lowlevelshader {
namespace {
LocalRegister& append_register(std::vector<LocalRegister>& registers) {
    ASSERT(registers.size() < std::size_t{INT32_MAX - 1});
    registers.push_back({.name = empty_identifier(), .index = -1, .kind = LocalRegisterKind::temporary, .value = 0});
    return registers.back();
}
}

void LocalFrame::push_frame() {
    append_register(local_regs).kind = LocalRegisterKind::frame;
}

void LocalFrame::add_register(char const* const& name, std::int32_t address) {
    auto& entry = append_register(local_regs);
    entry.name = name;
    auto const index = address == 0 ? temporary_count++ : address_count++;
    entry.kind = address != 0 ? LocalRegisterKind::address : LocalRegisterKind::temporary;
    entry.index = index;
}

void LocalFrame::add_constant(char const* const& name, double value) {
    auto& entry = append_register(local_regs);
    entry.name = name;
    entry.kind = LocalRegisterKind::constant;
    entry.value = value;
}
}
