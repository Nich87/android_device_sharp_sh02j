// SPDX-License-Identifier: Apache-2.0
#pragma once

#ifdef __cplusplus
extern "C" {
#endif

enum pm_event {
    EVENT_PERIPH_GOING_OFFLINE = 0,
    EVENT_PERIPH_IS_OFFLINE = 1,
    EVENT_PERIPH_GOING_ONLINE = 2,
    EVENT_PERIPH_IS_ONLINE = 3,
};

int pm_client_register(void (*event_notifier)(void*, enum pm_event), void* client_data,
                       const char* peripheral_name, const char* client_name,
                       enum pm_event* state_out, void** handle_out);
int pm_client_unregister(void* handle);
int pm_client_connect(void* handle);
int pm_client_disconnect(void* handle);
int pm_client_event_acknowledge(void* handle, enum pm_event event);
int pm_show_peripherals(char** out_list);
int pm_service_shutdown(void);

#ifdef __cplusplus
}
#endif
