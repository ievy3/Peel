// SPDX-License-Identifier: GPL-3.0-or-later
// Achievements in the game frontend: after every frame the set of the running title is checked
// against the game's memory, and each unlock gets a top-screen notice. The engine and the set
// format come from Peel-3DS-Achievements (see README.md here). Off without a core that has
// peel_memory_read_v1, without a set file for the title, or with PEEL_ACHIEVEMENTS=0.
#pragma once
#include "engine/include/peel/achievements_c.h"
#include "peel_memory.h"

// Weak, so that a test which builds peel.c without the engine still links. The feature is
// then off (see ach_init).
#pragma weak peel_ach_open
#pragma weak peel_ach_frame
#pragma weak peel_ach_next_unlock
#pragma weak peel_ach_reset
#pragma weak peel_ach_close
#pragma weak peel_ach_last_error
#pragma weak peel_ach_count
#pragma weak peel_ach_item

static struct {
    uint64_t (*title)(void);
    int (*read)(uint32_t, void *, uint32_t);
    int tried, open;
    uint64_t id; // the running title, once it is known
    int waited;  // frames run without the core naming a title
    int result;  // of peel_ach_open, once tried
    char error[200];
    // The notice being shown: kept until it has had its time, because any other notice may
    // take the one slot there is.
    int have;
    double until;
    char text[128];
} ach;

static int ach_read(uint32_t address, void *out, uint32_t size) { return ach.read(address, out, size); }

static void ach_init(void *core) {
    if (!peel_ach_open || !strcmp(envs("PEEL_ACHIEVEMENTS", "1"), "0")) return;
    ach.title = dlsym(core, "peel_game_title_v1");
    ach.read = dlsym(core, "peel_memory_read_v1");
    if (!ach.title || !ach.read) ach.title = NULL;
}

// Right after retro_run. The title ID is not known during the first frames.
static void ach_frame(void) {
    if (!ach.title) return;
    if (ach.open) { peel_ach_frame(); return; }
    if (ach.tried) return;
    uint64_t id = ach.title();
    if (!id) { if (ach.waited < 100000) ach.waited++; return; }
    ach.tried = 1;
    ach.id = id;
    const char *root = envs("PEEL_ACH_DIR", "/data/peel/achievements");
    char set[400], dir[400], progress[400];
    if (snprintf(set, sizeof set, "%s/sets/%016llX.json", root, (unsigned long long)id) >= (int)sizeof set ||
        snprintf(dir, sizeof dir, "%s/progress", root) >= (int)sizeof dir ||
        snprintf(progress, sizeof progress, "%s/%016llX.json", dir, (unsigned long long)id) >= (int)sizeof progress) return;
    mkdir(root, 0755);
    mkdir(dir, 0755);
    int rc = peel_ach_open(set, progress, ach_read);
    ach.open = rc == PEEL_ACH_OK;
    ach.result = rc;
    snprintf(ach.error, sizeof ach.error, "%s", peel_ach_last_error());
    say("Achievements title=%016llX result=%d %s", (unsigned long long)id, rc, peel_ach_last_error());
}

// Where the other notices are made. There is one slot and every other notice takes it without
// asking, so an unlock is held here until its notice has been up for (nearly) its three seconds
// and is put up again after whatever replaced it.
static void ach_notice(void) {
    if (!ach.open && !ach.have) return;
    if (ach.have && ach.until) {
        if (note.until == ach.until) return;             // still ours
        if (now() >= ach.until - 0.5) ach.have = 0;      // it has been seen
        else ach.until = 0;                              // replaced early: show it again
    }
    if (note.until) return;
    if (!ach.have) {
        struct peel_ach_unlock unlock;
        memset(&unlock, 0, sizeof unlock);
        unlock.size = sizeof unlock;
        if (!ach.open || !peel_ach_next_unlock(&unlock)) return;
        // notice_render keeps 127 bytes. Cut the title at a character, not inside one.
        size_t n = strlen(unlock.title);
        if (n > 84) { n = 84; while (n && ((unsigned char)unlock.title[n] & 0xC0) == 0x80) n--; unlock.title[n] = 0; }
        snprintf(ach.text, sizeof ach.text, "%s  /  %.84s", pm_pick(notice_language(), "Achievement", "업적 달성", "成就达成", "成就達成"), unlock.title);
        ach.have = 1;
        ach.until = 0;
        say("Achievement id=%u points=%u unlocked=%u/%u", unlock.id, unlock.points, unlock.unlocked_count, unlock.total_count);
    }
    notice_render(0, 0, 0, 0, ach.text);
    if (note.until) ach.until = note.until = now() + 3.0;
    else ach.have = 0;                                   // no fonts: nothing can be shown
}

// For the list in the pause menu.
static int ach_ready(void) { return ach.title != NULL; }
static uint32_t ach_count(void) { return ach.open ? peel_ach_count() : 0; }
static int ach_item(uint32_t index, struct peel_ach_item *item) {
    memset(item, 0, sizeof *item);
    item->size = sizeof *item;
    return ach.open && peel_ach_item(index, item);
}

static void ach_reset(void) { if (ach.open) peel_ach_reset(); }
static void ach_close(void) { if (ach.open) peel_ach_close(); ach.open = 0; }
