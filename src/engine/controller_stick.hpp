#pragma once

namespace engine {
struct ControllerStick {
    float x = 0;
    float y = 0;
    float length = 0;
    float angle = 0;

    void update_polar();
    bool is_active() const;
    bool differs(ControllerStick const& other) const;
};
}
