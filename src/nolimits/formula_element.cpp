#include "nolimits/formula_element.hpp"

#include "engine/bitmap.hpp"
#include "engine/embedded_bitmap.hpp"
#include "engine/file.hpp"
#include "engine/file_system.hpp"
#include "engine/gui/gui_message_dialog.hpp"
#include "engine/intrusive_pointer.hpp"
#include "engine/job_state.hpp"
#include "engine/scalar_math.hpp"
#include "engine/string_tools.hpp"
#include "engine/xml.hpp"
#include "engine/xml_tag_iterator.hpp"
#include "nolimits/add_element_dialog.hpp"
#include "nolimits/coaster.hpp"
#include "nolimits/editor.hpp"
#include "nolimits/formula_element_dialog.hpp"
#include "nolimits/formula_element_parser.hpp"
#include "nolimits/formula_element_wizard_dialog.hpp"
#include "nolimits/formula_parser_reference.hpp"
#include "nolimits/main_application.hpp"
#include "nolimits/settings.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace nolimits {

namespace {

constexpr std::int32_t DEFAULT_ROLL_POINT_COUNT = 2;

void read_variables(engine::XMLTagElement* wizard_questions, std::vector<FormulaElementQuestion>& variables) {
    auto iterator = wizard_questions->tag_elements("variable");
    while (auto* const tag = iterator.next()) {
        FormulaElementQuestion variable{};
        variable.maximum = 1000.0;
        if (variable.read(tag)) {
            variables.push_back(variable);
        }
    }
}

}

FormulaElement::FormulaElement() {
    clear();
}

void FormulaElement::clear() {
    name.clear();
    formula.clear();
    roll_point_count = DEFAULT_ROLL_POINT_COUNT;
    variables.clear();
    preview_image.reset();
}

FormulaElement::~FormulaElement() = default;

bool FormulaElement::load(engine::JobState* job, engine::FilePath const* path) {
    clear();
    engine::XMLDocumentScope document_scope;
    auto& document = document_scope.document;
    auto const file = job->open_file(*path, false);
    if (file == nullptr) {
        return false;
    }
    {
        auto const error = document.load(file.get());
        if (error != nullptr) {
            job->add_error_object("Cannot open Element file", error);
            return false;
        }
    }
    auto* const root = document.root.get();
    engine::XMLTagElement* element_tag = nullptr;
    if (root != nullptr && root->name == "root") {
        auto elements = root->tag_elements("formulaelement");
        element_tag = elements.next();
    }
    if (element_tag == nullptr) {
        job->add_error("Cannot open Element file. File is not an Element file");
        return false;
    }
    auto names = element_tag->tag_elements("name");
    if (auto* const name_tag = names.next()) {
        name_tag->get_text(name);
    } else {
        name.clear();
    }
    auto formulas = element_tag->tag_elements("formula");
    if (auto* const formula_tag = formulas.next()) {
        formula_tag->get_text(formula);
    } else {
        formula.clear();
    }
    auto roll_point_counts = element_tag->tag_elements("rollpointcount");
    if (auto* const count_tag = roll_point_counts.next()) {
        if (auto const* const text = count_tag->text()) {
            roll_point_count = engine::to_int32(text->c_str());
        }
    } else {
        roll_point_count = DEFAULT_ROLL_POINT_COUNT;
    }
    preview_image = engine::load_embedded_bitmap(*job, element_tag, "previewimage");
    auto wizard_questions = element_tag->tag_elements("wizardquestions");
    if (auto* const questions_tag = wizard_questions.next()) {
        read_variables(questions_tag, variables);
    }
    return true;
}

namespace {
constexpr std::size_t BUILT_IN_SYMBOL_COUNT = 8;

struct BuiltInSymbol {
    char const* name;
    double value;
    FormulaSymbolType type;
};

constexpr std::array<BuiltInSymbol, BUILT_IN_SYMBOL_COUNT> BUILT_IN_SYMBOLS = {{
    {"x", 0, FormulaSymbolType::variable},
    {"y", 0, FormulaSymbolType::variable},
    {"z", 0, FormulaSymbolType::variable},
    {"b", 0, FormulaSymbolType::variable},
    {"t", 0, FormulaSymbolType::constant},
    {"pi", engine::radians(180.0), FormulaSymbolType::constant},
    {"eg", 9.81, FormulaSymbolType::constant},
    {"vertroll", 0, FormulaSymbolType::variable},
}};

struct ParserScope {
    FormulaParserReference reference;
};
}

