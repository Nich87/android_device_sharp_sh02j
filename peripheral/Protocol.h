// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <binder/Binder.h>
#include <binder/Parcel.h>
#include <binder/ProcessState.h>
#include <utils/String16.h>
#include <map>
#include <string>

#include "pm-service.h"

namespace pm {
inline constexpr char kDriver[] = "/dev/vndbinder";
inline const android::String16 kService("vendor.qcom.PeripheralManager");
inline const android::String16 kManager("vendor.qcom.IPeripheralManager");
// The missing 'h' is part of Qualcomm's callback descriptor.
inline const android::String16 kCallback("com.qualcomm.IPeriperalManagerCb");

enum Operation : uint32_t {
    Register = android::IBinder::FIRST_CALL_TRANSACTION,
    Unregister,
    Connect,
    Disconnect,
    Acknowledge,
    Shutdown,
};
constexpr uint32_t kNotify = android::IBinder::FIRST_CALL_TRANSACTION;

inline bool validEvent(int32_t value) {
    return value >= EVENT_PERIPH_GOING_OFFLINE && value <= EVENT_PERIPH_IS_ONLINE;
}

std::map<std::string, std::string> discover();
}  // namespace pm
