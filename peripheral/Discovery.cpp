// SPDX-License-Identifier: Apache-2.0
#include "Protocol.h"

#include <android-base/file.h>
#include <android-base/strings.h>
#include <dirent.h>
#include <memory>

namespace pm {
std::map<std::string, std::string> discover() {
    constexpr char root[] = "/sys/bus/msm_subsys/devices/";
    std::map<std::string, std::string> devices;
    std::unique_ptr<DIR, decltype(&closedir)> dir(opendir(root), closedir);
    if (!dir) return devices;
    while (const auto* entry = readdir(dir.get())) {
        std::string name;
        if (strncmp(entry->d_name, "subsys", 6) != 0) continue;
        std::string path = std::string(root) + entry->d_name;
        if (!android::base::ReadFileToString(path + "/name", &name)) continue;
        name = android::base::Trim(name);
        if (!name.empty() && name.find('/') == std::string::npos) {
            devices.emplace(name, path + "/state");
        }
    }
    return devices;
}
}  // namespace pm
