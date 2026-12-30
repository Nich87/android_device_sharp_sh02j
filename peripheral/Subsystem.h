// SPDX-License-Identifier: Apache-2.0
#pragma once

#include "pm-service.h"

#include <chrono>
#include <condition_variable>
#include <functional>
#include <map>
#include <mutex>
#include <string>
#include <thread>

namespace pm {

// Each kernel subsystem owns one worker. Only that worker changes the vote
// fd and sends notifications. Binder threads update desired votes and ACKs.
class Subsystem {
  public:
    using Callback = std::function<void(pm_event)>;
    using Timeout = std::chrono::milliseconds;
    using Token = const void*;

    Subsystem(std::string device, std::string state, Timeout off, Timeout ack, Callback publish);
    ~Subsystem();
    bool start();
    void stop();
    int add(Token token, unsigned uid, Callback notify);
    int remove(Token token, unsigned uid);
    int vote(Token token, unsigned uid, bool connected);
    int acknowledge(Token token, unsigned uid, pm_event event);

  private:
    struct Client {
        unsigned uid;
        Callback notify;
        bool connected = false;
        bool pending = false;
    };
    void wake();
    void run();
    void emit(pm_event event, Timeout timeout);
    pm_event readState() const;

    const std::string device_;
    const std::string statePath_;
    const Timeout off_, ack_;
    const Callback publish_;
    std::mutex mutex_;
    std::condition_variable acknowledged_;
    std::map<Token, Client> clients_;
    pm_event state_ = EVENT_PERIPH_IS_OFFLINE;
    bool stopping_ = false;
    int wakeFd_ = -1;
    int stateFd_ = -1;
    std::thread worker_;
};
}  // namespace pm
