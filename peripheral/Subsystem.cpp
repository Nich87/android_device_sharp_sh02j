// SPDX-License-Identifier: Apache-2.0
#include "Subsystem.h"

#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <poll.h>
#include <sys/eventfd.h>
#include <unistd.h>
#include <vector>
#ifdef __ANDROID__
#include <log/log.h>
#endif

namespace pm {
using namespace std::chrono_literals;

Subsystem::Subsystem(std::string device, std::string state, Timeout off, Timeout ack, Callback publish)
    : device_(std::move(device)), statePath_(std::move(state)), off_(off), ack_(ack),
      publish_(std::move(publish)) {}

bool Subsystem::start() {
    wakeFd_ = eventfd(0, EFD_CLOEXEC | EFD_NONBLOCK);
    if (wakeFd_ < 0) return false;
    stateFd_ = open(statePath_.c_str(), O_RDONLY | O_CLOEXEC);
    if (stateFd_ >= 0) state_ = readState();
    publish_(state_);
    worker_ = std::thread(&Subsystem::run, this);
    return true;
}

Subsystem::~Subsystem() {
    stop();
    if (wakeFd_ >= 0) close(wakeFd_);
    if (stateFd_ >= 0) close(stateFd_);
}

void Subsystem::stop() {
    if (!worker_.joinable()) return;
    {
        std::lock_guard lock(mutex_);
        stopping_ = true;
        wake();
    }
    worker_.join();
}

void Subsystem::wake() {
    while (eventfd_write(wakeFd_, 1) < 0 && errno == EINTR) {}
}

int Subsystem::add(Token token, unsigned uid, Callback notify) {
    std::lock_guard lock(mutex_);
    if (stopping_ || !clients_.emplace(token, Client{uid, std::move(notify)}).second) return -1;
    return state_;
}

int Subsystem::remove(Token token, unsigned uid) {
    std::lock_guard lock(mutex_);
    auto it = clients_.find(token);
    if (it == clients_.end() || (uid && uid != it->second.uid)) return -1;
    bool voted = it->second.connected;
    clients_.erase(it);
    acknowledged_.notify_one();
    if (voted) wake();
    return 0;
}

int Subsystem::vote(Token token, unsigned uid, bool connected) {
    std::lock_guard lock(mutex_);
    auto it = clients_.find(token);
    if (stopping_ || it == clients_.end() || uid != it->second.uid) return -1;
    if (it->second.connected != connected || (connected && state_ == EVENT_PERIPH_IS_OFFLINE)) {
        it->second.connected = connected;
        wake();
    }
    return 0;
}

int Subsystem::acknowledge(Token token, unsigned uid, pm_event event) {
    std::lock_guard lock(mutex_);
    auto it = clients_.find(token);
    if (it == clients_.end() || uid != it->second.uid) return -1;
    if (event == state_) {
        it->second.pending = false;
        acknowledged_.notify_one();
    }
    return 0;
}

void Subsystem::emit(pm_event event, Timeout timeout) {
    std::vector<Callback> callbacks;
    {
        std::lock_guard lock(mutex_);
        state_ = event;
        for (auto& [token, client] : clients_) {
            client.pending = timeout > 0ms;
            callbacks.push_back(client.notify);
        }
    }
    publish_(event);
    for (const auto& notify : callbacks) notify(event);
    if (timeout > 0ms) {
        std::unique_lock lock(mutex_);
        acknowledged_.wait_for(lock, timeout, [&] {
            return std::none_of(clients_.begin(), clients_.end(),
                                [](const auto& entry) { return entry.second.pending; });
        });
    }
}

pm_event Subsystem::readState() const {
    char text[32] = {};
    if (lseek(stateFd_, 0, SEEK_SET) < 0 || read(stateFd_, text, sizeof(text) - 1) <= 0) {
        return state_;
    }
    if (!strncmp(text, "ONLINE", 6)) return EVENT_PERIPH_IS_ONLINE;
    if (!strncmp(text, "OFFLINING", 9)) return EVENT_PERIPH_GOING_OFFLINE;
    if (!strncmp(text, "OFFLINE", 7)) return EVENT_PERIPH_IS_OFFLINE;
    return state_;
}

void Subsystem::run() {
    int fd = -1;
    pollfd fds[] = {{wakeFd_, POLLIN, 0}, {stateFd_, POLLPRI | POLLERR, 0}};
    for (;;) {
        if (poll(fds, 2, -1) < 0) {
            if (errno == EINTR) continue;
            break;
        }
        if (fds[1].revents & (POLLHUP | POLLNVAL)) fds[1].fd = -1;
        if (fds[1].revents & (POLLPRI | POLLERR)) {
            auto actual = readState();
            if (actual != state_) emit(actual, 0ms);
        }
        if (!(fds[0].revents & POLLIN)) continue;
        eventfd_t count;
        while (eventfd_read(wakeFd_, &count) < 0 && errno == EINTR) {}
        bool stop, wanted;
        {
            std::lock_guard lock(mutex_);
            stop = stopping_;
            wanted = !stop && std::any_of(clients_.begin(), clients_.end(),
                                         [](const auto& entry) { return entry.second.connected; });
        }
        if (wanted && fd < 0) {
            emit(EVENT_PERIPH_GOING_ONLINE, ack_);
            do {
                fd = open(device_.c_str(), O_RDONLY | O_CLOEXEC);
            } while (fd < 0 && errno == EINTR);
            if (fd < 0) {
#ifdef __ANDROID__
                ALOGE("pm-service: open %s: %s", device_.c_str(), strerror(errno));
#else
                perror(device_.c_str());
#endif
            }
            emit(fd < 0 ? EVENT_PERIPH_IS_OFFLINE : EVENT_PERIPH_IS_ONLINE, 0ms);
        } else if (!wanted && fd >= 0) {
            emit(EVENT_PERIPH_GOING_OFFLINE, off_);
            close(fd);
            fd = -1;
            emit(EVENT_PERIPH_IS_OFFLINE, 0ms);
        }
        if (stop) break;
    }
    if (fd >= 0) close(fd);
}
}  // namespace pm
