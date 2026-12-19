#pragma once

namespace engine {

struct FootStepSound {
    virtual ~FootStepSound() = default;
    virtual void play(float new_volume) = 0;
};

}
