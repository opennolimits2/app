#include "engine/jpeg.hpp"

#include "engine/file.hpp"
#include "engine/jpeg_reader.hpp"
#include "engine/jpeg_writer.hpp"

#include <csetjmp>
#include <memory>

namespace engine {

namespace {

void exit_with_error(j_common_ptr decompress) {
    auto* const error = reinterpret_cast<JPEGErrorManager*>(decompress->err);
    error->manager.format_message(decompress, error->message.data());
    jpeg_destroy(decompress);
    std::longjmp(error->jump_buffer, 1);
}

}

JPEGWriter::JPEGWriter() : state(std::make_unique<JPEGCompressionState>()) {
    state->error.message[0] = 0;
    state->compress.err = jpeg_std_error(&state->error.manager);
    state->error.manager.error_exit = &exit_with_error;
}

JPEGReader::JPEGReader() : state(std::make_unique<JPEGDecompressionState>()) {
    state->error.message[0] = 0;
    state->decompress.err = jpeg_std_error(&state->error.manager);
    state->error.manager.error_exit = &exit_with_error;
}

}
