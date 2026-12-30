// SPDX-License-Identifier: Apache-2.0
#define LOG_TAG "pm-service"

#include "Protocol.h"
#include "Subsystem.h"

#include <android-base/parseint.h>
#include <android-base/properties.h>
#include <binder/IPCThreadState.h>
#include <binder/IServiceManager.h>
#include <getopt.h>
#include <log/log.h>
#include <signal.h>
#include <unistd.h>

namespace pm {
using namespace android;

static void setProperty(const char* name, const char* value) {
    if (!base::SetProperty(name, value)) ALOGE("Failed to set %s to %s", name, value);
}

static void notify(const sp<IBinder>& callback, pm_event event) {
    Parcel data;
    data.writeInterfaceToken(kCallback);
    data.writeInt32(event);
    if (callback->transact(kNotify, data, nullptr, IBinder::FLAG_ONEWAY) != OK) {
        ALOGW("Could not notify client of event %d", event);
    }
}

class Peripheral final : public IBinder::DeathRecipient {
  public:
    Peripheral(const std::string& name, const std::string& path, int off, int ack, bool debug)
        : votes("/dev/subsys_" + name, path, Subsystem::Timeout(off), Subsystem::Timeout(ack),
                [name, debug](pm_event event) {
                    if (debug) ALOGI("%s state %d", name.c_str(), event);
                    if (name != "modem") return;
                    if (event == EVENT_PERIPH_IS_ONLINE || event == EVENT_PERIPH_IS_OFFLINE) {
                        setProperty("vendor.peripheral.modem.state",
                                    event == EVENT_PERIPH_IS_ONLINE ? "ONLINE" : "OFFLINE");
                    }
                }) {}

    void binderDied(const wp<IBinder>& who) override {
        // The registry still holds a strong reference until remove().
        if (auto callback = who.promote()) votes.remove(callback.get(), 0);
    }

    Subsystem votes;
};

class Manager final : public BBinder {
  public:
    explicit Manager(bool debug) : debug_(debug) {}

    bool start(int off, int ack) {
        setProperty("vendor.peripheral.shutdown_critical_list", "modem");
        setProperty("vendor.peripheral.modem.state", "OFFLINE");
        for (const auto& [name, path] : discover()) {
            sp<Peripheral> peripheral = new Peripheral(name, path, off, ack, debug_);
            if (!peripheral->votes.start()) return false;
            devices_.emplace(name, peripheral);
        }
        // Let init retry if the modem driver has not registered yet.
        return devices_.count("modem") != 0;
    }

    void stop() {
        for (const auto& entry : devices_) entry.second->votes.stop();
    }

    const String16& getInterfaceDescriptor() const override { return kManager; }

    status_t onTransact(uint32_t code, const Parcel& data, Parcel* reply, uint32_t flags) override {
        if (code < Register || code > Shutdown) return BBinder::onTransact(code, data, reply, flags);
        if (!reply || !data.enforceInterface(kManager)) return PERMISSION_DENIED;
        uid_t uid = IPCThreadState::self()->getCallingUid();
        if (code == Shutdown) {
            if (uid != 0 && uid != 1000) return PERMISSION_DENIED;
            return reply->writeInt32(kill(getpid(), SIGTERM));
        }

        std::string name;
        sp<IBinder> callback;
        if (data.readUtf8FromUtf16(&name) != OK || data.readStrongBinder(&callback) != OK ||
            !callback) return BAD_VALUE;
        if (uid && (name != "modem" || (uid != 1000 && uid != 1001 && uid != 1021))) {
            return PERMISSION_DENIED;
        }
        auto it = devices_.find(name);
        if (it == devices_.end()) return NAME_NOT_FOUND;
        const auto& device = it->second;
        auto& votes = device->votes;
        auto token = callback.get();
        int result = -1;
        switch (code) {
            case Register: {
                std::string client;
                if (data.readUtf8FromUtf16(&client) != OK) return BAD_VALUE;
                if (debug_) ALOGI("register %s for %s uid=%u", client.c_str(), name.c_str(), uid);
                result = votes.add(token, uid, [callback](pm_event event) { notify(callback, event); });
                if (result >= 0 && callback->linkToDeath(device) != OK) {
                    votes.remove(token, uid);
                    result = -1;
                }
                break;
            }
            case Unregister:
                result = votes.remove(token, uid);
                if (!result) callback->unlinkToDeath(device);
                break;
            case Connect:
            case Disconnect:
                result = votes.vote(token, uid, code == Connect);
                break;
            case Acknowledge: {
                int32_t event;
                if (data.readInt32(&event) != OK || !validEvent(event)) return BAD_VALUE;
                result = votes.acknowledge(token, uid, static_cast<pm_event>(event));
                break;
            }
        }
        return reply->writeInt32(result);
    }

  private:
    const bool debug_;
    // Built before publication to vndservicemanager, immutable thereafter.
    std::map<std::string, sp<Peripheral>> devices_;
};
}  // namespace pm

int main(int argc, char** argv) {
    using namespace android;
    int off = 500, ack = 200;
    bool debug = false;
    const option options[] = {{"off", required_argument, nullptr, 'o'},
                              {"ack", required_argument, nullptr, 'a'},
                              {"debug", no_argument, nullptr, 'd'},
                              {"help", no_argument, nullptr, 'h'}, {}};
    int arg;
    while ((arg = getopt_long(argc, argv, "o:a:dh", options, nullptr)) != -1) {
        switch (arg) {
            case 'a':
            case 'o':
                if (!base::ParseInt(optarg, arg == 'o' ? &off : &ack, 0)) return 2;
                break;
            case 'd': debug = true; break;
            case 'h':
                puts("pm-service [--off|-o ms (500)] [--ack|-a ms (200)] [--debug|-d]");
                return 0;
            default: return 2;
        }
    }
    if (optind != argc) return 2;
    sigset_t signals;
    sigemptyset(&signals);
    sigaddset(&signals, SIGINT);
    sigaddset(&signals, SIGTERM);
    if (pthread_sigmask(SIG_BLOCK, &signals, nullptr)) return 1;
    auto process = ProcessState::initWithDriver(pm::kDriver);
    if (process->getDriverName() != pm::kDriver) return 1;
    sp<pm::Manager> manager = new pm::Manager(debug);
    if (!manager->start(off, ack) ||
        defaultServiceManager()->addService(pm::kService, manager) != OK) {
        ALOGE("Cannot start Peripheral Manager");
        return 1;
    }
    process->startThreadPool();
    int signal;
    int ret = sigwait(&signals, &signal);
    manager->stop();
    return ret == 0 ? 0 : 1;
}
