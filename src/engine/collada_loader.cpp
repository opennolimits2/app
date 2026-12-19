#include "engine/collada_loader.hpp"

#include "engine/collada/collada_document.hpp"
#include "engine/collada/interpreter.hpp"
#include "engine/collada/matrix_transform.hpp"
#include "engine/collada/number_list.hpp"
#include "engine/collada/visual_scene_library.hpp"
#include "engine/collada_timer.hpp"
#include "engine/job_messages.hpp"
#include "engine/job_state.hpp"
#include "engine/locale_scope.hpp"
#include "engine/log_function.hpp"
#include "engine/scene_model_loading.hpp"
#include "engine/text_format.hpp"
#include "engine/xml.hpp"
#include "engine/xml_tag_iterator.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace engine {
ColladaTimerReference start_collada_timer(char const* name) {
    return ColladaTimerReference(new ColladaTimer(name, 1, LogLevel::notice));
}

ColladaDocumentReference ColladaLoader::parse_collada_file(JobState* job, ColladaLoadOptions* options, File* file) {
    ColladaDocumentReference result;
    ColladaTimerReference file_timer;
    if (options->timed) {
        std::string text;
        file->path().get_text(text);
        log_notice("Collada timing for %s\n", text.c_str());
        file_timer = start_collada_timer("Collada loadDAEFile");
    }
    XMLDocumentScope tree;
    path.assign(file->path());
    ErrorObjectReference error;
    {
        ColladaTimerReference parse_timer;
        if (options->timed) {
            parse_timer = start_collada_timer("Collada xmlTree.parseFromFile");
        }
        error = tree.document.load(file);
    }
    if (error != nullptr) {
        job->add_load_error(error);
        error.reset();
        return result;
    }
    ColladaTimerReference interpret_timer;
    if (options->timed) {
        interpret_timer = start_collada_timer("Collada interpreteCOLLADA");
    }
    auto* const root = tree.document.root.get();
    if (root == nullptr) {
        report_error("No root tag");
        return result;
    }
    if (root->name != "COLLADA") {
        report_error("Unknown root tag");
        return result;
    }
    auto* const document = new ColladaDocument();
    result.reset(document);
    if (!interpret(document, root)) {
        result.reset();
    }
    return result;
}

ColladaDocumentReference ColladaLoader::parse(JobState* job, ColladaLoadOptions* options, File* file) {
    job_state = job;
    this->options = options;
    ColladaDocumentReference result;
    if (file != nullptr) {
        result = parse_collada_file(job, options, file);
    }
    path.clear();
    return result;
}

void ColladaLoader::report_error(char const* message) {
    collada::PooledString text(this);
    auto& value = text.value();
    if (path.text.empty()) {
        value.append("ColladaLoader");
    } else {
        path.get_text(value);
    }
    value.append(": ");
    value.append(message);
    job_state->add_error(value.c_str());
    if (!path.text.empty()) {
        job_state->add_file_failure(path, false);
    }
}

void ColladaLoader::report_warning(char const* message) {
    collada::PooledString text(this);
    auto& value = text.value();
    if (path.text.empty()) {
        value.append("ColladaLoader");
    } else {
        path.get_text(value);
    }
    value.append(": ");
    value.append(message);
    add_job_warning_formatted(*job_state, "%s", value.c_str());
}

template <typename Interpret>
bool ColladaLoader::interpret_step(XMLTagElement* tag, bool state, Interpret&& interpret) {
    if (tag != nullptr && state) {
        return interpret(tag);
    }
    return tag == nullptr && state;
}

bool ColladaLoader::interpret(ColladaDocument* document, XMLTagElement* root) {
    ClassicLocaleScope const locale;
    auto state = true;
    if (!options->second) {
        if (auto* asset_tag = root->find_tag_element("asset")) {
            document->asset = std::make_unique<collada::Asset>();
            state = interpret_asset(document->asset.get(), asset_tag);
        }
        state = interpret_step(root->find_tag_element("library_visual_scenes"), state, [&](XMLTagElement* tag) {
            return interpret_visual_scene_library(&document->visual_scene_library, tag);
        });
        state = interpret_step(root->find_tag_element("library_nodes"), state, [&](XMLTagElement* tag) {
            return interpret_node_library(&document->node_library, tag);
        });
        auto* cameras_tag = root->find_tag_element("library_cameras");
        if (cameras_tag != nullptr && state) {
            interpret_camera_library(&document->cameras, cameras_tag);
        }
        state = interpret_step(root->find_tag_element("library_lights"), state, [&](XMLTagElement* tag) {
            return interpret_light_library(&document->lights, tag);
        });
    }
    state = interpret_step(root->find_tag_element("library_images"), state, [&](XMLTagElement* tag) {
        return interpret_image_library(&document->images, tag);
    });
    if (!options->second) {
        state = interpret_step(root->find_tag_element("library_geometries"), state, [&](XMLTagElement* tag) {
            return interpret_geometry_library(&document->geometry_library, tag);
        });
        auto* animations_tag = root->find_tag_element("library_animations");
        if (animations_tag != nullptr && state) {
            interpret_animation_library(&document->animation_library, animations_tag);
        }
        state = interpret_step(root->find_tag_element("library_controllers"), state, [&](XMLTagElement* tag) {
            return interpret_controller_library(&document->controllers, tag);
        });
    }
    auto* materials_tag = root->find_tag_element("library_materials");
    if (materials_tag != nullptr && state) {
        interpret_material_library(&document->material_library, materials_tag);
    }
    auto* effects_tag = root->find_tag_element("library_effects");
    if (effects_tag != nullptr && state) {
        interpret_effect_library(&document->effect_library, effects_tag);
    }
    if (!options->second) {
        state = interpret_step(root->find_tag_element("scene"), state, [&](XMLTagElement* tag) {
            return interpret_scene(document, tag);
        });
    }
    return state;
}

