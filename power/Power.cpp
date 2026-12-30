// SPDX-License-Identifier: Apache-2.0
#include <aidl/android/hardware/power/BnPower.h>
#include <android-base/properties.h>
#include <perfmgr/HintManager.h>
#include <algorithm>
#include "../Service.h"

using namespace aidl::android::hardware::power;
using Status = ndk::ScopedAStatus;

class Power final : public BnPower {
    std::unique_ptr<android::perfmgr::HintManager> hints =
            android::perfmgr::HintManager::GetFromJSON("/vendor/etc/powerhint.json");

    // init sets the governor and its idle defaults at boot_completed.
    bool ready() const {
        return hints && android::base::GetBoolProperty("vendor.powerhal.init", false);
    }
    Status isModeSupported(Mode mode, bool* result) override {
        *result = hints && mode == Mode::LAUNCH;
        return Status::ok();
    }
    Status isBoostSupported(Boost boost, bool* result) override {
        *result = hints && boost == Boost::INTERACTION;
        return Status::ok();
    }
    Status setMode(Mode mode, bool enabled) override {
        if (ready() && mode == Mode::LAUNCH) {
            if (enabled) hints->DoHint("LAUNCH");
            else hints->EndHint("LAUNCH");
        }
        return Status::ok();
    }
    Status setBoost(Boost boost, int32_t ms) override {
        if (ready() && boost == Boost::INTERACTION) {
            if (ms < 0) hints->EndHint("INTERACTION");
            else if (!ms) hints->DoHint("INTERACTION");
            else hints->DoHint("INTERACTION", std::chrono::milliseconds(std::min(ms, 1000)));
        }
        return Status::ok();
    }
};

int main() { return serve<Power>(); }
