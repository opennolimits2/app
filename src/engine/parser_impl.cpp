#include "engine/parser_impl.hpp"

#include "engine/ast_object_list.hpp"
#include "engine/ast_stmt_list.hpp"
#include "engine/bison_grammar.hpp"
#include "engine/pixel_processor.hpp"
#include "engine/pixel_processor_scanner.hpp"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>

namespace engine::pixelprocessor {
char const* ParserImpl::type_name(std::int32_t width) {
    switch (width) {
    case 1:
        return "float";
    case 2:
        return "float2";
    case 3:
        return "float3";
    case 4:
        return "float4";
    default:
        return "error";
    }
}

void ParserImpl::report_type_mismatch(std::int32_t line, char const* what, std::int32_t first, std::int32_t second) {
    std::string message(what);
    message.append(": types not compatible: ");
    message.append(type_name(first));
    message.append(" and ");
    message.append(type_name(second));
    report_error(line, message.c_str());
}

void ParserImpl::report_unsupported_parameters(std::int32_t line, char const* what) {
    std::string message(what);
    message.append("(): param combination not supported");
    report_error(line, message.c_str());
}

namespace {
constexpr std::int32_t FULL_COMPONENT_MASK = 0xf;
}

ParserImpl::~ParserImpl() = default;

PixelProcessorScanner* ParserImpl::scanner() const {
    return scanner_object.get();
}

void ParserImpl::report_error(std::int32_t line, char const* message) {
    lowlevelshader::parser::ParserLocation const location = {.line = line, .source_index = source_index};
    record_error(&location, message);
}

void ParserImpl::set_statements(AstStmt* statements) {
    if (objects != nullptr) {
        objects->statements = statements;
    }
}

std::int32_t ParserImpl::full_mask() const {
    return FULL_COMPONENT_MASK;
}

std::int32_t ParserImpl::parse_mask(std::int32_t line, char const* text) {
    auto const length = std::strlen(text);
    auto invalid = length - 1 > 3;
    std::int32_t mask = 0;
    if (!invalid) {
        for (std::size_t index = 0; index < length; ++index) {
            std::int32_t bit = 0;
            switch (text[index]) {
            case 'x':
            case 'r':
                bit = 1;
                break;
            case 'y':
            case 'g':
                bit = 2;
                break;
            case 'z':
            case 'b':
                bit = 4;
                break;
            case 'w':
            case 'a':
                bit = 8;
                break;
            default:
                break;
            }
            if (bit == 0 || (mask & ~(bit - 1) & FULL_COMPONENT_MASK) != 0) {
                invalid = true;
            }
            mask |= bit;
        }
    }
    if (!invalid) {
        return mask;
    }
    lowlevelshader::parser::ParserLocation const location = {.line = line, .source_index = source_index};
    SimpleStringParser::report_error(&location, "Invalid mask '%s'", text);
    return 0;
}

AstStmtList* ParserImpl::add_statement(AstStmtList* list, AstStmt* statement) {
    if (list == nullptr || statement == nullptr) {
        return list;
    }
    list->statements.push_back(statement);
    return list;
}

AstParamList* ParserImpl::add_parameter(AstParamList* list, AstExpr* parameter) {
    if (list == nullptr || parameter == nullptr) {
        return list;
    }
    list->parameters.push_back(parameter);
    return list;
}
}
