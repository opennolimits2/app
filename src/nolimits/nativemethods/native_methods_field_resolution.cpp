#include "nolimits/nativemethods/native_methods.hpp"

#include "engine/nlvm/native_field_resolution.hpp"

namespace nolimits {
engine::nlvm::ClassName& block_class_name() {
    static engine::nlvm::ClassName name(engine::nlvm::ClassNameText{.text = "com/nolimitscoaster/Block", .length = 25});
    return name;
}

engine::nlvm::ClassName& editor_class_name() {
    static engine::nlvm::ClassName name(engine::nlvm::ClassNameText{.text = "com/nolimitscoaster/Editor", .length = 26});
    return name;
}

engine::nlvm::ClassName& entity_class_name() {
    static engine::nlvm::ClassName name(engine::nlvm::ClassNameText{.text = "com/nolimitscoaster/Entity", .length = 26});
    return name;
}

engine::nlvm::ClassName& entity_message_class_name() {
    static engine::nlvm::ClassName name(engine::nlvm::ClassNameText{.text = "com/nolimitscoaster/EntityMessage", .length = 33});
    return name;
}

engine::nlvm::ClassName& interaction_object_class_name() {
    static engine::nlvm::ClassName name(engine::nlvm::ClassNameText{.text = "com/nolimitscoaster/InteractionObject", .length = 37});
    return name;
}

engine::nlvm::ClassName& no_limits_class_name() {
    static engine::nlvm::ClassName name(engine::nlvm::ClassNameText{.text = "com/nolimitscoaster/NoLimits", .length = 28});
    return name;
}

engine::nlvm::ClassName& park_class_name() {
    static engine::nlvm::ClassName name(engine::nlvm::ClassNameText{.text = "com/nolimitscoaster/Park", .length = 24});
    return name;
}

engine::nlvm::ClassName& scene_object_element_class_name() {
    static engine::nlvm::ClassName name(engine::nlvm::ClassNameText{.text = "com/nolimitscoaster/SceneObjectElement", .length = 38});
    return name;
}

engine::nlvm::ClassName& scene_object_light_class_name() {
    static engine::nlvm::ClassName name(engine::nlvm::ClassNameText{.text = "com/nolimitscoaster/SceneObjectLight", .length = 36});
    return name;
}

engine::nlvm::ClassName& simulator_class_name() {
    static engine::nlvm::ClassName name(engine::nlvm::ClassNameText{.text = "com/nolimitscoaster/Simulator", .length = 29});
    return name;
}

engine::nlvm::ClassName& special_track_class_name() {
    static engine::nlvm::ClassName name(engine::nlvm::ClassNameText{.text = "com/nolimitscoaster/SpecialTrack", .length = 32});
    return name;
}

engine::nlvm::ClassName& static_sound_class_name() {
    static engine::nlvm::ClassName name(engine::nlvm::ClassNameText{.text = "com/nolimitscoaster/StaticSound", .length = 31});
    return name;
}

engine::nlvm::ClassName& streamed_sound_class_name() {
    static engine::nlvm::ClassName name(engine::nlvm::ClassNameText{.text = "com/nolimitscoaster/StreamedSound", .length = 33});
    return name;
}

engine::nlvm::ClassName& streamed_video_class_name() {
    static engine::nlvm::ClassName name(engine::nlvm::ClassNameText{.text = "com/nolimitscoaster/StreamedVideo", .length = 33});
    return name;
}

engine::nlvm::ClassName& track_position_class_name() {
    static engine::nlvm::ClassName name(engine::nlvm::ClassNameText{.text = "com/nolimitscoaster/TrackPos", .length = 28});
    return name;
}

engine::nlvm::ClassName& train_class_name() {
    static engine::nlvm::ClassName name(engine::nlvm::ClassNameText{.text = "com/nolimitscoaster/Train", .length = 25});
    return name;
}

engine::nlvm::IntegerFieldReference& block_coaster_id_field() {
    static engine::nlvm::IntegerFieldReference field("m_nCoasterId", "I");
    return field;
}

engine::nlvm::IntegerFieldReference& block_section_id_field() {
    static engine::nlvm::IntegerFieldReference field("m_nSectionId", "I");
    return field;
}

engine::nlvm::IntegerFieldReference& entity_id_field() {
    static engine::nlvm::IntegerFieldReference field("m_nEntityId", "I");
    return field;
}

engine::nlvm::IntegerFieldReference& entity_message_i0_field() {
    static engine::nlvm::IntegerFieldReference field("i0", "I");
    return field;
}

engine::nlvm::IntegerFieldReference& entity_message_i1_field() {
    static engine::nlvm::IntegerFieldReference field("i1", "I");
    return field;
}

engine::nlvm::IntegerFieldReference& entity_message_i2_field() {
    static engine::nlvm::IntegerFieldReference field("i2", "I");
    return field;
}

engine::nlvm::IntegerFieldReference& scene_object_element_entity_id_field() {
    static engine::nlvm::IntegerFieldReference field("m_nEntityId", "I");
    return field;
}

engine::nlvm::IntegerFieldReference& scene_object_element_element_index_field() {
    static engine::nlvm::IntegerFieldReference field("m_nElemIndex", "I");
    return field;
}

engine::nlvm::IntegerFieldReference& scene_object_light_scene_object_entity_field() {
    static engine::nlvm::IntegerFieldReference field("m_nSceneObjectEntity", "I");
    return field;
}

engine::nlvm::IntegerFieldReference& scene_object_light_light_index_field() {
    static engine::nlvm::IntegerFieldReference field("m_nLightIndex", "I");
    return field;
}

engine::nlvm::ObjectFieldReference& editor_park_field() {
    static engine::nlvm::ObjectFieldReference field("m_aPark", "Lcom/nolimitscoaster/Park;");
    return field;
}

engine::nlvm::DoubleFieldReference& track_position_step_coord_field() {
    static engine::nlvm::DoubleFieldReference field("m_fStepCoord", "D");
    return field;
}

engine::nlvm::IntegerFieldReference& track_position_coaster_entity_id_field() {
    static engine::nlvm::IntegerFieldReference field("m_nCoasterEntityId", "I");
    return field;
}

engine::nlvm::IntegerFieldReference& track_position_track_index_field() {
    static engine::nlvm::IntegerFieldReference field("m_nTrackIndex", "I");
    return field;
}

engine::nlvm::BooleanFieldReference& interaction_object_active_field() {
    static engine::nlvm::BooleanFieldReference field("m_bActive", "Z");
    return field;
}

engine::nlvm::BooleanFieldReference& interaction_object_enabled_field() {
    static engine::nlvm::BooleanFieldReference field("m_bEnabled", "Z");
    return field;
}

engine::nlvm::IntegerFieldReference& special_track_special_track_index_field() {
    static engine::nlvm::IntegerFieldReference field("m_nSpTrackIndex", "I");
    return field;
}

engine::nlvm::IntegerFieldReference& special_track_coaster_entity_id_field() {
    static engine::nlvm::IntegerFieldReference field("m_nCoasterEntityId", "I");
    return field;
}

engine::nlvm::ObjectFieldReference& special_track_coaster_field() {
    static engine::nlvm::ObjectFieldReference field("m_aCoaster", "Lcom/nolimitscoaster/Coaster;");
    return field;
}

engine::nlvm::IntegerFieldReference& train_coaster_entity_id_field() {
    static engine::nlvm::IntegerFieldReference field("m_nCoasterEntityId", "I");
    return field;
}

engine::nlvm::IntegerFieldReference& train_train_index_field() {
    static engine::nlvm::IntegerFieldReference field("m_nTrainIndex", "I");
    return field;
}

engine::nlvm::ObjectFieldReference& train_onboard_sound_field() {
    static engine::nlvm::ObjectFieldReference field("m_aOnboardSound", "Lcom/nolimitscoaster/StreamedSound;");
    return field;
}

engine::nlvm::ObjectFieldReference& no_limits_editor_field() {
    static engine::nlvm::ObjectFieldReference field("ms_aEditor", "Lcom/nolimitscoaster/Editor;");
    return field;
}

engine::nlvm::ObjectFieldReference& no_limits_simulator_field() {
    static engine::nlvm::ObjectFieldReference field("ms_aSimulator", "Lcom/nolimitscoaster/Simulator;");
    return field;
}
}

