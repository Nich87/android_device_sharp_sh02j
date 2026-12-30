// SPDX-License-Identifier: Apache-2.0
#pragma once
#include <android/binder_manager.h>
#include <android/binder_process.h>
#include <android-base/logging.h>

template <typename Service>
int serve() {
    // Serialize sysfs access, including the common RGB blink controller.
    ABinderProcess_setThreadPoolMaxThreadCount(0);
    auto service = ndk::SharedRefBase::make<Service>();
    const std::string name = std::string(Service::descriptor) + "/default";
    CHECK_EQ(STATUS_OK, AServiceManager_addService(service->asBinder().get(), name.c_str()));
    ABinderProcess_joinThreadPool();
    return EXIT_FAILURE;
}
