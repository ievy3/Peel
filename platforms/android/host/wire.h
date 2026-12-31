// SPDX-License-Identifier: GPL-3.0-or-later
// Between proxy.c (what the shell scripts start) and host.cpp (the process with the window).
// proxy -> host: length, then NUL-terminated strings: directory, argument count, arguments, environment.
//                Descriptors 1 and 2 travel with the length.
// host -> proxy: records {type, value}. After WIRE_EXEC come value bytes in the format above, with the program
//                instead of the directory.
#pragma once
#include <errno.h>
#include <stdint.h>
#include <unistd.h>
enum { WIRE_PID = 1, WIRE_STATUS, WIRE_EXEC };
struct wire { uint32_t type, value; };
static inline int wire_all(int fd, void *p, size_t n, int out) {
    char *c = (char *)p;
    while (n) {
        ssize_t r = out ? write(fd, c, n) : read(fd, c, n);
        if (r < 0 && errno == EINTR) continue;
        if (r <= 0) return -1;
        c += r; n -= (size_t)r;
    }
    return 0;
}
