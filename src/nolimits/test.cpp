#include "nolimits/test.hpp"

#include "engine/log_function.hpp"
#include "engine/pseudo_number_generator.hpp"
#include "engine/string_tools.hpp"

#include <cstddef>
#include <string>
#include <typeinfo>

namespace nolimits::test {
void Test::erase_prefix(std::string& text, char const* prefix, std::size_t length) {
    if (engine::starts_with(text.c_str(), prefix)) {
        text.erase(0, length);
    }
}

void Test::report_failure(char const* message) const {
    if (quiet) {
        log_name();
    }
    engine::leveled_log()(engine::LogLevel::warning, "%s\n", message);
}

double Test::random_signed_fraction() {
    return engine::random_fraction() * 2.0 + -1.0;
}

void Test::log_name() const {
    auto const* const name = this->name();
    if (name != nullptr && name[0] != 0) {
        engine::log_notice("%s...\n", name);
        return;
    }
    auto const* const type_name = typeid(*this).name();
    if (type_name == nullptr || type_name[0] == 0) {
        return;
    }
    auto text = engine::demangle(type_name);
    erase_prefix(text, "class ", 6);
    erase_prefix(text, "nolimits::test::", 0x10);
    erase_prefix(text, "NL", 2);
    engine::log_notice("%s...\n", text.c_str());
}

char const* Test::name() const {
    return nullptr;
}
}
