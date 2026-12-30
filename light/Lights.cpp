// SPDX-License-Identifier: Apache-2.0
#include <aidl/android/hardware/light/BnLights.h>
#include <android-base/file.h>
#include <algorithm>
#include <array>
#include "../Service.h"

using namespace aidl::android::hardware::light;
using Status = ndk::ScopedAStatus;

namespace {
constexpr std::array<LightType, 4> types = {
    LightType::BACKLIGHT, LightType::BATTERY, LightType::NOTIFICATIONS, LightType::ATTENTION
};

bool writeLed(const std::string& node, int value) {
    if (android::base::WriteStringToFile(std::to_string(value), "/sys/class/leds/" + node))
        return true;
    PLOG(ERROR) << node << " = " << value;
    return false;
}

bool applyRgb(const HwLightState& state) {
    constexpr const char* channels[] = {"red/", "green/", "blue/"};
    const bool flash = state.flashMode != FlashMode::NONE && state.flashOnMs > 0 &&
                       state.flashOffMs > 0 && (state.color & 0xffffff);
    // AN32180A exposes one SHUB PWM gate shared by all channels.
    if (!writeLed("red/blink", 0)) return false;
    for (int i = 0; i < 3; ++i) {
        const std::string channel = channels[i];
        int level = (state.color >> (16 - 8 * i)) & 255;
        if (!writeLed(channel + "brightness", flash ? 0 : level)) return false;
        if (flash && !writeLed(channel + "blink_brightness", level)) return false;
    }
    if (!flash) return true;
    // 100 ms ticks. Each phase must be 1..99 and the sum at most 100.
    // Shorten the old high phase first to make room for a new low phase.
    int high = std::clamp(state.flashOnMs / 100, 1, 99);
    int low = std::clamp(state.flashOffMs / 100, 1, 100 - high);
    return writeLed("red/pause_hi", 1) && writeLed("red/pause_lo", low) &&
           writeLed("red/pause_hi", high) && writeLed("red/blink", 1);
}

class Lights final : public BnLights {
    std::array<HwLightState, types.size()> states{};

    Status getLights(std::vector<HwLight>* out) override {
        out->clear();
        for (LightType type : types) out->push_back({static_cast<int>(type), 1, type});
        return Status::ok();
    }
    Status setLightState(int id, const HwLightState& state) override {
        auto it = std::find_if(types.begin(), types.end(),
                               [id](LightType t) { return static_cast<int>(t) == id; });
        if (it == types.end()) return Status::fromExceptionCode(EX_UNSUPPORTED_OPERATION);
        bool ok;
        if (*it == LightType::BACKLIGHT) {
            const unsigned c = state.color & 0xffffff;
            const unsigned y = (77 * (c >> 16) + 150 * ((c >> 8) & 255) + 29 * (c & 255)) >> 8;
            ok = writeLed("lcd-backlight/brightness", c ? std::max(1u, y) : 0);
        } else {
            states[it - types.begin()] = state;
            // Restore the next active indication when a higher priority one clears.
            size_t selected = states.size() - 1;
            while (selected > 1 && !(states[selected].color & 0xffffff)) --selected;
            ok = applyRgb(states[selected]);
        }
        return ok ? Status::ok() : Status::fromExceptionCode(EX_ILLEGAL_STATE);
    }
};
} // namespace

int main() { return serve<Lights>(); }