bool ColladaLoader::interpret_controller_library(std::vector<std::unique_ptr<collada::Controller>>* controllers, XMLTagElement* tag) {
    auto iterator = tag->tag_elements("controller");
    while (auto* child = iterator.next()) {
        auto controller = std::make_unique<collada::Controller>();
        if (!child->get_attribute("id", controller->id)) {
            report_error("Invalid or missing id in <controller>");
            return false;
        }
        if (auto* skin_tag = child->find_tag_element("skin")) {
            if (controller->skin == nullptr) {
                controller->skin.reset(new collada::ControllerSkin());
            }
            if (!interpret_skin(controller->skin.get(), skin_tag)) {
                return false;
            }
        }
        controllers->push_back(std::move(controller));
    }
    return true;
}

bool ColladaLoader::interpret_skin(collada::ControllerSkin* skin, XMLTagElement* tag) {
    if (!tag->get_attribute("source", skin->source)) {
        return false;
    }
    if (auto* matrix_tag = tag->find_tag_element("bind_shape_matrix")) {
        if (skin->bind_shape_matrix == nullptr) {
            skin->bind_shape_matrix.reset(new std::array<double, 16>);
        }
        auto const* text = matrix_tag->text();
        if (text == nullptr || !parse_float_list(matrix_tag->line, text->c_str(), 16, skin->bind_shape_matrix->data())) {
            report_error("Invalid bind_shape_matrix");
            skin->bind_shape_matrix.reset();
            return false;
        }
        auto& matrix = *skin->bind_shape_matrix;
        std::swap(matrix[1], matrix[4]);
        std::swap(matrix[2], matrix[8]);
        std::swap(matrix[3], matrix[12]);
        std::swap(matrix[6], matrix[9]);
        std::swap(matrix[7], matrix[13]);
        std::swap(matrix[11], matrix[14]);
    }
    auto sources = tag->tag_elements("source");
    while (auto* child = sources.next()) {
        auto source = std::make_unique<collada::Source>();
        if (interpret_source(source.get(), child)) {
            skin->sources.push_back(std::move(source));
        }
    }
    if (auto* joints_tag = tag->find_tag_element("joints")) {
        skin->joints = std::make_unique<std::vector<std::unique_ptr<collada::Input>>>();
        interpret_input_list(skin->joints.get(), joints_tag);
    }
    auto* weights_tag = tag->find_tag_element("vertex_weights");
    if (weights_tag == nullptr) {
        return true;
    }
    skin->vertex_weights = std::make_unique<collada::VertexWeights>();
    if (!interpret_vertex_weights(skin->vertex_weights.get(), weights_tag)) {
        skin->vertex_weights.reset();
        return false;
    }
    return true;
}

bool ColladaLoader::interpret_input_list(std::vector<std::unique_ptr<collada::Input>>* inputs, XMLTagElement* tag) {
    auto iterator = tag->tag_elements("input");
    while (auto* child = iterator.next()) {
        auto input = collada::make_default_initialized<collada::Input>();
        child->get_attribute("semantic", input->semantic);
        child->get_attribute("source", input->source);
        input->has_offset = child->get_uint32_attribute("offset", input->offset);
        inputs->push_back(std::move(input));
    }
    return true;
}

bool ColladaLoader::interpret_vertex_weights(collada::VertexWeights* weights, XMLTagElement* tag) {
    if (!tag->get_uint32_attribute("count", weights->count)) {
        report_error("Invalid count in vertex_weights");
        return false;
    }
    interpret_input_list(&weights->inputs, tag);
    if (auto* counts_tag = tag->find_tag_element("vcount")) {
        weights->vertex_counts.reserve(weights->count);
        if (auto const* text = counts_tag->text()) {
            if (!parse_unsigned_list(text->c_str(), weights->vertex_counts)) {
                return false;
            }
        }
    }
    if (auto* indices_tag = tag->find_tag_element("v")) {
        std::uint64_t total = 0;
        for (auto const count : weights->vertex_counts) {
            total += count;
        }
        weights->indices.reserve(total * 2);
        if (auto const* text = indices_tag->text()) {
            if (!parse_unsigned_list(text->c_str(), weights->indices)) {
                return false;
            }
        }
    }
    return true;
}

