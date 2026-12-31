// SPDX-License-Identifier: GPL-3.0-or-later
// Opens the Vulkan library for the core: Android's own, or with a driver that the player installed (Drivers.java).
//   files/driver/current   name of the chosen folder in files/driver
//   files/driver/<name>/library   soname of the driver in that folder
//   files/driver/trying    there from the start of a game until it has shown pictures for a while
#include <android/log.h>
#include <atomic>
#include <climits>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <unistd.h>
#include "kms.h"
#include "../platform.h"
#ifdef __aarch64__
#include <adrenotools/driver.h>
#include <dlfcn.h>
#endif
#define LOG(...) __android_log_print(ANDROID_LOG_INFO, "Peel", __VA_ARGS__)

namespace {
const std::string dir = PEEL_APP_ROOT "/../driver/";
constexpr int pictures = 300;
std::atomic<int> untilGood{0};
std::string line(const std::string &path) {
    char text[256] = "";
    if (FILE *f = fopen(path.c_str(), "re")) { if (!fgets(text, sizeof text, f)) text[0] = 0; fclose(f); }
    std::string s = text;
    while (!s.empty() && (s.back() == '\n' || s.back() == '\r')) s.pop_back();
    return s;
}
}

void driver_picture() {
    if (untilGood > 0 && --untilGood == 0) unlink((dir + "trying").c_str());
}
void driver_left() {
    if (untilGood > 0 && untilGood < pictures) unlink((dir + "trying").c_str());
}

extern "C" __attribute__((visibility("default"))) void *peel_vulkan_open_v1(void) {
#ifdef __aarch64__
    const std::string name = line(dir + "current"), library = line(dir + name + "/library");
    if (name.empty() || library.empty() || name.find('/') != name.npos || library.find('/') != library.npos) return nullptr;
    char core[512];
    const ssize_t n = readlink(PEEL_APP_ROOT "/runtime/azahar_vulkan_libretro.so", core, sizeof core - 1);
    if (n <= 0) return nullptr;
    core[n] = 0;
    const std::string hooks = std::string(core).substr(0, std::string(core).rfind('/') + 1), link = dir + name;
    char real[PATH_MAX];
    if (!realpath(link.c_str(), real)) return nullptr; // the linker compares real paths
    const std::string folder = std::string(real) + "/";
    if (FILE *f = fopen((dir + "trying").c_str(), "we")) { fputs(name.c_str(), f); fclose(f); }
    void *vulkan = adrenotools_open_libvulkan(RTLD_NOW, ADRENOTOOLS_DRIVER_CUSTOM, folder.c_str(), hooks.c_str(),
                                              folder.c_str(), library.c_str(), nullptr, nullptr);
    LOG("GPU driver %s: %s", name.c_str(), vulkan ? "opened" : "not opened, using the system's");
    if (vulkan) untilGood = pictures;
    else unlink((dir + "trying").c_str());
    return vulkan;
#else
    return nullptr;
#endif
}
