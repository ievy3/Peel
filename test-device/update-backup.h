// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cerrno>
#include <cstdio>
#include <filesystem>
#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>

namespace peel {
// The outgoing updater may be 0.1.8. Commit the switch in the incoming
// library only after its first successful presentation, never in --update-test.
inline void finishUpdate(const std::filesystem::path& work, bool updated) {
    namespace fs = std::filesystem;
    std::error_code ec;
    if (!fs::is_directory(fs::symlink_status(work,ec))) return;
    const auto pending=work/"pending";
    if (updated && ::unlink(pending.c_str())!=0 && errno!=ENOENT) {
        std::perror("Peel update acknowledgement");
        return;
    }

    // A normal launch can retry a missed cleanup. Never touch an in-flight
    // switch or a restore, which uses retired as a temporary swap slot.
    const auto retired=work/"retired";
    if (!fs::is_directory(fs::symlink_status(retired,ec))) return;
    const int lock=::open((work/"lock").c_str(),O_RDWR|O_CREAT|O_CLOEXEC|O_NOFOLLOW,0600);
    if (lock<0) return;
    if (::flock(lock,LOCK_EX|LOCK_NB)==0 && !fs::exists(pending,ec) && !ec) {
        auto installation=[&](const fs::path& dir) {
            return fs::is_directory(fs::symlink_status(dir,ec)) &&
                   fs::is_regular_file(fs::symlink_status(dir/"library",ec)) &&
                   fs::is_regular_file(fs::symlink_status(dir/"runtime/peel-runtime.json",ec));
        };
        if (installation(work/"previous") && installation(retired)) {
            fs::remove_all(retired,ec);
            if (ec) std::fprintf(stderr,"Peel old backup cleanup: %s\n",ec.message().c_str());
        }
    }
    ::close(lock);
}
} // namespace peel
