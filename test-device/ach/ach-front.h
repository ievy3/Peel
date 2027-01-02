// SPDX-License-Identifier: GPL-3.0-or-later
// Achievements in the game frontend: after every frame the set of the running title is checked
// against the game's memory, and each unlock gets a top-screen notice. The engine and the set
// format come from Peel-Achievements (see README.md here). Off without a core that has
// peel_memory_read_v1, without a set file for the title, or with PEEL_ACHIEVEMENTS=0.
#pragma once
#include "engine/include/peel/achievements_c.h"
#include "peel_memory.h"

// Weak, so that a test which builds peel.c without the engine still links. The feature is
// then off (see ach_init).
#pragma weak peel_ach_language
#pragma weak peel_ach_open
#pragma weak peel_ach_frame
#pragma weak peel_ach_next_unlock
#pragma weak peel_ach_reset
#pragma weak peel_ach_reset_progress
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
    double until, seen;                                  // `seen`: when it was last found on the screen
    char text[256];
} ach;

// PEEL_DATA_ROOT (platform.h) is where this device keeps Peel's files.
static const char *ach_root(void) { return envs("PEEL_ACH_DIR", PEEL_DATA_ROOT "/achievements"); }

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
    const char *root = ach_root();
    char set[400], dir[400], progress[400];
    if (snprintf(set, sizeof set, "%s/sets/%016llX.json", root, (unsigned long long)id) >= (int)sizeof set ||
        snprintf(dir, sizeof dir, "%s/progress", root) >= (int)sizeof dir ||
        snprintf(progress, sizeof progress, "%s/%016llX.json", dir, (unsigned long long)id) >= (int)sizeof progress) return;
    mkdir(root, 0755);
    mkdir(dir, 0755);
    peel_ach_language(envs("PEEL_MENU_LANGUAGE", "en")); // the codes are those of the set format
    int rc = peel_ach_open(set, progress, ach_read);
    ach.open = rc == PEEL_ACH_OK;
    ach.result = rc;
    snprintf(ach.error, sizeof ach.error, "%s", peel_ach_last_error());
    say("Achievements title=%016llX result=%d %s", (unsigned long long)id, rc, peel_ach_last_error());
}

static void ach_points(char *out, size_t size, unsigned points, int lang) {
    snprintf(out, size, pm_pick(lang, points == 1 ? "%u point" : "%u points", "%u점", "%u 分", "%u 分"), points);
}

// Where the other notices are made. There is one slot and every other notice takes it without
// asking, so an unlock is held here until its notice has been up for (nearly) its three seconds
// and is put up again after whatever replaced it.
static void ach_notice(void) {
    if (!ach.open && !ach.have) return;
    if (ach.have && ach.until) {
        if (note.until == ach.until) { ach.seen = now(); return; } // still ours
        // Another one in its place may have come long ago: saving a state blocks for seconds.
        if ((note.until ? ach.seen : now()) >= ach.until - 0.5) ach.have = 0;      // it has been seen
        else ach.until = 0;                              // replaced early: show it again
    }
    if (note.until) return;
    if (!ach.have) {
        struct peel_ach_unlock unlock;
        int past = 0;
        do {
            // What the loaded save was past already is no news: the list shows it, no notice does.
            memset(&unlock, 0, sizeof unlock);
            unlock.size = sizeof unlock;
            if (!ach.open || !peel_ach_next_unlock(&unlock)) unlock.id = 0;
            else if (unlock.from_save) past++;
        } while (unlock.id && unlock.from_save);
        if (past) say("Achievements: the save is past %d", past);
        if (!unlock.id) return;
        // What it is worth and how many there are now, and the title on a line of its own.
        const int lang = notice_language();
        char worth[40] = "";
        if (unlock.points) ach_points(worth, sizeof worth, unlock.points, lang);
        snprintf(ach.text, sizeof ach.text, "%s%s%s  ·  %u / %u\n%s",
                 pm_pick(lang, "Achievement unlocked", "업적 달성", "成就达成", "成就達成"),
                 *worth ? "  ·  " : "", worth, unlock.unlocked_count, unlock.total_count, unlock.title);
        ach.have = 1;
        ach.until = 0;
        say("Achievement id=%u points=%u unlocked=%u/%u", unlock.id, unlock.points, unlock.unlocked_count, unlock.total_count);
    }
    notice_render(0, 0, 0, 0, ach.text);
    if (note.until) { ach.seen = now(); ach.until = note.until = ach.seen + 3.0; }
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

// The player forgets every unlock of this title. 0: the files could not be written, nothing changed.
static int ach_forget(void) {
    if (!ach.open || !peel_ach_reset_progress || !peel_ach_reset_progress()) return 0;
    ach.have = 0;                                        // no notice for what is gone
    say("Achievements of %016llX were reset", (unsigned long long)ach.id);
    return 1;
}

static void ach_reset(void) { if (ach.open) peel_ach_reset(); }
static void ach_close(void) { if (ach.open) peel_ach_close(); ach.open = 0; }