void ColladaLoader::read_inputs(XMLTagElement* tag, std::vector<std::unique_ptr<collada::Input>>& inputs) {
    auto iterator = tag->tag_elements("input");
    while (auto* child = iterator.next()) {
        auto input = collada::make_default_initialized<collada::Input>();
        child->get_attribute("semantic", input->semantic);
        child->get_attribute("source", input->source);
        input->has_offset = child->get_uint32_attribute("offset", input->offset);
        inputs.push_back(std::move(input));
    }
}

bool ColladaLoader::interpret_index_list_primitive(collada::IndexListPrimitive* primitive, XMLTagElement* tag, char const* count_message,
                                                   bool reserve_indices) {
    if (!tag->get_uint32_attribute("count", primitive->count)) {
        report_error(count_message);
        return false;
    }
    tag->get_attribute("name", primitive->name);
    tag->get_attribute("material", primitive->material);
    read_inputs(tag, primitive->inputs);
    auto iterator = tag->tag_elements("p");
    while (auto* child = iterator.next()) {
        auto indices = std::make_unique<std::vector<std::uint32_t>>();
        if (reserve_indices) {
            std::uint32_t const triple = primitive->count * 3;
            indices->reserve(primitive->inputs.size() * triple);
        }
        auto const* text = child->text();
        if (text != nullptr && !parse_unsigned_list(text->c_str(), *indices)) {
            return false;
        }
        primitive->index_lists.push_back(std::move(indices));
    }
    return true;
}

bool ColladaLoader::interpret_mesh(collada::Mesh* mesh, XMLTagElement* tag) {
    if (tag->children.empty()) {
        return true;
    }
    auto sources = tag->tag_elements("source");
    while (auto* child = sources.next()) {
        auto source = std::make_unique<collada::Source>();
        if (interpret_source(source.get(), child)) {
            mesh->sources.push_back(std::move(source));
        }
    }
    auto* vertices_tag = tag->find_tag_element("vertices");
    if (vertices_tag == nullptr) {
        report_error("No vertices tag inside mesh");
        return false;
    }
    vertices_tag->get_attribute("name", mesh->vertices.name);
    if (!vertices_tag->get_attribute("id", mesh->vertices.id)) {
        report_error("Invalid or missing id in <vertices>");
        return false;
    }
    read_inputs(vertices_tag, mesh->vertices.inputs);
    auto polylists = tag->tag_elements("polylist");
    while (auto* child = polylists.next()) {
        auto polylist = collada::make_default_initialized<collada::Polylist>();
        if (!interpret_polylist(polylist.get(), child)) {
            return false;
        }
        mesh->polylists.push_back(std::move(polylist));
    }
    auto triangles = tag->tag_elements("triangles");
    while (auto* child = triangles.next()) {
        auto element = collada::make_default_initialized<collada::Triangles>();
        if (!interpret_triangles(element.get(), child)) {
            return false;
        }
        auto* slot = &mesh->triangles;
        while (*slot != nullptr) {
            slot = &(*slot)->next;
        }
        *slot = std::move(element);
    }
    auto polygons = tag->tag_elements("polygons");
    while (auto* child = polygons.next()) {
        auto element = collada::make_default_initialized<collada::IndexListPrimitive>();
        if (!interpret_index_list_primitive(element.get(), child, "Invalid count in polygons", true)) {
            return false;
        }
        mesh->polygons.push_back(std::move(element));
    }
    auto fans = tag->tag_elements("trifans");
    while (auto* child = fans.next()) {
        auto element = collada::make_default_initialized<collada::IndexListPrimitive>();
        if (!interpret_index_list_primitive(element.get(), child, "Invalid count in tristrips", false)) {
            return false;
        }
        mesh->triangle_fans.push_back(std::move(element));
    }
    auto strips = tag->tag_elements("tristrips");
    while (auto* child = strips.next()) {
        auto element = collada::make_default_initialized<collada::IndexListPrimitive>();
        if (!interpret_index_list_primitive(element.get(), child, "Invalid count in tristrips", false)) {
            return false;
        }
        mesh->triangle_strips.push_back(std::move(element));
    }
    return true;
}

bool ColladaLoader::interpret_source(collada::Source* source, XMLTagElement* tag) {
    tag->get_attribute("name", source->name);
    if (!tag->get_attribute("id", source->id)) {
        report_error("Invalid or missing id in <source>");
        return false;
    }
    if (auto* asset_tag = tag->find_tag_element("asset")) {
        if (source->asset == nullptr) {
            source->asset = std::make_unique<collada::Asset>();
        }
        if (!interpret_asset(source->asset.get(), asset_tag)) {
            return false;
        }
    }
    if (auto* float_array_tag = tag->find_tag_element("float_array")) {
        if (source->float_array == nullptr) {
            source->float_array = collada::make_default_initialized<collada::FloatArray>();
        }
        if (!interpret_float_array(source->float_array.get(), float_array_tag)) {
            return false;
        }
    }
    if (auto* technique_tag = tag->find_tag_element("technique_common")) {
        if (source->technique_common == nullptr) {
            source->technique_common = std::make_unique<collada::TechniqueCommon>();
        }
        auto* const accessor_tag = technique_tag->find_tag_element("accessor");
        if (accessor_tag != nullptr && source->technique_common->accessor == nullptr) {
            source->technique_common->accessor = collada::make_default_initialized<collada::Accessor>();
            if (!interpret_accessor(source->technique_common->accessor.get(), accessor_tag)) {
                return false;
            }
        }
    }
    if (auto* name_array_tag = tag->find_tag_element("Name_array")) {
        source->name_array = collada::make_default_initialized<collada::NameArray>();
        if (!interpret_name_array(source->name_array.get(), name_array_tag)) {
            source->name_array.reset();
            return false;
        }
    }
    if (auto* idref_array_tag = tag->find_tag_element("IDREF_array")) {
        source->idref_array = collada::make_default_initialized<collada::NameArray>();
        if (!interpret_name_array(source->idref_array.get(), idref_array_tag)) {
            source->idref_array.reset();
            return false;
        }
    }
    return true;
}