namespace nolimits::nativemethods::com::nolimitscoaster {
using engine::nlvm::VirtualMachine;

void Block::resolve_fields(VirtualMachine* machine) {
    coaster = machine->find_integer_field(&block_class_name(), &block_coaster_id_field());
    section = machine->find_integer_field(&block_class_name(), &block_section_id_field());
}

void Coaster::resolve_fields(VirtualMachine* machine) {
    entity = machine->find_integer_field(&entity_class_name(), &entity_id_field());
    vector3f_fields.resolve(machine);
    track_pos_coaster = machine->find_integer_field(&track_position_class_name(), &track_position_coaster_entity_id_field());
    track_pos_track_index = machine->find_integer_field(&track_position_class_name(), &track_position_track_index_field());
    track_pos_position = machine->find_double_field(&track_position_class_name(), &track_position_step_coord_field());
}

void Experimental::resolve_fields(VirtualMachine* machine) {
    matrix_fields.resolve(machine);
    vector4f_fields.resolve(machine);
    vector3f_fields.resolve(machine);
    entity = machine->find_integer_field(&entity_class_name(), &entity_id_field());
}

void ExternalRideView::resolve_fields(VirtualMachine* machine) {
    entity = machine->find_integer_field(&entity_class_name(), &entity_id_field());
    matrix_fields.resolve(machine);
    vector3f_fields.resolve(machine);
}

void InteractionObject::resolve_fields(VirtualMachine* machine) {
    entity = machine->find_integer_field(&entity_class_name(), &entity_id_field());
    active = machine->find_boolean_field(&interaction_object_class_name(), &interaction_object_active_field());
    enabled = machine->find_boolean_field(&interaction_object_class_name(), &interaction_object_enabled_field());
    vector3f_fields.resolve(machine);
}

void NoLimits::resolve_fields(VirtualMachine* machine) {
    editor = machine->find_static_object_field(&no_limits_class_name(), &no_limits_editor_field());
    simulator = machine->find_static_object_field(&no_limits_class_name(), &no_limits_simulator_field());
}

void SceneObject::resolve_fields(VirtualMachine* machine) {
    entity = machine->find_integer_field(&entity_class_name(), &entity_id_field());
    vector3f_fields.resolve(machine);
    vector4f_fields.resolve(machine);
    matrix_fields.resolve(machine);
}

void SceneObjectElement::resolve_fields(VirtualMachine* machine) {
    entity = machine->find_integer_field(&scene_object_element_class_name(), &scene_object_element_entity_id_field());
    element = machine->find_integer_field(&scene_object_element_class_name(), &scene_object_element_element_index_field());
    vector3f_fields.resolve(machine);
    vector4f_fields.resolve(machine);
    matrix_fields.resolve(machine);
}

void SceneObjectLight::resolve_fields(VirtualMachine* machine) {
    entity = machine->find_integer_field(&scene_object_light_class_name(), &scene_object_light_scene_object_entity_field());
    light = machine->find_integer_field(&scene_object_light_class_name(), &scene_object_light_light_index_field());
    vector3f_fields.resolve(machine);
}

void Simulator::resolve_fields(VirtualMachine* machine) {
    vector3f_fields.resolve(machine);
    matrix_fields.resolve(machine);
    track_pos_coaster = machine->find_integer_field(&track_position_class_name(), &track_position_coaster_entity_id_field());
    track_pos_track_index = machine->find_integer_field(&track_position_class_name(), &track_position_track_index_field());
    track_pos_position = machine->find_double_field(&track_position_class_name(), &track_position_step_coord_field());
}

void SpecialTrack::resolve_fields(VirtualMachine* machine) {
    special_track_index =
        machine->find_integer_field(&special_track_class_name(), &special_track_special_track_index_field());
    coaster = machine->find_integer_field(&special_track_class_name(), &special_track_coaster_entity_id_field());
    coaster_object = machine->find_object_field(&special_track_class_name(), &special_track_coaster_field());
    matrix_fields.resolve(machine);
}

void TrackPos::resolve_fields(VirtualMachine* machine) {
    coaster = machine->find_integer_field(&track_position_class_name(), &track_position_coaster_entity_id_field());
    track_index = machine->find_integer_field(&track_position_class_name(), &track_position_track_index_field());
    position = machine->find_double_field(&track_position_class_name(), &track_position_step_coord_field());
    vector3f_fields.resolve(machine);
    matrix_fields.resolve(machine);
}

void TrackTrigger::resolve_fields(VirtualMachine* machine) {
    entity = machine->find_integer_field(&entity_class_name(), &entity_id_field());
    message_type = machine->find_integer_field(&entity_message_class_name(), &entity_message_i0_field());
    message_source = machine->find_integer_field(&entity_message_class_name(), &entity_message_i1_field());
    message_train = machine->find_integer_field(&entity_message_class_name(), &entity_message_i2_field());
}

void Train::resolve_fields(VirtualMachine* machine) {
    coaster = machine->find_integer_field(&train_class_name(), &train_coaster_entity_id_field());
    train_index = machine->find_integer_field(&train_class_name(), &train_train_index_field());
    onboard_sound = machine->find_object_field(&train_class_name(), &train_onboard_sound_field());
    matrix_fields.resolve(machine);
    vector3f_fields.resolve(machine);
}

void Editor_::GetPark::resolve_fields(VirtualMachine* machine) {
    park = machine->find_object_field(&editor_class_name(), &editor_park_field());
}

template <>
void Tools_::ConvertToLinearFromSrgb<false>::resolve_fields(VirtualMachine* machine) {
    vector3f_fields.resolve(machine);
}

template <>
void Tools_::ConvertToLinearFromSrgb<true>::resolve_fields(VirtualMachine* machine) {
    vector4f_fields.resolve(machine);
}
}
