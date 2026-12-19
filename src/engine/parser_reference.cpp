#include "engine/parser_reference.hpp"

#include "engine/ast_object_list.hpp"
#include "engine/file_path.hpp"
#include "engine/parser_impl.hpp"
#include "engine/parser_interface.hpp"
#include "engine/pixel_processor.hpp"
#include "engine/pixel_processor_scanner.hpp"

#include <memory>
#include <string>

namespace engine::pixelprocessor {
std::string const& ParserReference::error_message() const {
    return object->error_message;
}

bool ParserReference::parse(JobState& job, char const* text, Program& program) {
    auto* const parser = object.get();
    AstObjectList list;
    parser->objects = &list;
    parser->job = &job;
    parser->scanner_object = std::make_unique<PixelProcessorScanner>();
    parser->scanner_object->parser = parser;
    {
        FilePath const empty_path;
        parser->begin_input(text, empty_path);
    }
    auto const parse_result = parser->parse_grammar();
    parser->end_input();
    parser->scanner_object.reset();
    if (parser->has_error) {
        list.statements = nullptr;
        list.objects.clear();
    }
    parser->objects = nullptr;
    parser->job = nullptr;
    auto result = false;
    if (parse_result == BisonResult::accepted && !parser->has_error) {
        result = list.compile_pixel_program(parser, &program);
    }
    return result;
}
}