bool ColladaLoader::interpret_polylist(collada::Polylist* polylist, XMLTagElement* tag) {
    tag->get_attribute("name", polylist->name);
    tag->get_attribute("material", polylist->material);
    if (!tag->get_uint32_attribute("count", polylist->count)) {
        report_error("Invalid polylist");
        return false;
    }
    read_inputs(tag, polylist->inputs);
    if (auto* vertex_count_tag = tag->find_tag_element("vcount")) {
        polylist->vertex_counts.clear();
        if (auto const* text = vertex_count_tag->text()) {
            if (!parse_unsigned_list(text->c_str(), polylist->vertex_counts)) {
                return false;
            }
        }
    }
    if (auto* indices_tag = tag->find_tag_element("p")) {
        polylist->indices.clear();
        if (auto const* text = indices_tag->text()) {
            if (!parse_unsigned_list(text->c_str(), polylist->indices)) {
                return false;
            }
        }
    }
    return true;
}

bool ColladaLoader::interpret_triangles(collada::Triangles* triangles, XMLTagElement* tag) {
    tag->get_attribute("name", triangles->name);
    if (!tag->get_uint32_attribute("count", triangles->count)) {
        report_error("Invalid count in <triangles>");
        return false;
    }
    tag->get_attribute("material", triangles->material);
    read_inputs(tag, triangles->inputs);
    auto* indices_tag = tag->find_tag_element("p");
    if (indices_tag == nullptr) {
        return true;
    }
    std::uint32_t const triple = triangles->count * 3;
    triangles->indices.reserve(triangles->inputs.size() * triple);
    if (auto const* text = indices_tag->text()) {
        if (!parse_unsigned_list(text->c_str(), triangles->indices)) {
            return false;
        }
    }
    return true;
}

bool ColladaLoader::interpret_float_array(collada::FloatArray* array, XMLTagElement* tag) {
    tag->get_attribute("id", array->id);
    tag->get_attribute("name", array->name);
    if (!tag->get_uint32_attribute("count", array->count)) {
        report_error("Invalid count in float_array");
        return false;
    }
    array->values.resize(array->count);
    auto const* text = tag->text();
    if (text == nullptr && array->count != 0) {
        report_error("Invalid values in float_array");
        return false;
    }
    if (array->count != 0 && !array->values.empty()) {
        if (!parse_float_list(tag->line, text->c_str(), array->values.size(), array->values.data())) {
            return false;
        }
    }
    return true;
}

bool ColladaLoader::interpret_name_array(collada::NameArray* array, XMLTagElement* tag) {
    if (!tag->get_attribute("id", array->id)) {
        report_error("Invalid or missing id in <Name_array>");
        return false;
    }
    if (!tag->get_uint32_attribute("count", array->count)) {
        report_error("Invalid count in <Name_array>");
        return false;
    }
    array->names.resize(array->count);
    if (array->count == 0) {
        return true;
    }
    auto const* text = tag->text();
    if (text == nullptr) {
        report_error("Invalid <Name_array>");
        return false;
    }
    auto const* position = text->c_str();
    std::uint64_t index = 0;
    while (*position != 0) {
        auto character = static_cast<std::uint8_t>(*position);
        if (character < 0x21) {
            ++position;
            continue;
        }
        if (index == array->count) {
            report_error("Invalid <Name_array>");
            return false;
        }
        auto& name = array->names[index];
        while (character > 0x20) {
            name.push_back(static_cast<char>(character));
            ++position;
            character = static_cast<std::uint8_t>(*position);
        }
        ++index;
    }
    if (index != array->count) {
        report_error("Invalid <Name_array>");
        return false;
    }
    return true;
}

bool ColladaLoader::interpret_accessor(collada::Accessor* accessor, XMLTagElement* tag) {
    if (!tag->get_uint32_attribute("count", accessor->count)) {
        report_error("Invalid count in <accessor>");
        return false;
    }
    accessor->has_offset = tag->get_uint32_attribute("offset", accessor->offset);
    tag->get_uint32_attribute("stride", accessor->stride);
    if (!tag->get_attribute("source", accessor->source)) {
        report_error("Invalid source in <accessor>");
        return false;
    }
    auto iterator = tag->tag_elements("param");
    while (auto* child = iterator.next()) {
        auto param = std::make_unique<collada::Param>();
        child->get_attribute("sid", param->sid);
        child->get_attribute("name", param->name);
        if (!child->get_attribute("type", param->type)) {
            report_error("Invalid type in param");
            return false;
        }
        child->get_attribute("semantic", param->semantic);
        accessor->params.push_back(std::move(param));
    }
    return true;
}

