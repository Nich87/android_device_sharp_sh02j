// SPDX-License-Identifier: Apache-2.0
// Compile with Subsystem.cpp on a Linux host. /dev/null stands in for a
// subsystem fd. The same worker, polling and timeout code runs on Android.
#include "Subsystem.h"

#include <cassert>
#include <cstdio>
#include <vector>

using namespace std::chrono_literals;
using pm::Subsystem;

struct Events {
    void push(pm_event value) {
        std::lock_guard lock(mutex);
        events.push_back(value);
        ready.notify_one();
    }

    void expect(pm_event value) {
        std::unique_lock lock(mutex);
        assert(ready.wait_for(lock, 2s, [&] { return !events.empty(); }));
        assert(events.front() == value);
        events.erase(events.begin());
    }

    std::mutex mutex;
    std::condition_variable ready;
    std::vector<pm_event> events;
};

int main() {
    Events events;
    int one, two;
    Subsystem device("/dev/null", "/dev/null", 500ms, 200ms,
                     [&](pm_event event) { events.push(event); });
    assert(device.start());
    events.expect(EVENT_PERIPH_IS_OFFLINE);
    auto first = [&](pm_event event) {
        // A callback must be able to reenter the registry immediately.
        assert(device.acknowledge(&one, 1000, event) == 0);
    };
    assert(device.add(&one, 1000, first) == 1);
    assert(device.add(&one, 1000, first) == -1);
    assert(device.vote(&one, 1001, true) == -1);
    assert(device.vote(&one, 1000, true) == 0);
    events.expect(EVENT_PERIPH_GOING_ONLINE);
    events.expect(EVENT_PERIPH_IS_ONLINE);

    assert(device.add(&two, 1001, [&](pm_event event) {
        assert(device.acknowledge(&two, 1001, event) == 0);
    }) == 3);
    assert(device.vote(&two, 1001, true) == 0);
    assert(device.vote(&one, 1000, false) == 0);
    assert(device.remove(&two, 1000) == -1);
    assert(device.remove(&two, 0) == 0);  // death of the last voter
    events.expect(EVENT_PERIPH_GOING_OFFLINE);
    events.expect(EVENT_PERIPH_IS_OFFLINE);
    assert(device.vote(&two, 1001, true) == -1);
    assert(device.vote(&one, 1000, true) == 0);
    events.expect(EVENT_PERIPH_GOING_ONLINE);
    events.expect(EVENT_PERIPH_IS_ONLINE);
    assert(device.vote(&one, 1000, false) == 0);
    events.expect(EVENT_PERIPH_GOING_OFFLINE);
    events.expect(EVENT_PERIPH_IS_OFFLINE);
    assert(device.remove(&one, 1000) == 0);
    device.stop();
    puts("PASS register, state 1/3, uid, callback ACK, multiple votes, death, disconnect");

    Subsystem failed("/dev/no-such-sh02j-device", "/dev/null", 20ms, 35ms,
                     [&](pm_event event) { events.push(event); });
    assert(failed.start());
    events.expect(EVENT_PERIPH_IS_OFFLINE);
    assert(failed.add(&one, 1000, [](pm_event) {}) == 1);
    auto before = std::chrono::steady_clock::now();
    assert(failed.vote(&one, 1000, true) == 0);
    events.expect(EVENT_PERIPH_GOING_ONLINE);
    assert(failed.acknowledge(&one, 1000, EVENT_PERIPH_GOING_OFFLINE) == 0);
    events.expect(EVENT_PERIPH_IS_OFFLINE);
    assert(std::chrono::steady_clock::now() - before >= 35ms);
    failed.stop();
    puts("PASS stale ACK, timeout, failed open returns OFFLINE");
}
