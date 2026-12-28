// SPDX-License-Identifier: GPL-3.0-or-later
// The light of the panels off after some minutes without a press, and on again with the next one. Not sleep: the game, its sound and
// a running test go on. Only bl_power is written, as the system does itself (lid, sleep): the brightness stays the system's own.
//  - Only panels that were lit are switched off, and only those are switched on again: a panel that is off for another reason stays off.
//  - If the system lights one of them meanwhile (lid opened, wake from sleep), all count as lit and the time starts anew.
//  - The names lie in a note in /run, for whoever starts next should the program die in the dark.
#ifndef SCREEN_IDLE_H
#define SCREEN_IDLE_H
#include <dirent.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

enum { SCREEN_IDLE_PANELS = 4 };
struct screen_idle { const char *dir, *note; double limit, last, look; int n; char lit[SCREEN_IDLE_PANELS][64]; };   // limit = seconds, 0 = never; n > 0 = dark

static inline int screen_idle_power(const struct screen_idle *s, const char *name, int to) {     // to -1 = only read; 0 = lit, 4 = off
    char p[400]; int v = -1; snprintf(p, sizeof p, "%s/%s/bl_power", s->dir, name);
    FILE *f = fopen(p, to < 0 ? "r" : "w"); if (!f) return -1;
    if (to < 0) { if (fscanf(f, "%d", &v) != 1) v = -1; } else v = fprintf(f, "%d\n", to) > 0 ? to : -1;
    return fclose(f) ? -1 : v;
}
static inline void screen_idle_ending(const struct screen_idle *s) {   // for a signal handler: only calls that are allowed there
    char p[400]; if (!s->n) return;
    for (int i = 0; i < s->n; i++) {
        const char *parts[] = { s->dir, "/", s->lit[i], "/bl_power" }; size_t n = 0;
        for (int k = 0; k < 4; k++) for (const char *c = parts[k]; *c && n < sizeof p - 1; c++) p[n++] = *c;
        p[n] = 0;
        int fd = open(p, O_WRONLY | O_CLOEXEC); if (fd < 0) continue;
        ssize_t done = write(fd, "0\n", 2); (void)done; close(fd);
    }
    unlink(s->note);
}
static inline void screen_idle_recover(const struct screen_idle *s) {  // what a program that died in the dark has left
    char name[64]; FILE *f = fopen(s->note, "r"); if (!f) return;
    while (fgets(name, sizeof name, f)) { name[strcspn(name, "\r\n")] = 0; if (*name && !strchr(name, '/') && *name != '.') screen_idle_power(s, name, 0); }
    fclose(f); unlink(s->note);
}
static inline int screen_idle_active(struct screen_idle *s, double t) { // something was pressed; 1 = it was dark: that press has only switched the light on
    s->last = t; if (!s->n) return 0;
    for (int i = 0; i < s->n; i++) screen_idle_power(s, s->lit[i], 0);
    s->n = 0; unlink(s->note); return 1;
}
static inline int screen_idle_tick(struct screen_idle *s, double t, int held) {     // now and then; held = a button or stick is held down. 1 = has just gone dark
    if (!s->last || held) s->last = t;
    if (t < s->look) return 0;
    s->look = t + 0.25;
    if (s->n) {
        for (int i = 0; i < s->n; i++) if (screen_idle_power(s, s->lit[i], -1) == 0) { screen_idle_active(s, t); break; }
        return 0;
    }
    if (s->limit <= 0 || t - s->last < s->limit) return 0;
    s->last = t;
    DIR *d = opendir(s->dir); struct dirent *e; if (!d) return 0;
    while ((e = readdir(d)) && s->n < SCREEN_IDLE_PANELS)
        if (e->d_name[0] != '.' && strlen(e->d_name) < sizeof s->lit[0] && screen_idle_power(s, e->d_name, -1) == 0) strcpy(s->lit[s->n++], e->d_name);
    closedir(d); if (!s->n) return 0;
    FILE *f = fopen(s->note, "w"); if (f) { for (int i = 0; i < s->n; i++) fprintf(f, "%s\n", s->lit[i]); fclose(f); }
    for (int i = 0; i < s->n; i++) screen_idle_power(s, s->lit[i], 4);
    return 1;
}
#endif
