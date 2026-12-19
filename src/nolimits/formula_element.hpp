#pragma once

#include "engine/file_path.hpp"
#include "engine/job_state.hpp"
#include "engine/ref_object.hpp"
#include "nolimits/element.hpp"
#include "nolimits/element_vertex.hpp"
#include "nolimits/formula_element_question.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace nolimits {
struct Editor;
struct NLCoaster;
struct CustomTrack;
struct FormulaElementWizardDialog;

struct FormulaElementOptions {
    double scale = 1.0;
    bool mirror = false;
    bool reverse = false;
    bool full_orientation = false;
};

struct FormulaElementASTObject {
    virtual ~FormulaElementASTObject() = default;
};

enum class FormulaSymbolType {
    constant,
    output,
    variable,
    question,
};

struct FormulaSymbol {
    std::string text;
    double value;
    FormulaSymbolType type;
    bool built_in;

    FormulaSymbol(char const* name, double value, FormulaSymbolType type, bool built_in);
    FormulaSymbol(std::string const& name, double value, FormulaSymbolType type, bool built_in);
};

struct FormulaSymbolTable {
    struct SampledPosition {
        double x;
        double y;
        double z;
    };

    std::vector<FormulaSymbol> symbols;
    std::string error_text;

    bool is_valid_symbol_index(std::int32_t index) const;
    void set_formula_error_text(char const* format, std::int32_t line);
    void reset_sample(double fraction);
    SampledPosition scaled_sample(FormulaElementOptions const* options) const;
};

struct FormulaElementObjects {
    FormulaElementASTObject* statements = nullptr;
    std::vector<std::unique_ptr<FormulaElementASTObject>> objects;

    void clear();
    template <typename Node>
    Node* add_object(std::unique_ptr<Node> node);
};

struct FormulaElement : Element {
    FormulaElement();
    ~FormulaElement() override;

    std::string name;
    std::string formula;
    std::int32_t roll_point_count;
    FormulaElementObjects ast;
    FormulaSymbolTable symbol_table;
    std::vector<FormulaElementQuestion> variables;
    engine::IntrusivePointer<engine::Bitmap> preview_image;

    void clear();
    bool load(engine::JobState* job, engine::FilePath const* path);
    bool add_to_editor(Editor* editor);
    bool create_in_editor(Editor* editor, bool keeps_selection, bool uses_variables, FormulaElementOptions const* options, std::string* error);
    bool add_sampled_track(Editor* editor, void const* unused_argument, NLCoaster* coaster, CustomTrack* attach_track, bool keeps_selection,
                           FormulaElementOptions const* options, std::string* error);
    bool compile(std::string* error, bool uses_variables);
    bool sample_direction(FormulaElementOptions const* options, engine::Vector3<double>* forward, engine::Vector3<double>* backward, double step);
    bool evaluate_vertices(NLCoaster* coaster, CustomTrack* attach_track, std::int32_t vertex_count, FormulaElementOptions const* options,
                           std::string* error, ElementTrackData* data);
    bool save_model(engine::JobState* job, engine::FilePath const* path) const;
    void fill_questions(std::vector<FormulaElementQuestion>* open_variables, std::vector<FormulaElementQuestion>* matched_questions);
};

void reserve_element_vertices(std::vector<ElementVertex>* vertices, std::size_t count);


}
