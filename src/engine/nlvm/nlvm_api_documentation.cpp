#include "engine/nlvm/api_documentation_generator.hpp"

#include "engine/allege.hpp"
#include "engine/directory_creation.hpp"
#include "engine/file.hpp"
#include "engine/file_find.hpp"
#include "engine/file_system.hpp"
#include "engine/html_element.hpp"
#include "engine/job_state.hpp"
#include "engine/nlvm/class_file.hpp"
#include "engine/nlvm/class_name_less.hpp"
#include "engine/nlvm/constructor_descriptor_less.hpp"
#include "engine/nlvm/field_info.hpp"
#include "engine/nlvm/field_name_less.hpp"
#include "engine/nlvm/method_name_less.hpp"
#include "engine/nlvm/nlvm_api_documentation.hpp"
#include "engine/nlvm/nlvm_references.hpp"
#include "engine/string_tools.hpp"
#include "engine/system.hpp"
#include "engine/zipfile/zip_file.hpp"
#include "engine/nlvm/class_name.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <string>
#include <utility>
#include <vector>

namespace engine::nlvm {

namespace {

constexpr std::size_t SUMMARY_TEXT = 1;
constexpr std::size_t DESCRIPTION_TEXT = 2;
constexpr std::size_t RETURN_TEXT = 3;
constexpr std::size_t SINCE_TEXT = 4;
constexpr std::uint32_t public_modifier = 0x1;
constexpr std::uint32_t private_modifier = 0x2;
constexpr std::uint32_t protected_modifier = 0x4;
constexpr std::uint32_t static_modifier = 0x8;
constexpr std::uint32_t final_modifier = 0x10;
constexpr std::uint32_t abstract_modifier = 0x400;
constexpr std::uint32_t VISIBLE_MODIFIERS = public_modifier | protected_modifier;
constexpr std::int32_t MINIMUM_PACKAGE_COMPONENTS = 2;

void write_escaped(File* file, char const* text, bool convert_line_breaks) {
    std::string escaped;
    escape_html_text(text, escaped, convert_line_breaks);
    file->write_string(escaped, false);
}

void write_number(File* file, std::int32_t number) {
    std::array<char, 0x100> buffer;
    std::snprintf(buffer.data(), buffer.size(), "%d", number);
    file->write_text(buffer.data(), false);
}

void write_dotted(File* file, std::string& text) {
    slashes_to_dots(text);
    file->write_string(text, false);
}

}

void ApiDocumentationGenerator::apply_path_template(FilePath const& path, std::string& text) const {
    std::string replacement;
    FilePath relative;
    FilePath directory_path = path;
    if (directory_path.component_count() >= MINIMUM_PACKAGE_COMPONENTS) {
        directory_path.reduce_to_directory();
    }
    if (directory.make_relative(directory_path, relative, true)) {
        std::string escaped;
        escape_html_text(relative.text.c_str(), escaped, false);
        replacement = std::move(escaped);
    }
    replace_all("${PATH}", replacement.c_str(), text);
}

void collect_class_names(FilePath const& directory, std::vector<std::string>& names) {
    std::vector<std::string> nested_names;
    FilePath prefix;
    names.clear();
    auto entries = find_files(directory, "*", false);
    for (auto const* entry = entries.get(); entry != nullptr; entry = entry->next.get()) {
        if (entry->type != FileFindType::directory) {
            continue;
        }
        FilePath directory;
        directory.text = entry->path;
        collect_class_names(directory, nested_names);
        for (auto const& nested_name : nested_names) {
            prefix.assign_string(entry->name);
            prefix.append_component(nested_name.c_str());
            names.push_back(prefix.text);
        }
    }
    entries = find_files(directory, "*.nlvm", false);
    for (auto const* entry = entries.get(); entry != nullptr; entry = entry->next.get()) {
        if (entry->type == FileFindType::directory) {
            continue;
        }
        prefix.assign_string(entry->name);
        prefix.remove_extension();
        names.push_back(prefix.text);
    }
}

void write_javadoc(File* file, MethodExtras const* extras, bool indented) {
    auto const& summary = extras->texts[SUMMARY_TEXT];
    auto const& description = extras->texts[DESCRIPTION_TEXT];
    if (summary.empty() && description.empty()) {
        return;
    }
    if (indented) {
        file->write_text("  ", false);
    }
    file->write_text("/**\n", false);
    if (!summary.empty()) {
        if (indented) {
            file->write_text("  ", false);
        }
        file->write_text(" * ", false);
        file->write_string(summary, false);
        file->write_text("\n", false);
    }
    if (!description.empty()) {
        if (indented) {
            file->write_text("  ", false);
            file->write_text(" *\n", false);
            file->write_text("  ", false);
        } else {
            file->write_text(" *\n", false);
        }
        file->write_text(" * ", false);
        file->write_string(description, false);
        file->write_text("\n", false);
    }
    for (auto const& parameter : extras->pairs) {
        if (indented) {
            file->write_text("  ", false);
        }
        file->write_text(" * @param ", false);
        file->write_string(parameter.first, false);
        file->write_text(" ", false);
        file->write_string(parameter.second, false);
        file->write_text("\n", false);
    }
    auto const& return_description = extras->texts[RETURN_TEXT];
    if (!return_description.empty()) {
        if (indented) {
            file->write_text("  ", false);
        }
        file->write_text(" * @return ", false);
        file->write_string(return_description, false);
        file->write_text("\n", false);
    }
    if (indented) {
        file->write_text("  ", false);
    }
    file->write_text(" */\n", false);
}

void ApiDocumentationGenerator::write_field_stub(File* file, void const*, FieldInfo const* field) {
    if ((field->modifiers & VISIBLE_MODIFIERS) == 0) {
        return;
    }
    write_javadoc(file, &field->extras, true);
    file->write_text((field->modifiers & public_modifier) != 0 ? "  public " : (field->modifiers & protected_modifier) != 0 ? "  protected " : "  ",
                     false);
    if ((field->modifiers & final_modifier) != 0) {
        file->write_text("final ", false);
    }
    if ((field->modifiers & static_modifier) != 0) {
        file->write_text("static ", false);
    }
    auto type = readable_type_name(std::string(field->descriptor).c_str());
    write_dotted(file, type);
    file->write_text(" ", false);
    file->write_string(field->name, false);
    file->write_text(";\n\n", false);
}

void ApiDocumentationGenerator::write_method_stub(File* file, ClassFile const* class_file, MethodInfo const* method) {
    std::string return_type;
    if ((method->modifiers & VISIBLE_MODIFIERS) == 0) {
        return;
    }
    auto has_body = !class_file->is_interface;
    write_javadoc(file, &method->extras, true);
    file->write_text((method->modifiers & public_modifier) != 0 ? "  public " : (method->modifiers & protected_modifier) != 0 ? "  protected " : "  ",
                     false);
    if ((method->modifiers & final_modifier) != 0) {
        file->write_text("final ", false);
    }
    if ((method->modifiers & static_modifier) != 0) {
        file->write_text("static ", false);
    }
    if ((method->modifiers & abstract_modifier) != 0) {
        file->write_text("abstract ", false);
        has_body = false;
    }
    if (method->name == "<init>") {
        FilePath path;
        path.text = class_file->name;
        path.get_file_name(path.text);
        return_type = path.text;
        write_escaped(file, return_type.c_str(), false);
    } else {
        std::string raw_type;
        split_return_type(method->descriptor, return_type, raw_type);
        write_escaped(file, return_type.c_str(), false);
        file->write_text(" ", false);
        write_escaped(file, method->name.c_str(), false);
    }
    file->write_text("(", false);
    std::vector<char> types;
    std::vector<std::string> class_names;
    auto const is_static = (method->modifiers & static_modifier) != 0;
    parse_method_signature(is_static ? 0 : 1, method->descriptor.c_str(), &types, &class_names, nullptr);
    auto const count = static_cast<std::int32_t>(class_names.size());
    auto const first = is_static ? 0 : 1;
    if (first < count) {
        auto const parameter_offset = is_static ? 0 : -1;
        for (std::int64_t index = first; index != static_cast<std::int64_t>(static_cast<std::uint32_t>(count)); ++index) {
            write_escaped(file, class_names[static_cast<std::size_t>(index)].c_str(), false);
            auto const parameter = static_cast<std::int32_t>(parameter_offset + index);
            if (parameter < 0 || parameter >= static_cast<std::int32_t>(method->parameter_types.size())) {
                continue;
            }
            file->write_text(" ", false);
            auto const slot = static_cast<std::uint32_t>(parameter);
            ASSERT_VECTOR_INDEX(slot, method->parameter_types.size());
            write_escaped(file, method->parameter_types[slot].c_str(), false);
            if (index + 1 < count) {
                file->write_text(", ", false);
            }
        }
    }
    file->write_text(")", false);
    file->write_text(has_body ? " {\n  }\n\n" : ";\n\n", false);
}

void write_class_link(File* file, FilePath const* output_directory, std::string const* class_name, std::string const* type_name) {
    FilePath first_directory;
    FilePath second_directory;
    std::string type;
    type = *type_name;
    std::int32_t dimensions = 0;
    while (ends_with(type, "[]")) {
        type.pop_back();
        type.pop_back();
        ++dimensions;
    }
    FilePath type_path;
    type_path.text = type;
    FilePath class_path;
    class_path.text = *class_name;
    auto in_language_package = false;
    if (type_path.component_count() == 3) {
        type_path.get_components(0, 2, first_directory.text);
        in_language_package = first_directory.text == "nlvm/lang";
    }
    class_path.append(".html");
    type_path.append(".html");
    first_directory = class_path;
    first_directory.reduce_to_directory();
    second_directory = type_path;
    second_directory.reduce_to_directory();
    auto const same_directory = first_directory.text == second_directory.text;
    file->write_text("<a href=\"", false);
    if (same_directory) {
        type_path.get_file_name(first_directory.text);
        type = first_directory.text;
        write_escaped(file, type.c_str(), false);
    } else {
        first_directory = *output_directory;
        first_directory.append_path(class_path);
        first_directory.reduce_to_directory();
        second_directory = *output_directory;
        second_directory.append_path(type_path);
        if (second_directory.make_relative(first_directory, second_directory, true)) {
            type = second_directory.text;
            write_escaped(file, type.c_str(), false);
        }
    }
    file->write_text("\">", false);
    if (same_directory || in_language_package) {
        type_path.get_file_name(first_directory.text);
        first_directory.remove_extension();
        type = first_directory.text;
        write_escaped(file, type.c_str(), false);
    } else {
        first_directory = type_path;
        first_directory.remove_extension();
        type = first_directory.text;
        slashes_to_dots(type);
        write_escaped(file, type.c_str(), false);
    }
    file->write_text("</a>", false);
    for (; dimensions != 0; --dimensions) {
        file->write_text("[]", false);
    }
}

void MethodExtras::write_since_and_deprecated(File* file) const {
    if (!texts[SINCE_TEXT].empty()) {
        file->write_text("<p><b>Since:</b><br>&nbsp;&nbsp;&nbsp;&nbsp;", false);
        write_escaped(file, texts[SINCE_TEXT].c_str(), false);
        file->write_text("</p>", false);
    }
    if (has_flag(flags, ApiDocumentationFlag::deprecation_mask)) {
        file->write_text("<p><b>Note: Deprecated</b>&nbsp;&nbsp;<i>", false);
        write_escaped(file, texts[5].c_str(), false);
        file->write_text("</i>", false);
        file->write_text("</p>", false);
    }
}

void write_type_link(File* file, std::string const* descriptor, std::string const* type, FilePath const* output_directory,
                     std::string const* class_name) {
    if (descriptor->find('L') == std::string::npos) {
        file->write_text("<tt>", false);
        write_escaped(file, type->c_str(), false);
        file->write_text("</tt>", false);
        return;
    }
    std::string slashed = *type;
    std::ranges::replace(slashed, '.', '/');
    write_class_link(file, output_directory, class_name, &slashed);
}

void MethodInfo::write_method_parameters(File* file, ClassFile const* documented_class, FilePath const* output_directory) const {
    file->write_text("(", false);
    std::vector<std::string> descriptors;
    std::vector<std::string> class_names;
    auto const is_static = (modifiers & static_modifier) != 0;
    parse_method_signature(is_static ? 0 : 1, descriptor.c_str(), nullptr, &class_names, &descriptors);
    auto const count = static_cast<std::int32_t>(class_names.size());
    auto const first = is_static ? 0 : 1;
    if (first < count) {
        auto const parameter_offset = is_static ? 0 : -1;
        for (std::int64_t index = first; index != static_cast<std::int64_t>(static_cast<std::uint32_t>(count)); ++index) {
            write_type_link(file, &descriptors[static_cast<std::size_t>(index)], &class_names[static_cast<std::size_t>(index)], output_directory,
                            &documented_class->name);
            auto const parameter = static_cast<std::int32_t>(parameter_offset + index);
            if (parameter >= 0 && parameter < static_cast<std::int32_t>(parameter_types.size())) {
                file->write_text(" ", false);
                auto const slot = static_cast<std::uint32_t>(parameter);
                ASSERT_VECTOR_INDEX(slot, parameter_types.size());
                write_escaped(file, parameter_types[slot].c_str(), false);
            }
            if (index < static_cast<std::int32_t>(count - 1)) {
                file->write_text(", ", false);
            }
        }
    }
    file->write_text(")", false);
}

void ApiDocumentationGenerator::write_field_html(File* file, ClassFile const* class_file, FieldInfo const* field, bool summary, std::int32_t index,
                                                 std::uint64_t, FilePath const* output_directory) {
    FilePath unused_path;
    std::string type;
    if (summary) {
        file->write_text("  <td>\n", false);
        if ((field->modifiers & protected_modifier) != 0) {
            file->write_text("<tt>protected</tt> ", false);
        }
        if ((field->modifiers & static_modifier) != 0) {
            file->write_text("<tt>static</tt> ", false);
        }
        if ((field->modifiers & final_modifier) != 0) {
            file->write_text("<tt>final</tt> ", false);
        }
        type = readable_type_name(field->descriptor.c_str());
        write_type_link(file, &field->descriptor, &type, output_directory, &class_file->name);
        file->write_text(" ", false);
        file->write_text("  </td>\n", false);
        file->write_text("  <td>\n", false);
        file->write_text("<a href=\"#target", false);
        write_number(file, index);
        file->write_text("\">", false);
        write_escaped(file, field->name.c_str(), false);
        file->write_text("</a>", false);
        auto const& summary_description = field->extras.texts[SUMMARY_TEXT];
        if (!summary_description.empty()) {
            file->write_text("<br>", false);
            write_escaped(file, summary_description.c_str(), false);
        }
        file->write_text("  </td>\n", false);
        return;
    }
    file->write_text("<a name=\"target", false);
    write_number(file, index);
    file->write_text("\"></a>", false);
    file->write_text("<h3>\n", false);
    write_escaped(file, field->name.c_str(), false);
    file->write_text("</h3>\n", false);
    if ((field->modifiers & public_modifier) != 0) {
        file->write_text("<tt>public</tt> ", false);
    } else if ((field->modifiers & protected_modifier) != 0) {
        file->write_text("<tt>protected</tt> ", false);
    }
    if ((field->modifiers & static_modifier) != 0) {
        file->write_text("<tt>static</tt> ", false);
    }
    if ((field->modifiers & final_modifier) != 0) {
        file->write_text("<tt>final</tt> ", false);
    }
    type = readable_type_name(field->descriptor.c_str());
    write_type_link(file, &field->descriptor, &type, output_directory, &class_file->name);
    file->write_text(" ", false);
    write_escaped(file, field->name.c_str(), false);
    file->write_text("<br>", false);
    auto const& summary_description = field->extras.texts[SUMMARY_TEXT];
    if (!summary_description.empty()) {
        file->write_text("<br>", false);
        write_escaped(file, summary_description.c_str(), false);
        file->write_text("<br>", false);
    }
    auto const& detail_description = field->extras.texts[DESCRIPTION_TEXT];
    if (!detail_description.empty()) {
        file->write_text("<br>", false);
        write_escaped(file, detail_description.c_str(), true);
        file->write_text("<br>", false);
    }
    file->write_text("<br>\n", false);
}

void ApiDocumentationGenerator::write_method_html(File* file, ClassFile const* class_file, MethodInfo const* method, bool summary, std::int32_t index,
                                                  std::uint64_t, FilePath const* output_directory) {
    FilePath class_path;
    std::string type;
    std::string raw_type;
    auto const is_constructor = method->name == "<init>";
    auto const& summary_description = method->extras.texts[SUMMARY_TEXT];
    if (summary) {
        if (is_constructor) {
            file->write_text("  <td>\n", false);
            file->write_text("<a href=\"#target", false);
            write_number(file, index);
            file->write_text("\">", false);
            class_path.assign_string(class_file->name);
            class_path.get_file_name(class_path.text);
            type = class_path.text;
            write_escaped(file, type.c_str(), false);
            file->write_text("</a>", false);
            method->write_method_parameters(file, class_file, output_directory);
            if (!summary_description.empty()) {
                file->write_text("<br>&nbsp;&nbsp;&nbsp;&nbsp;", false);
                write_escaped(file, summary_description.c_str(), false);
            }
            file->write_text("  </td>\n", false);
            return;
        }
        file->write_text("  <td>\n", false);
        if ((method->modifiers & static_modifier) != 0) {
            file->write_text("<tt>static</tt> ", false);
        }
        split_return_type(method->descriptor, type, raw_type);
        write_type_link(file, &raw_type, &type, output_directory, &class_file->name);
        file->write_text("  </td>\n", false);
        file->write_text("  <td>\n", false);
        file->write_text("<a href=\"#target", false);
        write_number(file, index);
        file->write_text("\">", false);
        write_escaped(file, method->name.c_str(), false);
        file->write_text("</a>", false);
        method->write_method_parameters(file, class_file, output_directory);
        if (!summary_description.empty()) {
            file->write_text("<br>&nbsp;&nbsp;", false);
            write_escaped(file, summary_description.c_str(), false);
        }
        file->write_text("  </td>\n", false);
        return;
    }
    file->write_text("<a name=\"target", false);
    write_number(file, index);
    file->write_text("\"></a>", false);
    auto const* name = &method->name;
    if (is_constructor) {
        class_path.assign_string(class_file->name);
        name = &class_path.text;
        class_path.get_file_name(class_path.text);
    }
    type = *name;
    file->write_text("<h3>\n", false);
    write_escaped(file, type.c_str(), false);
    file->write_text("</h3>\n", false);
    file->write_text("<p>", false);
    if ((method->modifiers & public_modifier) != 0) {
        file->write_text("<tt>public</tt> ", false);
    } else if ((method->modifiers & protected_modifier) != 0) {
        file->write_text("<tt>protected</tt> ", false);
    }
    if ((method->modifiers & abstract_modifier) != 0) {
        file->write_text("<tt>abstract</tt> ", false);
    }
    if ((method->modifiers & static_modifier) != 0) {
        file->write_text("<tt>static</tt> ", false);
    }
    if ((method->modifiers & final_modifier) != 0) {
        file->write_text("<tt>final</tt> ", false);
    }
    if (is_constructor) {
        class_path.assign_string(class_file->name);
        name = &class_path.text;
        class_path.get_file_name(class_path.text);
    } else {
        split_return_type(method->descriptor, type, raw_type);
        write_type_link(file, &raw_type, &type, output_directory, &class_file->name);
        file->write_text(" ", false);
        name = &method->name;
    }
    type = *name;
    write_escaped(file, type.c_str(), false);
    method->write_method_parameters(file, class_file, output_directory);
    file->write_text("</p>", false);
    if (!summary_description.empty()) {
        file->write_text("<p>", false);
        write_escaped(file, summary_description.c_str(), false);
        file->write_text("</p>", false);
    }
    auto const& detail_description = method->extras.texts[DESCRIPTION_TEXT];
    if (!detail_description.empty()) {
        file->write_text("<p>", false);
        write_escaped(file, detail_description.c_str(), true);
        file->write_text("</p>", false);
    }
    if (!method->extras.pairs.empty()) {
        file->write_text("<p><b>Parameters:</b></p><table border=\"0\" cellpadding=\"2\" cellspacing=\"0\">", false);
        for (auto const& parameter : method->extras.pairs) {
            if (parameter.first.empty()) {
                continue;
            }
            file->write_text("<tr><td width=\"20\"></td><td width=\"10\" valign=\"top\"><tt>", false);
            write_escaped(file, parameter.first.c_str(), false);
            file->write_text("</tt></td><td width=\"1%\" valign=\"top\">&nbsp;-&nbsp;</td><td valign=\"top\">", false);
            write_escaped(file, parameter.second.c_str(), false);
            file->write_text("</td></tr>", false);
        }
        file->write_text("</table>", false);
    }
    auto const& return_description = method->extras.texts[RETURN_TEXT];
    if (!return_description.empty()) {
        file->write_text("<p><b>Returns:</b><br>&nbsp;&nbsp;&nbsp;&nbsp;", false);
        write_escaped(file, return_description.c_str(), false);
        file->write_text("</p>", false);
    }
    method->extras.write_since_and_deprecated(file);
    file->write_text("\n", false);
}

void ApiDocumentationGenerator::write_index(std::vector<std::string> const& names) {
    FilePath index_path = output_directory;
    index_path.append_component("index.html");
    std::vector<std::string> sorted_names = names;
    std::sort(sorted_names.begin(), sorted_names.end(), ClassNameLess{});
    auto const file = open_normal_file(index_path);
    if (file == nullptr) {
        return;
    }
    if (!file->open_for_writing()) {
        return;
    }
    std::string text;
    zipfile::convert_utf8_to_latin1(header.c_str(), text);
    replace_all("${TITLE}", "Scripting API Class Overview", text);
    apply_path_template(index_path, text);
    file->write_string(text, false);
    file->write_text("<hr>\n<h2>Class Overview</h2>\n", false);
    std::string entry;
    for (auto const& name : sorted_names) {
        file->write_text("<a href=\"", false);
        entry = name;
        entry.append(".html");
        write_escaped(file.get(), entry.c_str(), false);
        file->write_text("\">", false);
        entry = name;
        slashes_to_dots(entry);
        write_escaped(file.get(), entry.c_str(), false);
        file->write_text("</a><br>\n", false);
    }
    std::string closing;
    zipfile::convert_utf8_to_latin1(footer.c_str(), closing);
    apply_path_template(index_path, closing);
    file->write_string(closing, false);
    file->close();
}

bool ApiDocumentationGenerator::generate_class_documentation(JobState& job, ClassFile* class_file) {
    std::string title;
    std::string text;
    FilePath path_a;
    FilePath path_b;
    FilePath name_path;
    FilePath directory_path;
    std::vector<FieldInfo*> fields;
    std::vector<MethodInfo*> constructors;
    std::vector<MethodInfo*> methods;
    name_path.assign_string(class_file->name);
    auto const component_total = name_path.component_count();
    if (component_total >= MINIMUM_PACKAGE_COMPONENTS) {
        for (std::int32_t count = 1; count != component_total; ++count) {
            name_path.get_components(0, count, path_a.text);
            path_b.assign(output_directory);
            path_b.append_path(path_a);
            if (!stub_mode) {
                System::create_directory(path_b);
            } else {
                create_directory_recursive(job, path_b);
            }
        }
    }
    for (auto& field : class_file->fields) {
        if ((field.modifiers & private_modifier) != 0) {
            continue;
        }
        if ((static_cast<std::uint32_t>(field.modifiers) & VISIBLE_MODIFIERS) == 0) {
            continue;
        }
        if (!field.extras.has_documentation()) {
            continue;
        }
        fields.push_back(&field);
    }
    for (auto const& method : class_file->methods) {
        if ((method->modifiers & private_modifier) != 0) {
            continue;
        }
        if (method->name == "<clinit>" || (method->modifiers & VISIBLE_MODIFIERS) == 0) {
            continue;
        }
        if (!method->extras.has_documentation()) {
            continue;
        }
        if (method->name == "<init>") {
            constructors.push_back(method.get());
        } else {
            methods.push_back(method.get());
        }
    }
    std::sort(constructors.begin(), constructors.end(), ConstructorDescriptorLess{});
    std::sort(methods.begin(), methods.end(), MethodNameLess{});
    std::sort(fields.begin(), fields.end(), FieldNameLess{});
    directory_path = output_directory;
    directory_path.append_path(name_path);
    directory_path.reduce_to_directory();
    FilePath file_path = output_directory;
    file_path.append_path(name_path);
    auto const interface_count = static_cast<std::int32_t>(class_file->interface_names.size());
    if (stub_mode) {
        file_path.append(".nlvm");
        auto const file = open_normal_file(file_path);
        if (file == nullptr) {
            return false;
        }
        auto const opened = file->open_for_writing();
        if (!opened) {
            return false;
        }
        path_a.assign_string(class_file->name);
        path_a.reduce_to_directory();
        if (!path_a.text.empty()) {
            file->write_text("package ", false);
            path_a.get_text(text);
            slashes_to_dots(text);
            file->write_string(text, false);
            file->write_text(";\n\n", false);
        }
        write_javadoc(file.get(), &class_file->extras, false);
        if ((class_file->modifiers & public_modifier) != 0) {
            file->write_text("public ", false);
        }
        if ((class_file->modifiers & abstract_modifier) != 0 && !class_file->is_interface) {
            file->write_text("abstract ", false);
        }
        if ((class_file->modifiers & final_modifier) != 0) {
            file->write_text("final ", false);
        }
        file->write_text(!class_file->is_interface ? "class " : "interface ", false);
        path_a.assign_string(class_file->name);
        path_a.get_file_name(path_b.text);
        path_b.get_text(text);
        file->write_string(text, false);
        text = class_file->super_class_name;
        if (!text.empty() && (!class_file->is_interface || text != "nlvm/lang/Object")) {
            file->write_text(" extends ", false);
            write_dotted(file.get(), text);
        }
        if (interface_count != 0) {
            file->write_text(" implements ", false);
            if (interface_count >= 1) {
                for (std::int64_t index = 0; index != static_cast<std::int64_t>(static_cast<std::uint32_t>(interface_count)); ++index) {
                    auto const slot = static_cast<std::size_t>(index);
                    ASSERT_VECTOR_INDEX(slot, class_file->interface_names.size());
                    text = class_file->interface_names[slot];
                    write_dotted(file.get(), text);
                    if (index < static_cast<std::int32_t>(interface_count - 1)) {
                        file->write_text(", ", false);
                    }
                }
            }
        }
        file->write_text("\n{\n", false);
        for (auto* const field : fields) {
            write_field_stub(file.get(), nullptr, field);
        }
        for (auto* const constructor : constructors) {
            write_method_stub(file.get(), class_file, constructor);
        }
        for (auto* const method : methods) {
            write_method_stub(file.get(), class_file, method);
        }
        file->write_text("}\n", false);
        file->close();
        return opened;
    }
    file_path.append(".html");
    auto const file = open_normal_file(file_path);
    if (file == nullptr) {
        return false;
    }
    auto const opened = file->open_for_writing();
    if (!opened) {
        return false;
    }
    path_a.assign_string(class_file->name);
    path_a.get_file_name(path_b.text);
    path_b.get_text(text);
    title.assign("Scripting API - ");
    title.append(!class_file->is_interface ? "Class " : "Interface ");
    title.append(text);
    std::string converted;
    zipfile::convert_utf8_to_latin1(header.c_str(), converted);
    replace_all("${TITLE}", title.c_str(), converted);
    apply_path_template(file_path, converted);
    file->write_string(converted, false);
    file->write_text("  <a href=\"", false);
    path_a = output_directory;
    path_a.append_component("index.html");
    path_a.make_relative(directory_path, path_b, true);
    write_escaped(file.get(), path_b.text.c_str(), false);
    file->write_text("\">Class Overview</a><br>\n", false);
    file->write_text("  <hr>\n", false);
    file->write_text("  <h4>", false);
    path_a.assign_string(class_file->name);
    path_a.get_components(0, path_a.component_count() - 1, path_b.text);
    text = path_b.text;
    slashes_to_dots(text);
    write_escaped(file.get(), text.c_str(), false);
    file->write_text("  </h4>\n", false);
    file->write_text("  <h2>", false);
    file->write_text(!class_file->is_interface ? "Class " : "Interface ", false);
    path_a.assign_string(class_file->name);
    path_a.get_file_name(path_b.text);
    text = path_b.text;
    slashes_to_dots(text);
    write_escaped(file.get(), text.c_str(), false);
    file->write_text("</h2>\n", false);
    file->write_text("  <hr>\n", false);
    if ((class_file->modifiers & public_modifier) != 0) {
        file->write_text("<tt>public</tt> ", false);
    }
    if ((class_file->modifiers & abstract_modifier) != 0 && !class_file->is_interface) {
        file->write_text("<tt>abstract</tt> ", false);
    }
    if ((class_file->modifiers & final_modifier) != 0) {
        file->write_text("<tt>final</tt> ", false);
    }
    file->write_text(!class_file->is_interface ? "<tt>class</tt> " : "<tt>interface</tt> ", false);
    path_a.assign_string(class_file->name);
    path_a.get_file_name(path_b.text);
    text = path_b.text;
    slashes_to_dots(text);
    write_escaped(file.get(), text.c_str(), false);
    file->write_text("<br>\n", false);
    auto const& super_name = class_file->super_class_name;
    if (!super_name.empty() && (!class_file->is_interface || super_name != "nlvm/lang/Object")) {
        file->write_text("<tt>extends</tt> ", false);
        write_class_link(file.get(), &output_directory, &class_file->name, &super_name);
        file->write_text("<br>\n", false);
    }
    if (interface_count != 0) {
        file->write_text("<tt>implements</tt> ", false);
        if (interface_count >= 1) {
            for (std::int64_t index = 0; index != static_cast<std::int64_t>(static_cast<std::uint32_t>(interface_count)); ++index) {
                auto const slot = static_cast<std::size_t>(index);
                ASSERT_VECTOR_INDEX(slot, class_file->interface_names.size());
                write_class_link(file.get(), &output_directory, &class_file->name, &class_file->interface_names[slot]);
                if (index < static_cast<std::int32_t>(interface_count - 1)) {
                    file->write_text(", ", false);
                }
            }
        }
        file->write_text("  <br>\n", false);
    }
    file->write_text("  <br>\n", false);
    auto const& class_summary = class_file->extras.texts[SUMMARY_TEXT];
    if (!class_summary.empty()) {
        write_escaped(file.get(), class_summary.c_str(), false);
        file->write_text("  <br>\n", false);
        file->write_text("  <br>\n", false);
    }
    auto const& class_description = class_file->extras.texts[DESCRIPTION_TEXT];
    if (!class_description.empty()) {
        write_escaped(file.get(), class_description.c_str(), true);
        file->write_text("  <br>\n", false);
        file->write_text("  <br>\n", false);
    }
    class_file->extras.write_since_and_deprecated(file.get());
    std::int32_t member_index = 0;
    if (!fields.empty()) {
        write_table_header(file.get(), "  <td colspan=\"2\">\n", "  <h3>Field Summary</h3>\n");
        for (auto* const field : fields) {
            file->write_text("  <tr>\n", false);
            write_field_html(file.get(), class_file, field, true, member_index, 0, &output_directory);
            file->write_text("  </tr>\n", false);
            ++member_index;
        }
        file->write_text("  </table>\n", false);
        file->write_text("  <br>\n", false);
        file->write_text("  <br>\n", false);
    }
    if (!constructors.empty()) {
        write_table_header(file.get(), "  <td>\n", "  <h3>Constructor Summary</h3>\n");
        for (auto* const constructor : constructors) {
            file->write_text("  <tr>\n", false);
            write_method_html(file.get(), class_file, constructor, true, member_index, 0, &output_directory);
            file->write_text("  </tr>\n", false);
            ++member_index;
        }
        file->write_text("  </table>\n", false);
        file->write_text("  <br>\n", false);
        file->write_text("  <br>\n", false);
    }
    if (!methods.empty()) {
        write_table_header(file.get(), "  <td colspan=\"2\">\n", "  <h3>Method Summary</h3>\n");
        for (auto* const method : methods) {
            file->write_text("  <tr>\n", false);
            write_method_html(file.get(), class_file, method, true, member_index, 0, &output_directory);
            file->write_text("  </tr>\n", false);
            ++member_index;
        }
        file->write_text("  </table>\n", false);
        file->write_text("  <br>\n", false);
        file->write_text("  <br>\n", false);
    }
    member_index = 0;
    if (!fields.empty()) {
        write_table_header(file.get(), "  <td>\n", "  <h3>Field Detail</h3>\n");
        file->write_text("  </table>\n", false);
        file->write_text("  <br>\n", false);
        for (auto* const field : fields) {
            write_field_html(file.get(), class_file, field, false, member_index, 0, &output_directory);
            file->write_text("  <hr>\n", false);
            ++member_index;
        }
    }
    if (!constructors.empty()) {
        write_table_header(file.get(), "  <td>\n", "  <h3>Constructor Detail</h3>\n");
        file->write_text("  </table>\n", false);
        file->write_text("  <br>\n", false);
        for (auto* const constructor : constructors) {
            write_method_html(file.get(), class_file, constructor, false, member_index, 0, &output_directory);
            file->write_text("  <hr>\n", false);
            ++member_index;
        }
    }
    if (!methods.empty()) {
        write_table_header(file.get(), "  <td>\n", "  <h3>Method Detail</h3>\n");
        file->write_text("  </table>\n", false);
        file->write_text("  <br>\n", false);
        for (auto* const method : methods) {
            write_method_html(file.get(), class_file, method, false, member_index, 0, &output_directory);
            file->write_text("  <hr>\n", false);
            ++member_index;
        }
    }
    std::string closing;
    zipfile::convert_utf8_to_latin1(footer.c_str(), closing);
    apply_path_template(file_path, closing);
    file->write_string(closing, false);
    file->close();
    return opened;
}

}