bool ColladaLoader::parse_float_list(std::int32_t line, char const* text, std::uint64_t count, double* values) {
    if (count == 0) {
        return true;
    }
    if (collada::parse_doubles(text, count, number_buffer, values)) {
        return true;
    }
    if (line < 0) {
        report_error("Cannot decode expected float");
        return false;
    }
    std::string message;
    format_text(message, "Cannot decode expected float in line %d", line);
    report_error(message.c_str());
    return false;
}

bool ColladaLoader::parse_unsigned_list(char const* text, std::vector<std::uint32_t>& values) {
    values.resize(0);
    collada::PooledString token(this);
    while (true) {
        auto character = static_cast<std::uint8_t>(*text);
        if (character == 0) {
            return true;
        }
        if (character <= 0x20) {
            ++text;
            continue;
        }
        token.value().clear();
        while (character > 0x20) {
            token.value().push_back(static_cast<char>(character));
            ++text;
            character = static_cast<std::uint8_t>(*text);
        }
        auto const parsed = std::strtoull(token.value().c_str(), nullptr, 10);
        if (parsed > UINT32_MAX) {
            report_error("Invalid uint value");
            return false;
        }
        values.push_back(static_cast<std::uint32_t>(parsed));
    }
}

bool ColladaLoader::interpret_asset(collada::Asset* asset, XMLTagElement* tag) {
    if (auto* contributor = tag->find_tag_element("contributor")) {
        asset->authoring_tool = std::make_unique<std::string>();
        contributor->get_tag_text("authoring_tool", *asset->authoring_tool);
    }
    if (auto* up_axis_tag = tag->find_tag_element("up_axis")) {
        collada::PooledString text(this);
        if (up_axis_tag->get_text(text.value())) {
            if (asset->up_axis == nullptr) {
                asset->up_axis = std::make_unique<collada::UpAxis>(collada::UpAxis::y_up);
            }
            auto const& value = text.value();
            if (value == "X_UP") {
                *asset->up_axis = collada::UpAxis::x_up;
            } else if (value == "Y_UP") {
                *asset->up_axis = collada::UpAxis::y_up;
            } else if (value == "Z_UP") {
                *asset->up_axis = collada::UpAxis::z_up;
            } else {
                report_error("Unknown asset::up_axis");
                return false;
            }
        }
    }
    if (auto* unit_tag = tag->find_tag_element("unit")) {
        collada::PooledString meter_text(this);
        if (asset->unit == nullptr) {
            asset->unit = std::make_unique<collada::Unit>();
        }
        unit_tag->get_attribute("name", asset->unit->name);
        if (unit_tag->get_attribute("meter", meter_text.value())) {
            auto const& text = meter_text.value();
            if (!collada::parse_double(text.data(), text.size(), number_buffer, asset->unit->meters) || asset->unit->meters <= 0.0) {
                report_error("Invalid unit");
                return false;
            }
        }
    }
    return true;
}

bool ColladaLoader::interpret_visual_scene_library(collada::VisualSceneLibrary* library, XMLTagElement* tag) {
    tag->get_attribute("id", library->id);
    tag->get_attribute("name", library->name);
    if (auto* asset_tag = tag->find_tag_element("asset")) {
        if (library->asset == nullptr) {
            library->asset = std::make_unique<collada::Asset>();
        }
        if (!interpret_asset(library->asset.get(), asset_tag)) {
            return false;
        }
    }
    auto iterator = tag->tag_elements("visual_scene");
    while (auto* child = iterator.next()) {
        auto visual_scene = std::make_unique<collada::VisualScene>();
        if (interpret_visual_scene(this, visual_scene.get(), child)) {
            library->visual_scenes.push_back(std::move(visual_scene));
        }
    }
    return true;
}

bool ColladaLoader::interpret_node_library(collada::NodeLibrary* library, XMLTagElement* tag) {
    tag->get_attribute("id", library->id);
    tag->get_attribute("name", library->name);
    if (auto* asset_tag = tag->find_tag_element("asset")) {
        if (library->asset == nullptr) {
            library->asset = std::make_unique<collada::Asset>();
        }
        if (!interpret_asset(library->asset.get(), asset_tag)) {
            return false;
        }
    }
    auto iterator = tag->tag_elements("node");
    while (auto* child = iterator.next()) {
        auto node = collada::make_default_initialized<collada::Node>();
        if (interpret_node(node.get(), child)) {
            library->nodes.push_back(std::move(node));
        }
    }
    return true;
}

bool ColladaLoader::interpret_camera_library(std::vector<std::unique_ptr<collada::Camera>>* cameras, XMLTagElement* tag) {
    auto iterator = tag->tag_elements("camera");
    while (auto* child = iterator.next()) {
        auto camera = std::make_unique<collada::Camera>();
        if (child->get_attribute("id", camera->id)) {
            child->get_attribute("name", camera->name);
            cameras->push_back(std::move(camera));
        } else {
            report_error("Invalid or missing id in <camera>");
        }
    }
    return true;
}

