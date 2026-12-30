// SPDX-License-Identifier: Apache-2.0
#define LOG_TAG "pm-proxy"

#include <pm-service.h>
#include <log/log.h>
#include <signal.h>
#include <pthread.h>
#include <cerrno>
#include <cstdio>
#include <cstring>

static void acknowledge(void* data, pm_event event) {
    if (pm_client_event_acknowledge(*static_cast<void**>(data), event)) {
        ALOGW("Unable to acknowledge modem event %d", event);
    }
}

int main(int argc, char** argv) {
    if (argc == 2 && (!strcmp(argv[1], "--help") || !strcmp(argv[1], "-h"))) {
        puts("pm-proxy: hold the modem power vote until SIGINT or SIGTERM");
        return 0;
    }
    if (argc != 1) return 2;
    sigset_t signals;
    sigemptyset(&signals);
    sigaddset(&signals, SIGINT);
    sigaddset(&signals, SIGTERM);
    if (pthread_sigmask(SIG_BLOCK, &signals, nullptr)) return 1;
    void* handle = nullptr;
    const timespec retry = {1, 0};
    const timespec check = {30, 0};
    for (;;) {
        if (pm_client_register(acknowledge, &handle, "modem", "PM-PROXY-THREAD", nullptr,
                               &handle) == 0) {
            // The library handles short restarts. Re-register after a longer
            // outage, and retry a kernel vote that initially failed to open.
            while (pm_client_connect(handle) == 0) {
                if (sigtimedwait(&signals, nullptr, &check) > 0) {
                    pm_client_disconnect(handle);
                    pm_client_unregister(handle);
                    return 0;
                }
                if (errno != EAGAIN && errno != EINTR) break;
            }
            pm_client_unregister(handle);
        }
        if (sigtimedwait(&signals, nullptr, &retry) > 0) return 0;
    }
}