bool FormulaElement::compile(std::string* error, bool uses_variables) {
    engine::JobState job;
    std::string formula_copy(formula);
    ParserScope parser;
    ast.clear();
    ast.statements = nullptr;
    auto& symbols = symbol_table.symbols;
    symbols.clear();
    symbol_table.error_text.clear();
    for (auto const& built_in : BUILT_IN_SYMBOLS) {
        symbols.emplace_back(built_in.name, built_in.value, built_in.type, 1);
    }
    if (uses_variables) {
        for (auto const& variable : variables) {
            symbols.emplace_back(variable.name, variable.value, FormulaSymbolType::question, 0);
        }
    }
    auto const compiled = parser.reference.compile_formula(&job, formula_copy.c_str(), &ast, &symbol_table);
    if (!compiled) {
        error->assign("Error in Formula: ");
        error->append(parser.reference.error_message());
    }
    return compiled;
}

namespace {
constexpr std::int32_t INITIAL_VERTEX_COUNT = 4;

constexpr std::int32_t MAXIMUM_VERTEX_COUNT = 0x3e8;

double largest_squared_spacing(std::vector<ElementVertex> const& vertices) {
    double largest = 0.0;
    auto const count = vertices.size();
    if (count < 2) {
        return largest;
    }
    auto const* current = vertices.data();
    for (std::size_t index = 1; index != count; ++index) {
        auto const* const next = current + 1;
        auto const delta_x = next->position.x - current->position.x;
        auto const delta_y = next->position.y - current->position.y;
        auto const delta_z = next->position.z - current->position.z;
        auto squared = delta_y * delta_y;
        squared = delta_x * delta_x + squared;
        squared = delta_z * delta_z + squared;
        if (squared > largest) {
            largest = squared;
        }
        current = next;
    }
    return largest;
}
}

bool FormulaElement::add_sampled_track(Editor* editor, void const*, NLCoaster* coaster, CustomTrack* attach_track, bool keeps_selection,
                                         FormulaElementOptions const* options, std::string* error) {
    ElementTrackData data;
    auto const spacing = settings()->formula_element_minimum_vertex_distance;
    std::int32_t vertex_count = INITIAL_VERTEX_COUNT;
    double previous_length = -1.0;
    bool refining = false;
    for (;;) {
        if (!evaluate_vertices(coaster, attach_track, vertex_count, options, error, &data)) {
            return false;
        }
        auto const length = std::sqrt(largest_squared_spacing(data.vertices));
        if (length < previous_length) {
            refining = true;
            break;
        }
        if (vertex_count == MAXIMUM_VERTEX_COUNT) {
            break;
        }
        vertex_count += 1;
        previous_length = length;
    }
    if (refining && static_cast<std::uint32_t>(vertex_count) <= static_cast<std::uint32_t>(MAXIMUM_VERTEX_COUNT)) {
        for (;;) {
            if (!evaluate_vertices(coaster, attach_track, vertex_count, options, error, &data)) {
                return false;
            }
            auto const squared = largest_squared_spacing(data.vertices);
            if (static_cast<std::uint32_t>(vertex_count) > static_cast<std::uint32_t>(MAXIMUM_VERTEX_COUNT - 1)) {
                break;
            }
            auto const length = std::sqrt(squared);
            vertex_count += 1;
            if (length <= spacing) {
                break;
            }
        }
    }
    add_track(editor, coaster, attach_track, keeps_selection, &data, 0.0, nullptr, 0);
    return true;
}

bool FormulaElement::create_in_editor(Editor* editor, bool keeps_selection, bool uses_variables, FormulaElementOptions const* options,
                                        std::string* error) {
    error->clear();
    std::string text;
    undo_held_command(editor);
    text = formula;
    engine::trim(text);
    if (text.empty()) {
        return true;
    }
    if (!compile(error, uses_variables)) {
        return false;
    }
    if (editor == nullptr) {
        *error = "No editor loaded";
        return false;
    }
    if (editor->park == nullptr) {
        *error = "No park loaded";
        return false;
    }
    auto coaster = editor->retain_coaster();
    if (coaster.get() == nullptr) {
        *error = "No coaster selected";
        return false;
    }
    if (coaster->frozen) {
        *error = "Coaster is frozen";
        return false;
    }
    auto* const attach_track = coaster->selected_standard_track_end_vertex();
    return add_sampled_track(editor, nullptr, coaster.get(), attach_track, keeps_selection, options, error);
}