bool ColladaLoader::interpret_light_library(std::vector<std::unique_ptr<collada::Light>>* lights, XMLTagElement* tag) {
    auto iterator = tag->tag_elements("light");
    while (auto* child = iterator.next()) {
        auto light = collada::make_default_initialized<collada::Light>();
        if (!interpret_light(light.get(), child)) {
            return false;
        }
        lights->push_back(std::move(light));
    }
    return true;
}

bool ColladaLoader::interpret_image_library(std::vector<std::unique_ptr<collada::Image>>* images, XMLTagElement* tag) {
    auto iterator = tag->tag_elements("image");
    while (auto* child = iterator.next()) {
        auto image = std::make_unique<collada::Image>();
        if (!child->get_attribute("id", image->id)) {
            report_error("Invalid or missing id in <image>");
            return false;
        }
        if (options == nullptr || !options->first) {
            child->get_attribute("name", image->name);
        }
        if (auto* init_from = child->find_tag_element("init_from")) {
            auto* reference = init_from->find_tag_element("ref");
            (reference == nullptr ? init_from : reference)->get_text(image->init_from);
        }
        images->push_back(std::move(image));
    }
    return true;
}

bool ColladaLoader::interpret_geometry_library(collada::GeometryLibrary* library, XMLTagElement* tag) {
    tag->get_attribute("id", library->id);
    tag->get_attribute("name", library->name);
    if (auto* asset_tag = tag->find_tag_element("asset")) {
        if (library->asset == nullptr) {
            library->asset = std::make_unique<collada::Asset>();
        }
        if (!interpret_asset(library->asset.get(), asset_tag)) {
            return false;
        }
    }
    auto iterator = tag->tag_elements("geometry");
    while (auto* child = iterator.next()) {
        auto geometry = std::make_unique<collada::Geometry>();
        if (interpret_geometry(this, geometry.get(), child)) {
            library->geometries.push_back(std::move(geometry));
        }
    }
    return true;
}

bool ColladaLoader::interpret_animation_library(collada::AnimationLibrary* library, XMLTagElement* tag) {
    if (!options->first) {
        tag->get_attribute("id", library->id);
        tag->get_attribute("name", library->name);
    }
    auto iterator = tag->tag_elements("animation");
    while (auto* child = iterator.next()) {
        auto animation = std::make_unique<collada::Animation>();
        interpret_animation(animation.get(), child);
        library->animations.push_back(std::move(animation));
    }
    return true;
}

bool ColladaLoader::interpret_material_library(collada::MaterialLibrary* library, XMLTagElement* tag) {
    if (!options->first) {
        tag->get_attribute("id", library->id);
        tag->get_attribute("name", library->name);
    }
    auto iterator = tag->tag_elements("material");
    while (auto* child = iterator.next()) {
        auto material = std::make_unique<collada::Material>();
        child->get_attribute("id", material->id);
        child->get_attribute("name", material->name);
        auto keep = true;
        if (auto* instance_effect = child->find_tag_element("instance_effect")) {
            keep = instance_effect->get_attribute("url", material->effect_url);
        }
        if (keep) {
            library->materials.push_back(std::move(material));
        }
    }
    return true;
}

bool ColladaLoader::interpret_effect_library(collada::EffectLibrary* library, XMLTagElement* tag) {
    if (!options->first) {
        tag->get_attribute("id", library->id);
        tag->get_attribute("name", library->name);
    }
    auto iterator = tag->tag_elements("effect");
    while (auto* child = iterator.next()) {
        auto effect = std::make_unique<collada::Effect>();
        if (interpret_effect(effect.get(), child)) {
            library->effects.push_back(std::move(effect));
        }
    }
    return true;
}

bool ColladaLoader::interpret_scene(ColladaDocument* document, XMLTagElement* tag) {
    auto* instance = tag->find_tag_element("instance_visual_scene");
    if (instance == nullptr) {
        return true;
    }
    if (document->scene != nullptr) {
        report_error("Only one instance_visual_scene allowed");
        return false;
    }
    document->scene = std::make_unique<collada::InstanceVisualScene>();
    if (!instance->get_attribute("url", document->scene->url) || document->scene->url.empty()) {
        report_error("Incomplete instance_visual_scene");
        return false;
    }
    instance->get_attribute("sid", document->scene->sid);
    instance->get_attribute("name", document->scene->name);
    return true;
}

