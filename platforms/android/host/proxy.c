// SPDX-License-Identifier: GPL-3.0-or-later
// Stands for "library" and "runtime/peel" in the shell scripts. It has the app open the Activity that
// runs the real program and behaves like that program: arguments, output, signals, exec and exit code.
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include "wire.h"
extern char **environ;
static volatile sig_atomic_t target;
static char mine[108];
static void forward(int s) {
    if (target > 0) kill(target, s);
    else if (s != SIGCONT) { unlink(mine); _exit(128 + s); }
}
static int sock(const char *path, int server) {
    struct sockaddr_un a = {.sun_family = AF_UNIX};
    if (snprintf(a.sun_path, sizeof a.sun_path, "%s", path) >= (int)sizeof a.sun_path) return -1;
    int s = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (s < 0) return -1;
    if (server ? bind(s, (void *)&a, sizeof a) || listen(s, 1) : connect(s, (void *)&a, sizeof a)) { close(s); return -1; }
    return s;
}
int main(int argc, char **argv) {
    const char *run = getenv("PEEL_ANDROID_RUN"), *name = strrchr(argv[0], '/');
    if (!run) return 126;
    name = name ? name + 1 : argv[0];
    snprintf(mine, sizeof mine, "%s/p%d", run, getpid());
    unlink(mine);
    int server = sock(mine, 1);
    char path[108], line[160];
    snprintf(path, sizeof path, "%s/host", run);
    int host = sock(path, 0);
    if (server < 0 || host < 0) { perror("Peel app"); return 126; }
    const int sigs[] = {SIGTERM, SIGINT, SIGHUP, SIGUSR1, SIGUSR2, SIGCONT};
    struct sigaction sa = {.sa_handler = forward, .sa_flags = SA_RESTART};
    for (unsigned i = 0; i < sizeof sigs / sizeof *sigs; i++) sigaction(sigs[i], &sa, NULL);
    int n = snprintf(line, sizeof line, "%s %s\n", !strcmp(name, "library") ? "ui" : "game", mine);
    if (write(host, line, n) != n) return 126;
    close(host);
    // The app may be in the background, where Android does not open the Activity until the user comes back.
    int c;
    do c = accept4(server, NULL, NULL, SOCK_CLOEXEC); while (c < 0 && errno == EINTR);
    unlink(mine);
    if (c < 0) return 126;
    close(server);

    char *data = NULL, cwd[4096] = "/";
    size_t size = 0;
    FILE *f = open_memstream(&data, &size);
    if (!f) return 126;
    getcwd(cwd, sizeof cwd);
    fprintf(f, "%s%c%d%c", cwd, 0, argc, 0);
    for (int i = 0; i < argc; i++) fprintf(f, "%s%c", argv[i], 0);
    for (char **e = environ; *e; e++) fprintf(f, "%s%c", *e, 0);
    fclose(f);
    uint32_t length = (uint32_t)size;
    struct iovec v = {&length, sizeof length};
    union { char b[CMSG_SPACE(2 * sizeof(int))]; struct cmsghdr h; } control = {0};
    struct msghdr m = {.msg_iov = &v, .msg_iovlen = 1, .msg_control = control.b, .msg_controllen = sizeof control.b};
    struct cmsghdr *h = CMSG_FIRSTHDR(&m);
    h->cmsg_level = SOL_SOCKET; h->cmsg_type = SCM_RIGHTS; h->cmsg_len = CMSG_LEN(2 * sizeof(int));
    memcpy(CMSG_DATA(h), (int[]){1, 2}, 2 * sizeof(int));
    if (sendmsg(c, &m, MSG_NOSIGNAL) != sizeof length || wire_all(c, data, size, 1)) return 126;
    free(data);

    struct wire w;
    int status = 137; // the process ended without a word: Android stopped it
    char *next = NULL;
    size_t next_size = 0;
    while (!wire_all(c, &w, sizeof w, 0)) {
        if (w.type == WIRE_PID) target = (sig_atomic_t)w.value;
        if (w.type == WIRE_STATUS) status = (int)w.value;
        if (w.type == WIRE_EXEC) {
            next = malloc(next_size = w.value);
            if (!next || wire_all(c, next, next_size, 0)) return 126;
        }
    }
    target = 0;
    if (!next) return status;
    char *end = next + next_size, *p = next, *program = p;
    p += strlen(p) + 1;
    int count = atoi(p), envs = 0;
    p += strlen(p) + 1;
    char **args = calloc((size_t)count + 1, sizeof *args), **env = calloc(next_size + 1, sizeof *env);
    for (int i = 0; i < count && p < end; i++, p += strlen(p) + 1) args[i] = p;
    for (; p < end; p += strlen(p) + 1) env[envs++] = p;
    execve(program, args, env);
    perror(program);
    return 126;
}