bool FormulaElement::add_to_editor(Editor* editor) {
    FormulaElementOptions options;
    if (!variables.empty()) {
        auto* const wizard = new FormulaElementWizardDialog(&name, preview_image.get(), &variables);
        engine::IntrusivePointer<engine::RefObject> wizard_reference(wizard);
        if (wizard->run_modal() != engine::gui::DialogResult::accepted) {
            return false;
        }
    }
    {
        engine::IntrusivePointer<engine::RefObject> dialog_reference(static_cast<engine::RefObject*>(create_add_element_dialog()));
        auto* const dialog = static_cast<AddElementDialog*>(dialog_reference.get());
        if (dialog->run_modal() != engine::gui::DialogResult::accepted) {
            return false;
        }
        options.scale = dialog->scale;
        options.mirror = dialog->mirror;
        options.reverse = dialog->reverse;
        options.full_orientation = dialog->full_orientation;
    }
    std::string error;
    begin_edit(editor);
    auto const created = create_in_editor(editor, false, true, &options, &error);
    if (!created) {
        auto const buttons = engine::gui::MessageDialogFlag::ok | engine::gui::MessageDialogFlag::warning_icon;
        engine::gui::MessageDialog::show_modal("Error creating Formula Element", error.c_str(), &buttons);
    }
    end_edit(editor);
    return created;
}

void FormulaElement::fill_questions(std::vector<FormulaElementQuestion>* open_variables, std::vector<FormulaElementQuestion>* matched_questions) {
    open_variables->clear();
    matched_questions->clear();
    std::string message;
    if (compile(&message, false)) {
        for (auto const& symbol : symbol_table.symbols) {
            if (symbol.built_in) {
                continue;
            }
            FormulaElementQuestion question;
            question.name = std::string(symbol.text.c_str());
            question.allow_zero = true;
            question.allow_decimal = true;
            question.minimum = 0.0;
            question.maximum = 1000.0;
            question.unit_type = FormulaUnitType::none;
            question.default_value = 0.0;
            question.value = 0.0;
            open_variables->push_back(std::move(question));
        }
    }
    for (auto const& question : variables) {
        std::string lowered_name = question.name;
        engine::to_lower(lowered_name);
        for (auto remaining = open_variables->size(); remaining != 0; --remaining) {
            std::string candidate_name = (*open_variables)[remaining - 1].name;
            engine::to_lower(candidate_name);
            if (candidate_name != lowered_name) {
                continue;
            }
            open_variables->erase(open_variables->begin() + static_cast<std::ptrdiff_t>(remaining - 1));
            matched_questions->push_back(question);
            break;
        }
    }
}

bool FormulaElement::save_model(engine::JobState* job, engine::FilePath const* path) const {
    engine::XMLDocumentScope scope;
    engine::ErrorObjectReference error;
    auto const file = engine::open_normal_file(*path);
    if (file == nullptr) {
        return true;
    }
    scope.document.latin1 = false;
    auto* const root = scope.document.create_root("root");
    auto* const element_node = root->add_tag_element("formulaelement");
    element_node->add_tag_element("name")->add_text(name);
    element_node->add_tag_element("formula")->add_text(formula);
    element_node->add_tag_with_int32("rollpointcount", roll_point_count);
    if (preview_image != nullptr) {
        if (!engine::save_embedded_bitmap(*job, preview_image.get(), "previewimage", element_node)) {
            return false;
        }
    }
    auto* const questions = element_node->add_tag_element("wizardquestions");
    for (auto const& question : variables) {
        auto* const variable = questions->add_tag_element("variable");
        variable->add_tag_with_text_string("name", question.name);
        variable->add_tag_with_text_string("briefdescription", question.brief_description);
        variable->add_tag_with_text_string("detaileddescription", question.detailed_description);
        variable->add_tag_with_text_string("customunit", question.unit_text);
        variable->add_tag_with_bool("allowdecimal", question.allow_decimal);
        variable->add_tag_with_bool("allowzero", question.allow_zero);
        variable->add_tag_with_int32("unitmode", static_cast<std::int32_t>(question.unit_type));
        variable->add_tag_with_double("minvalue", question.minimum);
        variable->add_tag_with_double("maxvalue", question.maximum);
        variable->add_tag_with_double("defaultvalue", question.default_value);
    }
    scope.document.format("  ");
    error = scope.document.save(file.get());
    if (error != nullptr) {
        job->add_error_object("Cannot save Element file", error);
        return false;
    }
    return true;
}
}
