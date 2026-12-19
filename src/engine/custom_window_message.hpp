#pragma once

#include "engine/ref_object.hpp"

namespace engine {

struct CustomWindowMessage : RefObject {
};

struct DefaultAudioDeviceChangedMessage : CustomWindowMessage {
};

}
