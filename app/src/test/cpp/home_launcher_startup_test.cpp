/* SPDX-License-Identifier: AGPL-3.0-or-later */
// Standalone NDK test. Run with a path to libHyperCeilerNative.so on a
// legacy device to exercise the LSPosed entry without installing a module.
#include "targets/home/home_binding_retry.h"
#include "targets/home/home_process_identity.h"
#include "targets/home/native_home_entry.h"
#include <cstdio>
#include <dlfcn.h>
#include <sys/system_properties.h>

int main(int argc, char** argv) {
    using home_layout::legacy_launcher_os;
    for (auto code : {"1", "2.0", "3", "3.1"}) {
        if (!legacy_launcher_os(code)) return 1;
    }
    for (auto code : {"", "0", "unknown", "3invalid", "4", "4.0", "10"}) {
        if (legacy_launcher_os(code)) return 2;
    }

    // A supported launcher may still be waiting for the Dart library.
    // A load notification must permit discovery inside the cooldown.
    home_layout::BindingRetry retry;
    if (!retry.due(1000) || retry.due(1001) || !retry.due(1500) || retry.due(2000)) return 3;
    retry.reset();
    if (!retry.due(2000) || retry.due(2000)) return 4;
    if (argc == 1) return 0;

    char version[PROP_VALUE_MAX]{};
    __system_property_get("ro.mi.os.version.code", version);
    if (!legacy_launcher_os(version)) return 5;
    void* library = dlopen(argv[1], RTLD_NOW);
    if (!library) {
        std::fprintf(stderr, "%s\n", dlerror());
        return 6;
    }
    auto init = reinterpret_cast<decltype(&native_init)>(dlsym(library, "native_init"));
    if (!init) return 7;
    static bool hooked = false;
    home_native::ApiEntries api{1, [](void*, void*, void**) { hooked = true; return -1; },
        [](void*) { return -1; }};
    // Repeated entry must never register a loader callback or install hooks.
    for (int i = 0; i < 2; ++i) {
        if (init(&api) || hooked) return 8;
    }
    return 0;
}