bool ColladaLoader::interpret_animation(collada::Animation* animation, XMLTagElement* tag) {
    if (!options->first) {
        tag->get_attribute("id", animation->id);
        tag->get_attribute("name", animation->name);
    }
    auto children = tag->tag_elements("animation");
    while (auto* child = children.next()) {
        auto nested = std::make_unique<collada::Animation>();
        interpret_animation(nested.get(), child);
        animation->animations.push_back(std::move(nested));
    }
    auto sources = tag->tag_elements("source");
    while (auto* child = sources.next()) {
        auto source = std::make_unique<collada::Source>();
        if (interpret_source(source.get(), child)) {
            animation->sources.push_back(std::move(source));
        }
    }
    auto samplers = tag->tag_elements("sampler");
    while (auto* child = samplers.next()) {
        auto sampler = std::make_unique<collada::Sampler>();
        child->get_attribute("id", sampler->id);
        auto inputs = child->tag_elements("input");
        while (auto* input_tag = inputs.next()) {
            auto input = collada::make_default_initialized<collada::Input>();
            input_tag->get_attribute("semantic", input->semantic);
            input_tag->get_attribute("source", input->source);
            input->has_offset = input_tag->get_uint32_attribute("offset", input->offset);
            sampler->inputs.push_back(std::move(input));
        }
        animation->samplers.push_back(std::move(sampler));
    }
    auto channels = tag->tag_elements("channel");
    while (auto* child = channels.next()) {
        auto channel = std::make_unique<collada::Channel>();
        if (child->get_attribute("source", channel->source) && child->get_attribute("target", channel->target)) {
            animation->channels.push_back(std::move(channel));
        } else {
            report_error("Invalid channel");
        }
    }
    return true;
}

bool ColladaLoader::interpret_light(collada::Light* light, XMLTagElement* tag) {
    if (!tag->get_attribute("id", light->id)) {
        report_error("Invalid or missing id in <light>");
        return false;
    }
    tag->get_attribute("name", light->name);
    auto* technique = tag->find_tag_element("technique_common");
    if (technique == nullptr) {
        return true;
    }
    auto read_color = [&](XMLTagElement* shape) {
        auto* color_tag = shape->find_tag_element("color");
        if (color_tag == nullptr) {
            return true;
        }
        std::array<double, 3> color;
        auto const* text = color_tag->text();
        if (!parse_float_list(color_tag->line, text == nullptr ? nullptr : text->c_str(), 3, color.data())) {
            return false;
        }
        light->color = color;
        light->has_color = true;
        return true;
    };
    if (auto* point = technique->find_tag_element("point")) {
        light->type = collada::LightType::point;
        return read_color(point);
    }
    auto* spot = technique->find_tag_element("spot");
    if (spot == nullptr) {
        return true;
    }
    light->type = collada::LightType::spot;
    if (!read_color(spot)) {
        return false;
    }
    auto* falloff = spot->find_tag_element("falloff_angle");
    if (falloff == nullptr) {
        return true;
    }
    auto const* text = falloff->text();
    double angle;
    if (!parse_float_list(falloff->line, text == nullptr ? nullptr : text->c_str(), 1, &angle)) {
        return false;
    }
    light->falloff_angle = angle;
    light->has_falloff_angle = true;
    return true;
}

bool ColladaLoader::read_transform_values(XMLTagElement* tag, collada::Transform& transform, std::uint64_t count, double* values,
                                         char const* missing_message, char const* invalid_message) {
    tag->get_attribute("sid", transform.sid);
    auto const* text = tag->text();
    if (text == nullptr) {
        report_error(missing_message);
        return false;
    }
    if (!parse_float_list(tag->line, text->c_str(), count, values)) {
        report_error(invalid_message);
        return false;
    }
    return true;
}

bool ColladaLoader::interpret_matrix_transform(collada::MatrixTransform* transform, XMLTagElement* tag) {
    tag->get_attribute("sid", transform->sid);
    auto const* text = tag->text();
    if (text == nullptr || !parse_float_list(tag->line, text->c_str(), 16, transform->values.data())) {
        report_error("Invalid matrix");
        return false;
    }
    auto& values = transform->values;
    std::swap(values[1], values[4]);
    std::swap(values[2], values[8]);
    std::swap(values[3], values[12]);
    std::swap(values[6], values[9]);
    std::swap(values[7], values[13]);
    std::swap(values[11], values[14]);
    return true;
}

void ColladaLoader::interpret_instance_urls(XMLTagElement* tag, char const* name, std::vector<std::unique_ptr<collada::InstanceUrl>>& instances) {
    auto iterator = tag->tag_elements(name);
    while (auto* child = iterator.next()) {
        auto instance = std::make_unique<collada::InstanceUrl>();
        if (child->get_attribute("url", instance->url)) {
            instances.push_back(std::move(instance));
        }
    }
}

