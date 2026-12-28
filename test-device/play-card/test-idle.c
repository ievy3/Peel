// SPDX-License-Identifier: GPL-3.0-or-later
// The panels go dark after idle time and are lit again by a press, a signal or the next start.
#undef NDEBUG
#include "screen-idle.h"
#include <assert.h>
#include <signal.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <sys/wait.h>

static struct screen_idle s = { .dir = "idle", .note = "idle-note", .limit = 60 };
static void put(const char *name, int v) {
    char p[80]; snprintf(p, sizeof p, "idle/%s", name); mkdir(p, 0755);
    snprintf(p, sizeof p, "idle/%s/bl_power", name);
    FILE *f = fopen(p, "w"); assert(f); fprintf(f, "%d\n", v); fclose(f);
}
static int power(const char *name) { return screen_idle_power(&s, name, -1); }
static void dark(void) {
    s.last = s.look = 0;
    assert(!screen_idle_tick(&s, 1, 0) && power("one") == 0);
    assert(screen_idle_tick(&s, 100, 0) && s.n == 2 && power("one") == 4 && power("two") == 4);
    assert(!access(s.note, F_OK));
}
static void ending(int sig) { screen_idle_ending(&s); raise(sig); }

int main(void) {
    mkdir("idle", 0755); put("one", 0); put("two", 0); put("off", 4);
    dark(); assert(screen_idle_active(&s, 101) == 1 && power("one") == 0 && power("two") == 0);
    assert(power("off") == 4 && access(s.note, F_OK) && !screen_idle_active(&s, 102));
    // A signal lights them before the program ends, and still ends it.
    for (int k = 0; k < 2; k++) {
        const int sig = k ? SIGHUP : SIGTERM; int status; pid_t p = fork(); assert(p >= 0);
        if (!p) {
            struct sigaction a = { .sa_handler = ending, .sa_flags = SA_RESETHAND };
            sigaction(sig, &a, NULL); dark(); raise(sig); _exit(9);
        }
        assert(waitpid(p, &status, 0) == p && WIFSIGNALED(status) && WTERMSIG(status) == sig);
        assert(power("one") == 0 && power("two") == 0 && power("off") == 4 && access(s.note, F_OK));
    }
    // With the panels lit it leaves everything alone.
    put("one", 4); screen_idle_ending(&s); assert(power("one") == 4); put("one", 0);
    // A crash cannot do that. The note does it at the next start.
    pid_t p = fork(); assert(p >= 0); if (!p) { dark(); _exit(0); }
    waitpid(p, NULL, 0); assert(power("one") == 4 && power("two") == 4);
    screen_idle_recover(&s); assert(power("one") == 0 && power("two") == 0 && power("off") == 4 && access(s.note, F_OK));
    puts("PASS idle panels: press, signal, crash and panels that were off before");
}
