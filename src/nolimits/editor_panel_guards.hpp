#pragma once

namespace nolimits {

struct FlagGuard {
    bool& flag;
    bool previous;

    explicit FlagGuard(bool& guarded) : flag(guarded), previous(guarded) {
        flag = true;
    }

    ~FlagGuard() {
        flag = previous;
    }
};

}
