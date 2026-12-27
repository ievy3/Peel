// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <cerrno>
#include <cstdio>
#include <filesystem>
#include <fcntl.h>
#include <fstream>
#include <sys/stat.h>
#include <sys/file.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>

namespace peel {
inline void syncUpdateDirectory(const std::filesystem::path& work) {
    const int fd=::open(work.c_str(),O_RDONLY|O_DIRECTORY|O_CLOEXEC|O_NOFOLLOW);
    if(fd<0 || ::fsync(fd)!=0) ::sync(); // Some SD filesystems reject directory fsync.
    if(fd>=0) ::close(fd);
}
// A ZIP install has no --updated launch. Recheck the title on first use
// and when the Store replaces its list, without starting Python every time.
inline bool launcherTitleDue(const std::filesystem::path& work) {
    if (::access("/data/store/tiles/Peel 3DS.sh",F_OK)!=0) return false;
    struct stat list{};
    if (::lstat("/data/store/tiles/gamelist.xml",&list)!=0) return errno==ENOENT;
    if (!S_ISREG(list.st_mode)) return false;
    std::ifstream stamp(work/"launcher-title-v1");
    unsigned long long inode;
    long long size,mtime;
    return !(stamp>>inode>>size>>mtime) || inode!=list.st_ino || size!=list.st_size ||
        mtime!=list.st_mtim.tv_sec*1000000000LL+list.st_mtim.tv_nsec;
}

// An incoming picker must handle this even if the outgoing installer skipped
// store/tiles entirely. A failed display/loader test must never change the tile.
inline void finishArtwork(const std::filesystem::path& work, bool updated) {
    const auto retry=work/"artwork-retry";
    const bool artwork=updated || ::access(retry.c_str(),F_OK)==0;
    if (::access("tile.png",R_OK)!=0 || (!artwork && !launcherTitleDue(work))) return;
    char python[]="/usr/bin/python3", flags[]="-IB", script[]="./update.py";
    char icons[]="artwork", title[]="launcher-title";
    char* args[]={python,flags,script,artwork?icons:title,nullptr};
    pid_t pid;
    int status=0;
    if (::posix_spawn(&pid,python,nullptr,nullptr,args,environ)==0) {
        pid_t done;
        do { done=::waitpid(pid,&status,0); } while (done<0 && errno==EINTR);
        if (done==pid && WIFEXITED(status) && WEXITSTATUS(status)==0) return;
    }
    if (!artwork) {
        std::fprintf(stderr,"Peel: retrying BananaOS title update next launch\n");
        return;
    }
    std::fprintf(stderr,"Peel: retrying BananaOS icon update next launch\n");
    int marker=::open(retry.c_str(),O_CREAT|O_WRONLY|O_CLOEXEC|O_NOFOLLOW,0600);
    if (marker>=0) ::close(marker);
}

// The outgoing updater may be 0.1.8. Commit the switch in the incoming
// library only after its first successful presentation, never in --update-test.
inline void finishUpdate(const std::filesystem::path& work, bool updated) {
    namespace fs = std::filesystem;
    std::error_code ec;
    if (!updated && !fs::exists(work,ec) && launcherTitleDue(work))
        fs::create_directory(work,ec);
    if (!fs::is_directory(fs::symlink_status(work,ec))) return;
    const auto pending=work/"pending";
    if (updated && ::unlink(pending.c_str())!=0 && errno!=ENOENT) {
        std::perror("Peel update acknowledgement");
        return;
    }

    if (updated) syncUpdateDirectory(work);
    if (updated || ::access(pending.c_str(),F_OK)!=0) finishArtwork(work,updated);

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
        // After interruption between the two renames, retired may be the
        // only rollback copy. Never delete it until previous is a real app.
        if (!fs::exists(work/"previous",ec) && !ec && installation(retired)) {
            fs::rename(retired,work/"previous",ec);
            if (!ec) syncUpdateDirectory(work);
            else std::fprintf(stderr,"Peel backup recovery: %s\n",ec.message().c_str());
        } else if (installation(work/"previous") && installation(retired)) {
            // Delete under a name the updater's tidy() owns, so a power cut
            // cannot leave a partial tree in the swap slot.
            const auto trash=work/"stage-_retired";
            fs::remove_all(trash,ec);
            fs::rename(retired,trash,ec);
            if (!ec) {
                syncUpdateDirectory(work);
                fs::remove_all(trash,ec);
            }
            if (ec) std::fprintf(stderr,"Peel old backup cleanup: %s\n",ec.message().c_str());
        }
    }
    ::close(lock);
}
} // namespace peel
