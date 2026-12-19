#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace nolimits::test {
struct Test {
    Test(Test* next, bool quiet) : next(next), quiet(quiet) {}
    virtual ~Test() = default;

    Test* next = nullptr;
    bool quiet = false;

    void log_name() const;
    virtual char const* name() const;
    virtual void run() const = 0;

protected:
    void report_failure(char const* message) const;
    static double random_signed_fraction();

private:
    static void erase_prefix(std::string& text, char const* prefix, std::size_t length);
};
}
