#pragma once

namespace nolimits {

struct WarningFlagScope {
    bool& flag;
    bool previous;

    explicit WarningFlagScope(bool& flag) : flag(flag), previous(flag) {
        flag = true;
    }

    WarningFlagScope(WarningFlagScope const&) = delete;
    WarningFlagScope& operator=(WarningFlagScope const&) = delete;

    ~WarningFlagScope() {
        flag = previous;
    }
};

}
