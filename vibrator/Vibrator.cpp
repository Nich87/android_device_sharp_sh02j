// SPDX-License-Identifier: Apache-2.0
#include <aidl/android/hardware/vibrator/BnVibrator.h>
#include <android-base/file.h>
#include "../Service.h"

using namespace aidl::android::hardware::vibrator;
using Status = ndk::ScopedAStatus;
using Callback = const std::shared_ptr<IVibratorCallback>&;

class Vibrator final : public BnVibrator {
    static Status unsupported() { return Status::fromExceptionCode(EX_UNSUPPORTED_OPERATION); }
    static Status enable(int32_t ms) {
        if (!android::base::WriteStringToFile(std::to_string(ms),
                                              "/sys/class/timed_output/vibrator/enable")) {
            PLOG(ERROR) << "timed_output enable";
            return Status::fromExceptionCode(EX_ILLEGAL_STATE);
        }
        return Status::ok();
    }
    Status getCapabilities(int32_t* caps) override {
        *caps = 0;
        return Status::ok();
    }
    Status off() override { return enable(0); }
    Status on(int32_t ms, Callback cb) override {
        if (cb) return unsupported();
        if (ms <= 0) return Status::fromExceptionCode(EX_ILLEGAL_ARGUMENT);
        return enable(ms);
    }
    Status getSupportedEffects(std::vector<Effect>* out) override {
        out->clear(); // Use framework waveform fallbacks.
        return Status::ok();
    }
    Status perform(Effect, EffectStrength, Callback, int32_t*) override { return unsupported(); }
    Status setAmplitude(float) override { return unsupported(); }
    Status setExternalControl(bool) override { return unsupported(); }
    Status getCompositionDelayMax(int32_t*) override { return unsupported(); }
    Status getCompositionSizeMax(int32_t*) override { return unsupported(); }
    Status getSupportedPrimitives(std::vector<CompositePrimitive>*) override { return unsupported(); }
    Status getPrimitiveDuration(CompositePrimitive, int32_t*) override { return unsupported(); }
    Status compose(const std::vector<CompositeEffect>&, Callback) override { return unsupported(); }
    Status getSupportedAlwaysOnEffects(std::vector<Effect>*) override { return unsupported(); }
    Status alwaysOnEnable(int32_t, Effect, EffectStrength) override { return unsupported(); }
    Status alwaysOnDisable(int32_t) override { return unsupported(); }
};

int main() { return serve<Vibrator>(); }
