#pragma once

namespace engine {
struct SimpleParser {
    SimpleParser() = default;
    SimpleParser(SimpleParser const&) = delete;
    SimpleParser& operator=(SimpleParser const&) = delete;
    virtual ~SimpleParser();
};
}
