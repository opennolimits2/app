#pragma once

#include "engine/console_front_end.hpp"
#include "engine/file_path.hpp"
#include "engine/mutex.hpp"

#include <cstdio>
#include <string>
#include <thread>

namespace engine {
struct LogFileConsoleFrontEnd : ConsoleFrontEnd {
    explicit LogFileConsoleFrontEnd(FilePath const& path);
    ~LogFileConsoleFrontEnd() override;
    void handle_message(ConsoleMessage const* message) override;

    std::string native_path;
    std::FILE* file = nullptr;

    void replace_file(std::FILE* replacement);
};
}