bool ColladaLoader::interpret_node(collada::Node* node, XMLTagElement* tag) {
    collada::PooledString type_text(this);
    tag->get_attribute("id", node->id);
    tag->get_attribute("name", node->name);
    tag->get_attribute("sid", node->sid);
    if (tag->get_attribute("type", type_text.value())) {
        auto const& type = type_text.value();
        if (type == "NODE") {
            node->type = collada::NodeType::node;
        } else if (type == "JOINT") {
            node->type = collada::NodeType::joint;
        } else {
            report_warning("Unknown node type in interpreteNodeTag");
            return false;
        }
    }
    if (!interpret_transforms(tag, node->transforms)) {
        return false;
    }
    if (auto* asset_tag = tag->find_tag_element("asset")) {
        if (node->asset == nullptr) {
            node->asset = std::make_unique<collada::Asset>();
        }
        if (!interpret_asset(node->asset.get(), asset_tag)) {
            return false;
        }
    }
    interpret_instance_urls(tag, "instance_camera", node->instance_cameras);
    auto geometries = tag->tag_elements("instance_geometry");
    while (auto* child = geometries.next()) {
        auto instance = std::make_unique<collada::InstanceGeometry>();
        if (interpret_instance_geometry(this, instance.get(), child)) {
            node->instance_geometries.push_back(std::move(instance));
        }
    }
    auto controllers = tag->tag_elements("instance_controller");
    while (auto* child = controllers.next()) {
        auto instance = std::make_unique<collada::InstanceController>();
        if (interpret_instance_controller(this, instance.get(), child)) {
            node->instance_controllers.push_back(std::move(instance));
        }
    }
    interpret_instance_urls(tag, "instance_light", node->instance_lights);
    auto nodes = tag->tag_elements("instance_node");
    while (auto* child = nodes.next()) {
        auto instance = std::make_unique<collada::InstanceUrl>();
        if (child->get_attribute("url", instance->url)) {
            node->instance_nodes.push_back(std::move(instance));
        } else {
            report_warning("Invalid instance_node url");
        }
    }
    auto children = tag->tag_elements("node");
    while (auto* child = children.next()) {
        auto nested = collada::make_default_initialized<collada::Node>();
        if (interpret_node(nested.get(), child)) {
            node->children.push_back(std::move(nested));
        }
    }
    return true;
}

bool ColladaLoader::interpret_bind_material(collada::BindMaterial* bind_material, XMLTagElement* tag) {
    auto* technique = tag->find_tag_element("technique_common");
    if (technique == nullptr) {
        return true;
    }
    auto iterator = technique->tag_elements("instance_material");
    while (auto* child = iterator.next()) {
        auto instance = std::make_unique<collada::InstanceMaterial>();
        if (!options->first) {
            child->get_attribute("sid", instance->sid);
            child->get_attribute("name", instance->name);
        }
        if (!child->get_attribute("symbol", instance->symbol)) {
            report_warning("Invalid instance_material symbol");
        } else if (!child->get_attribute("target", instance->target)) {
            report_warning("Invalid instance_material target");
        } else {
            bind_material->instance_materials.push_back(std::move(instance));
        }
    }
    return true;
}

bool ColladaLoader::interpret_effect(collada::Effect* effect, XMLTagElement* tag) {
    if (!tag->get_attribute("id", effect->id)) {
        report_error("Invalid or missing id in <effect>");
        return false;
    }
    if (!options->first) {
        tag->get_attribute("name", effect->name);
    }
    auto* profile = tag->find_tag_element("profile_COMMON");
    if (profile == nullptr) {
        return true;
    }
    auto parameters = profile->tag_elements("newparam");
    while (auto* child = parameters.next()) {
        auto parameter = std::make_unique<collada::NewParam>();
        if (interpret_new_param(this, parameter.get(), child)) {
            effect->new_params.push_back(std::move(parameter));
        }
    }
    auto* technique = profile->find_tag_element("technique");
    if (technique == nullptr) {
        return true;
    }
    if (auto* lambert = technique->find_tag_element("lambert")) {
        effect->lambert = collada::make_default_initialized<collada::Shading>();
        if (!interpret_shading(effect->lambert.get(), lambert)) {
            effect->lambert.reset();
            return false;
        }
    }
    if (auto* phong = technique->find_tag_element("phong")) {
        effect->phong = collada::make_default_initialized<collada::Shading>();
        if (!interpret_shading(effect->phong.get(), phong)) {
            effect->phong.reset();
            return false;
        }
    }
    auto* blinn = technique->find_tag_element("blinn");
    if (blinn == nullptr) {
        return true;
    }
    effect->blinn = collada::make_default_initialized<collada::Shading>();
    if (!interpret_shading(effect->blinn.get(), blinn)) {
        effect->blinn.reset();
        return false;
    }
    return true;
}

bool ColladaLoader::interpret_shading(collada::Shading* shading, XMLTagElement* tag) {
    if (auto* diffuse = tag->find_tag_element("diffuse")) {
        if (!interpret_color_or_texture(this, &shading->diffuse, diffuse)) {
            return false;
        }
    }
    if (auto* ambient = tag->find_tag_element("ambient")) {
        if (!interpret_color_or_texture(this, &shading->ambient, ambient)) {
            return false;
        }
    }
    if (auto* specular = tag->find_tag_element("specular")) {
        if (!interpret_color_or_texture(this, &shading->specular, specular)) {
            return false;
        }
    }
    auto* shininess = tag->find_tag_element("shininess");
    if (shininess == nullptr) {
        return true;
    }
    auto* value = shininess->find_tag_element("float");
    if (value == nullptr) {
        return true;
    }
    auto const* text = value->text();
    if (text == nullptr) {
        report_error("Invalid value in float tag");
        return true;
    }
    if (!parse_float_list(value->line, text->c_str(), 1, &shading->shininess)) {
        return false;
    }
    shading->has_shininess = true;
    return true;
}
}
