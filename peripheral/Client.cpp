// SPDX-License-Identifier: Apache-2.0
#define LOG_TAG "libperipheral_client"

#include "Protocol.h"

#include <binder/IServiceManager.h>
#include <log/log.h>
#include <unistd.h>

#include <chrono>
#include <condition_variable>
#include <mutex>
#include <thread>

namespace pm {
using namespace android;
using namespace std::chrono_literals;

static sp<IBinder> findService(int attempts) {
    auto process = ProcessState::selfOrNull();
    if (!process) {
        if (access(kDriver, R_OK | W_OK) != 0) return nullptr;
        process = ProcessState::initWithDriver(kDriver);
    }
    // libbinder aborts if asked to reinitialize a different driver.
    if (process->getDriverName() != kDriver) return nullptr;
    process->startThreadPool();
    auto sm = defaultServiceManager();
    if (!sm) return nullptr;
    for (int i = 0; i < attempts; ++i) {
        if (i) std::this_thread::sleep_for(100ms);
        if (auto remote = sm->checkService(kService)) return remote;
    }
    return nullptr;
}

class Client final : public BBinder, public IBinder::DeathRecipient {
  public:
    using Notifier = void (*)(void*, pm_event);
    Client(Notifier notifier, void* data, const char* peripheral, const char* name)
        : notifier_(notifier), data_(data), peripheral_(peripheral), name_(name) {}

    const String16& getInterfaceDescriptor() const override { return kCallback; }

    status_t onTransact(uint32_t code, const Parcel& data, Parcel* reply, uint32_t flags) override {
        if (code != kNotify) return BBinder::onTransact(code, data, reply, flags);
        int32_t event;
        if (!data.enforceInterface(kCallback) || data.readInt32(&event) != OK ||
            !validEvent(event)) return BAD_VALUE;

        // Drain in-flight callbacks at unregister, including reentrant unregister.
        // Never hold the RPC mutex while invoking the user's notifier.
        std::lock_guard guard(callbackMutex_);
        if (active_) {
            if (notifier_) notifier_(data_, static_cast<pm_event>(event));
            else command(Acknowledge, event);
        }
        return OK;
    }

    void binderDied(const wp<IBinder>& who) override {
        // Never sleep or make a synchronous RPC from the death notification.
        std::thread([self = sp<Client>(this), who] {
            std::unique_lock lock(self->mutex_);
            if (who != self->server_) return;
            self->server_.clear();
            for (int attempt = 0; attempt < 5; ++attempt) {
                if (self->cancelled_.wait_for(lock, 1s, [&] { return self->removed_; })) return;
                if (self->attach(findService(1)) >= 0) return;
            }
            ALOGE("Failed to restore %s vote for %s", self->peripheral_.c_str(),
                  self->name_.c_str());
        }).detach();
    }

    int start(const sp<IBinder>& remote, pm_event* state, void** handle);
    int command(Operation op, int32_t value = 0) {
        std::lock_guard lock(mutex_);
        if (removed_) return -1;
        if (op == Unregister) removed_ = true;
        if (op == Disconnect) connected_ = false;
        int result = transactLocked(op, value);
        if (op == Connect && !result) connected_ = true;
        if (op == Unregister) {
            detach();
            cancelled_.notify_all();
        }
        return result;
    }

    void drain() {
        std::lock_guard guard(callbackMutex_);
        active_ = false;
    }

  private:
    int transactLocked(Operation op, int32_t value = 0) {
        if (!server_) return -1;
        Parcel data, reply;
        if (data.writeInterfaceToken(kManager) != OK ||
            data.writeUtf8AsUtf16(peripheral_) != OK ||
            data.writeStrongBinder(sp<IBinder>(this)) != OK) return -1;
        if (op == Register && data.writeUtf8AsUtf16(name_) != OK) return -1;
        if (op == Acknowledge && data.writeInt32(value) != OK) return -1;
        int32_t result;
        if (server_->transact(op, data, &reply) != OK || reply.readInt32(&result) != OK) return -1;
        return result;
    }

    int attach(const sp<IBinder>& remote) {
        if (!remote || remote->linkToDeath(sp<IBinder::DeathRecipient>(this)) != OK) return -1;
        server_ = remote;
        int state = transactLocked(Register);
        if (validEvent(state)) {
            if (!connected_ || transactLocked(Connect) == 0) return state;
            transactLocked(Unregister);
        }
        detach();
        return -1;
    }

