#include "engine/nlvm/nlvm_import_statement.hpp"

#include "engine/file_path.hpp"
#include "engine/nlvm/compiler.hpp"
#include "engine/nlvm/nlvm_compiler.hpp"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <new>
#include <string>
#include <vector>

namespace engine::nlvm {

namespace {

constexpr char CLASS_NAME_SEPARATOR = '/';

}

ImportStmt::ImportStmt(SourceLocation const& location, Symbol* import_name, std::uint8_t wildcard_import)
    : ASTObjectWithLocation(location), name(IntrusivePointer<Symbol>::retained(import_name)), wildcard(wildcard_import) {}

ImportStmt::~ImportStmt() = default;

void ImportStmt::split_text(std::string const& text, char delimiter, std::vector<std::string>* parts) {
    std::string current;
    parts->clear();
    std::int32_t longest = 0;
    std::int32_t run = 0;
    std::size_t segments = 1;
    for (auto const character : text) {
        auto const candidate = run > longest ? run : longest;
        if (character == delimiter) {
            longest = candidate;
            run = 0;
            ++segments;
        } else {
            ++run;
        }
    }
    current.reserve(static_cast<std::size_t>(static_cast<std::int64_t>(run > longest ? run : longest)));
    parts->reserve(segments);
    for (auto const character : text) {
        if (character == delimiter) {
            parts->push_back(current);
            current.clear();
        } else {
            current.push_back(character);
        }
    }
    if (current.empty()) {
        return;
    }
    parts->emplace_back();
    parts->back().swap(current);
}

bool ImportStmt::qualify_class_name(Symbol const* name_symbol, std::string* qualified) {
    std::vector<std::string> parts;
    split_text(name_symbol->name, CLASS_NAME_SEPARATOR, &parts);
    if (parts.empty()) {
        return false;
    }
    auto const part_count = parts.size();
    auto const component_count = components.size();
    if (wildcard != 0) {
        auto const compared = part_count - 1;
        if (component_count < compared) {
            return false;
        }
        for (std::size_t index = 0; index < compared; ++index) {
            if (parts[index] != components[component_count - compared + index]) {
                return false;
            }
        }
        qualified->clear();
        for (auto const& component : components) {
            qualified->append(component);
            qualified->push_back(CLASS_NAME_SEPARATOR);
        }
        qualified->append(parts.back());
        return true;
    }
    if (component_count < part_count) {
        return false;
    }
    for (std::size_t index = 0; index < part_count; ++index) {
        if (parts[index] != components[component_count - part_count + index]) {
            return false;
        }
    }
    qualified->clear();
    for (std::size_t index = 0; index < component_count; ++index) {
        if (index != 0) {
            qualified->push_back(CLASS_NAME_SEPARATOR);
        }
        qualified->append(components[index]);
    }
    return true;
}

bool ImportStmt::check_import(Compiler* compiler) {
    auto const& location = this->location;
    split_text(name->name, '.', &components);
    auto const component_count = components.size();
    if (component_count == 1) {
        if (wildcard == 0) {
            compiler->add_error(CompilerMessageCode::syntax_error_with_text, "'.' expected", location);
            return false;
        }
    } else if (component_count == 0) {
        compiler->add_error(CompilerMessageCode::syntax_error, nullptr, location);
        return false;
    }
    FilePath path;
    for (auto const& component : components) {
        path.append_component(component.c_str());
    }
    if (wildcard != 0) {
        if (compiler->check_import_package(&path, ImportCheck::contains_classes)) {
            return true;
        }
    } else {
        FilePath class_path;
        ClassSourcePath state;
        auto const class_name = std::string(path.text.c_str());
        auto const found = compiler->check_import_class(class_name, &class_path, &state);
        if (found) {
            return true;
        }
    }
    compiler->add_error(wildcard != 0 ? CompilerMessageCode::not_a_package : CompilerMessageCode::not_a_class, name->name.c_str(),
                        location);
    return false;
}

}
