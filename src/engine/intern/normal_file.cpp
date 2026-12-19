#include "engine/intern/normal_file.hpp"

#include "engine/file_permission.hpp"
#include "engine/system.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <new>
#include <string>
#include <utility>

namespace engine::intern {

void NormalFile::reset_open_state() {
    opened_for_reading = false;
    opened_for_writing = false;
    read_since_seek = false;
    written_since_flush = false;
}

namespace {

}

void NormalFile::close_open_handle() {
    if (handle == nullptr) {
        return;
    }
    auto* closed = std::exchange(handle, nullptr);
    std::fclose(closed);
    reset_open_state();
}

void NormalFile::adopt_opened_handle(std::FILE* opened) {
    auto* previous = std::exchange(handle, opened);
    if (previous != nullptr) {
        std::fclose(previous);
    }
}

NormalFile::NormalFile(FilePath const& path, FilePath const& system_path, bool buffered_access)
    : File(true, true), file_path(path), system_file_path(system_path), buffered(buffered_access) {
    system_file_path.get_native_text(native_path);
    reset_open_state();
}

NormalFile::NormalFile(std::FILE*& adopted_handle, bool reading, bool writing, bool remove_on_close, FilePath const& path, bool buffered_access)
    : File(true, true),
      handle(std::exchange(adopted_handle, nullptr)),
      file_path(path),
      system_file_path(path),
      opened_for_reading(reading),
      opened_for_writing(writing),
      buffered(buffered_access),
      delete_on_close(remove_on_close) {
    if (handle != nullptr && !buffered_access) {
        std::setbuf(handle, nullptr);
    }
    system_file_path.get_native_text(native_path);
}

NormalFile::~NormalFile() {
    if (handle != nullptr) {
        auto* closed = std::exchange(handle, nullptr);
        reset_open_state();
        std::fclose(closed);
    }
    if (delete_on_close && File::path_exists(file_path)) {
        remove();
        for (std::uint32_t attempt = 1; attempt < 10; ++attempt) {
            if (File::path_exists(file_path)) {
                System::sleep(attempt * 100);
            }
            if (!File::path_exists(file_path)) {
                break;
            }
            remove();
        }
    }
    if (auto* remaining = std::exchange(handle, nullptr)) {
        std::fclose(remaining);
    }
}

FilePath const& NormalFile::path() const {
    return file_path;
}

void NormalFile::set_path(FilePath const& path) {
    file_path.assign(path);
}

std::int64_t NormalFile::size() {
    if (handle == nullptr) {
        return System::file_size(system_file_path);
    }
    auto const position = tell();
    seek(0, SeekOrigin::end);
    auto const end = tell();
    seek(position, SeekOrigin::begin);
    read_since_seek = false;
    written_since_flush = false;
    return end;
}

bool NormalFile::get_modification_time(DateTime& time) const {
    return System::get_modification_time(system_file_path, time);
}

bool NormalFile::open_for_reading() {
    close_open_handle();
    adopt_opened_handle(std::fopen(native_path.c_str(), "rb"));
    if (handle == nullptr) {
        System::set_last_error_from_errno();
        return handle != nullptr;
    }
    opened_for_reading = true;
    if (!buffered) {
        std::setbuf(handle, nullptr);
    }
    return handle != nullptr;
}

std::size_t NormalFile::read(void* buffer, std::size_t size, std::size_t count) {
    if (handle == nullptr || size == 0 || count == 0) {
        return 0;
    }
    if (written_since_flush) {
        std::fflush(handle);
        written_since_flush = false;
    }
    auto const items = std::fread(buffer, size, count, handle);
    read_since_seek = true;
    if (items == count) {
        return count;
    }
    if (end_of_file()) {
        System::set_last_error("Reading past end of file");
    } else {
        System::set_last_error_from_errno();
    }
    return items;
}

bool NormalFile::seek(std::int64_t offset, SeekOrigin origin) {
    if (handle == nullptr) {
        return false;
    }
    read_since_seek = false;
    written_since_flush = false;
#if defined(_WIN32)
    return _fseeki64(handle, offset, static_cast<int>(origin)) == 0;
#else
    return fseeko(handle, offset, static_cast<int>(origin)) == 0;
#endif
}

std::int64_t NormalFile::tell() const {
    if (handle == nullptr) {
        return -1;
    }
#if defined(_WIN32)
    return _ftelli64(handle);
#else
    return ftello(handle);
#endif
}

bool NormalFile::end_of_file() const {
    return handle != nullptr && std::feof(handle) != 0;
}

bool NormalFile::has_error() const {
    return handle != nullptr && std::ferror(handle) != 0;
}

bool NormalFile::is_opened_for_reading() const {
    return opened_for_reading;
}

bool NormalFile::close() {
    if (handle == nullptr) {
        return false;
    }
    auto* closed = std::exchange(handle, nullptr);
    reset_open_state();
    return std::fclose(closed) == 0;
}

bool NormalFile::exists() const {
    return System::path_exists(system_file_path);
}

void NormalFile::flush() {
    if (handle == nullptr) {
        return;
    }
    std::fflush(handle);
    written_since_flush = false;
}

IntrusivePointer<File> NormalFile::clone() const {
    return IntrusivePointer<File>{new NormalFile(file_path, system_file_path, buffered)};
}

bool NormalFile::remove() {
    return System::remove_file(system_file_path);
}

bool NormalFile::open_for_writing() {
    close_open_handle();
    adopt_opened_handle(std::fopen(native_path.c_str(), "wb"));
    if (handle == nullptr) {
        System::set_last_error_from_errno();
        report_write_failure();
        return handle != nullptr;
    }
    opened_for_writing = true;
    if (!buffered) {
        std::setbuf(handle, nullptr);
    }
    return handle != nullptr;
}

bool NormalFile::open_for_reading_and_writing(bool truncate) {
    close_open_handle();
    adopt_opened_handle(std::fopen(native_path.c_str(), truncate ? "w+b" : "r+b"));
    if (handle == nullptr) {
        System::set_last_error_from_errno();
        report_write_failure();
        return handle != nullptr;
    }
    opened_for_reading = true;
    opened_for_writing = true;
    if (!buffered) {
        std::setbuf(handle, nullptr);
    }
    return handle != nullptr;
}

bool NormalFile::is_opened_for_writing() const {
    return opened_for_writing;
}

bool NormalFile::is_opened_for_reading_and_writing() const {
    return opened_for_reading && opened_for_writing;
}

std::size_t NormalFile::write(void const* buffer, std::size_t size, std::size_t count) {
    if (handle == nullptr) {
        System::set_last_error("file is not opened");
        return 0;
    }
    if (size == 0 || count == 0) {
        return 0;
    }
    if (read_since_seek) {
        auto const position = tell();
        seek(0, SeekOrigin::begin);
        seek(position, SeekOrigin::begin);
        read_since_seek = false;
    }
    auto const items = std::fwrite(buffer, size, count, handle);
    written_since_flush = true;
    if (items == count) {
        return count;
    }
    System::set_last_error_from_errno();
    return items;
}

void NormalFile::report_write_failure() const {
    std::string const message = System::take_last_error();
    auto const permission = System::get_file_permission(file_path);
    if (!permission.failed && !permission.writable && permission.exists) {
        System::set_last_error("No Write Permission");
        return;
    }
    System::set_last_error(message.c_str());
}

}
