#include "engine/shader_program.hpp"

namespace engine {
void TcModStage::reset() {
    type = TcModType::scroll;
    wave_function = WaveFunction::sine;
    parameters = {};
}

void TcModStage::set_rotate(float degree_frequency) {
    parameters = {degree_frequency, 0, 0, 0, 0, 0};
    type = TcModType::rotate;
    wave_function = WaveFunction::sine;
}

void TcModStage::set_scale(float scale_s, float scale_t) {
    parameters = {scale_s, scale_t, 0, 0, 0, 0};
    type = TcModType::scale;
    wave_function = WaveFunction::sine;
}

void TcModStage::set_scroll(float speed_s, float speed_t) {
    parameters = {speed_s, speed_t, 0, 0, 0, 0};
    type = TcModType::scroll;
    wave_function = WaveFunction::sine;
}

void TcModStage::set_stretch(WaveFunction function, float base, float amplitude, float phase, float frequency) {
    parameters = {base, amplitude, phase, frequency, 0, 0};
    wave_function = function;
    type = TcModType::stretch;
}

void TcModStage::set_transform(Vector3<float> const& a, Vector3<float> const& b) {
    parameters = {};
    type = TcModType::transform;
    wave_function = WaveFunction::sine;
    parameters[0] = a.x;
    parameters[1] = a.y;
    parameters[2] = a.z;
    parameters[3] = b.x;
    parameters[4] = b.y;
    parameters[5] = b.z;
}

void TcModStage::set_turbulence(float spread, float amplitude, float phase, float frequency) {
    parameters = {spread, amplitude, phase, frequency, 0, 0};
    type = TcModType::turbulence;
    wave_function = WaveFunction::sine;
}

void TcModStage::set_dynamic_scroll(float factor_s, float factor_t) {
    parameters = {factor_s, factor_t, 0, 0, 0, 0};
    type = TcModType::dynamic_scroll;
    wave_function = WaveFunction::sine;
}

void TcModStage::set_object_scale(Vector3<float> const& a, Vector3<float> const& b) {
    parameters = {};
    type = TcModType::object_scale;
    wave_function = WaveFunction::sine;
    parameters[0] = a.x;
    parameters[1] = a.y;
    parameters[2] = a.z;
    parameters[3] = b.x;
    parameters[4] = b.y;
    parameters[5] = b.z;
}

void TcModStage::set_object_offset(Vector3<float> const& a, Vector3<float> const& b) {
    parameters = {};
    type = TcModType::object_offset;
    wave_function = WaveFunction::sine;
    parameters[0] = a.x;
    parameters[1] = a.y;
    parameters[2] = a.z;
    parameters[3] = b.x;
    parameters[4] = b.y;
    parameters[5] = b.z;
}

void TcModStage::copy_from(TcModStage const& other) {
    auto copied_parameters = other.parameters;
    auto copied_type = other.type;
    auto copied_wave_function = other.wave_function;
    parameters = copied_parameters;
    type = copied_type;
    wave_function = copied_wave_function;
}

bool TcModStage::differs(TcModStage const& other) const {
    if (wave_function != other.wave_function) {
        return true;
    }
    if (type != other.type) {
        return true;
    }
    return parameters != other.parameters;
}
}
