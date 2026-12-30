// SPDX-License-Identifier: Apache-2.0
// Legacy dependencies expect these NDK symbols even on unsupported paths.
#include <errno.h>
#include <stddef.h>
#include <stdint.h>

void* AAssetManager_fromJava(void* env, void* manager) { return NULL; }
void* AAssetManager_open(void* manager, const char* name, int mode) { return NULL; }
void AAsset_close(void* asset) {}
int AAsset_read(void* asset, void* buffer, size_t size) { return -1; }
int ANativeWindow_lock(void* window, void* buffer, void* dirty) { return -EINVAL; }
int ANativeWindow_setBuffersGeometry(void* window, int32_t w, int32_t h, int32_t format) {
    return -EINVAL;
}
int ANativeWindow_unlockAndPost(void* window) { return -EINVAL; }
int android_getaddrinfofornetwork(uint32_t network, const char* node, const char* service,
                                  const void* hints, void** result) {
    return -1;
}
int android_setsocknetwork(uint32_t network, int fd) { return -1; }