    void detach() {
        if (server_) server_->unlinkToDeath(wp<IBinder::DeathRecipient>(this));
        server_.clear();
    }

    const Notifier notifier_;
    void* const data_;
    const std::string peripheral_, name_;
    std::recursive_mutex callbackMutex_;
    bool active_ = false;
    std::mutex mutex_;
    std::condition_variable cancelled_;
    bool removed_ = false;
    bool connected_ = false;
    sp<IBinder> server_;
};

// Never dereference handles supplied by a client. A monotonically assigned
// token also avoids aliasing a stale handle when an allocator reuses memory.
static std::mutex registry;
static std::map<void*, sp<Client>> clients;

int Client::start(const sp<IBinder>& remote, pm_event* state, void** handle) {
    std::lock_guard callbackLock(callbackMutex_);
    std::lock_guard rpcLock(mutex_);
    int result = attach(remote);
    if (!validEvent(result)) return -1;
    std::lock_guard lock(registry);
    static uintptr_t next = 0;
    do {
        *handle = reinterpret_cast<void*>(++next);
    } while (!*handle || clients.count(*handle));
    clients.emplace(*handle, sp<Client>(this));
    if (state) *state = static_cast<pm_event>(result);
    active_ = true;
    return 0;
}

static int request(void* handle, Operation op, int32_t value = 0) {
    sp<Client> client;
    {
        std::lock_guard lock(registry);
        auto it = clients.find(handle);
        if (it == clients.end()) return -1;
        client = it->second;
        if (op == Unregister) clients.erase(it);
    }
    if (op == Unregister) client->drain();
    return client->command(op, value);
}

class ShutdownWaiter final : public IBinder::DeathRecipient {
  public:
    void binderDied(const wp<IBinder>&) override {
        std::lock_guard lock(mutex);
        died = true;
        changed.notify_one();
    }
    std::mutex mutex;
    std::condition_variable changed;
    bool died = false;
};
}  // namespace pm

extern "C" int pm_client_register(void (*notifier)(void*, pm_event), void* data,
                                  const char* peripheral, const char* name,
                                  pm_event* state, void** handle) {
    if (!peripheral || !name || !handle) return -1;
    *handle = nullptr;
    android::sp<pm::Client> client = new pm::Client(notifier, data, peripheral, name);
    return client->start(pm::findService(10), state, handle);
}

extern "C" int pm_client_unregister(void* handle) {
    return pm::request(handle, pm::Unregister);
}

extern "C" int pm_client_connect(void* handle) {
    return pm::request(handle, pm::Connect);
}

extern "C" int pm_client_disconnect(void* handle) {
    return pm::request(handle, pm::Disconnect);
}

extern "C" int pm_client_event_acknowledge(void* handle, pm_event event) {
    if (!pm::validEvent(event)) return -1;
    return pm::request(handle, pm::Acknowledge, event);
}

extern "C" int pm_show_peripherals(char** out) {
    if (!out) return -1;
    static std::mutex lock;
    static std::map<std::string, std::string> names;
    std::lock_guard guard(lock);
    int count = 0;
    for (const auto& entry : pm::discover()) {
        auto it = names.emplace(entry.first, entry.first).first;
        out[count++] = it->second.data();
    }
    return count;
}

extern "C" int pm_service_shutdown() {
    using namespace android;
    auto remote = pm::findService(10);
    sp<pm::ShutdownWaiter> waiter = new pm::ShutdownWaiter;
    if (!remote || remote->linkToDeath(waiter) != OK) return -1;
    Parcel data, reply;
    data.writeInterfaceToken(pm::kManager);
    auto status = remote->transact(pm::Shutdown, data, &reply);
    int32_t result;
    bool died = false;
    if (status == DEAD_OBJECT ||
        (status == OK && reply.readInt32(&result) == OK && result == 0)) {
        std::unique_lock lock(waiter->mutex);
        died = waiter->changed.wait_for(lock, std::chrono::seconds(2), [&] { return waiter->died; });
    }
    remote->unlinkToDeath(waiter);
    return died ? 0 : -1;
}
