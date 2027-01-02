// SPDX-License-Identifier: GPL-3.0-or-later
// Host test of ach-front.h with the parts of peel.c it uses replaced by stand-ins, and this
// executable itself as the core: it exports the two memory functions and is opened with
// dlopen(NULL). Built twice by test.sh, with the engine and (NO_ENGINE) without.
#define _GNU_SOURCE
#include <assert.h>
#include <dlfcn.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static double clock_now = 100;
static double now(void) { return clock_now; }
static const char *envs(const char *k, const char *d) { const char *v = getenv(k); return v && *v ? v : d; }
static void say(const char *f, ...) { va_list a; va_start(a, f); vprintf(f, a); va_end(a); putchar('\n'); }
static const char *pm_pick(int lang, const char *en, const char *ko, const char *cn, const char *tw) {
    return lang == 1 ? ko : lang == 2 ? cn : lang == 3 ? tw : en;
}
static int language;
static int notice_language(void) { return language; }
static struct { double until; } note;
static char shown[256];
static int notices;
static void notice_render(int loading, int undo, int busy, int rc, const char *custom) {
    assert(!loading && !undo && !busy && !rc && custom);
    assert(strlen(custom) < sizeof shown); // what the real one keeps
    strcpy(shown, custom);
    notices++;
    note.until = now() + 1.6;
}

#define PEEL_DATA_ROOT "/data/peel"
#include "ach-front.h"

// ---- The core
static uint64_t title;
static unsigned char ram[0x10000]; // at 0x08010000
uint64_t peel_game_title_v1(void) { return title; }
int peel_memory_read_v1(uint32_t address, void *out, uint32_t size) {
    for (uint32_t i = 0; i < size; i++) {
        uint32_t at = address + i - 0x08010000u;
        ((unsigned char *)out)[i] = at < sizeof ram ? ram[at] : 0;
    }
    return 0;
}

#define SET(id, name) \
    "{\"format\":1,\"title_id\":\"" id "\",\"title\":\"Test\",\"achievements\":[" \
    "{\"id\":1,\"title\":\"" name "\",\"description\":\"d\",\"points\":5,\"trigger\":\"d0xH08012340=0_0xH08012340=1\"}," \
    "{\"id\":2,\"title\":\"Second\",\"description\":\"d\",\"points\":1,\"missable\":true," \
    "\"translations\":{\"ko\":{\"title\":\"둘째\",\"description\":\"설명\"}},\"trigger\":\"d0xH08012341=0_0xH08012341=1\"}]}"

static void put(const char *path, const char *text) {
    FILE *f = fopen(path, "wb"); assert(f); fputs(text, f); fclose(f);
}

int main(int argc, char **argv) {
    assert(argc == 2);
    setvbuf(stdout, NULL, _IONBF, 0);
    char path[512];
    unsetenv("PEEL_ACH_DIR");
    assert(!strcmp(ach_root(), "/data/peel/achievements"));
    setenv("PEEL_ACH_DIR", argv[1], 1);
    snprintf(path, sizeof path, "%s/sets", argv[1]); mkdir(argv[1], 0755); mkdir(path, 0755);
    snprintf(path, sizeof path, "%s/sets/0004000000AAAA00.json", argv[1]);
    put(path, SET("0004000000AAAA00", "First Steps"));
    // 40 Korean syllables are 120 bytes, close to the longest title the format allows.
    snprintf(path, sizeof path, "%s/sets/0004000000BBBB00.json", argv[1]);
    put(path, SET("0004000000BBBB00",
        "가나다라마바사아자차가나다라마바사아자차가나다라마바사아자차가나다라마바사아자차"));

    void *core = dlopen(NULL, RTLD_NOW);
    assert(core);
    ach_init(core);
#ifdef NO_ENGINE
    // Built without the engine: everything is a no-op.
    assert(!ach.title);
    title = 0x0004000000AAAA00ull;
    ach_frame(); ach_notice(); ach_reset(); ach_close();
    struct peel_ach_item none;
    assert(!ach_ready() && !ach_count() && !ach_item(0, &none) && !ach_forget());
    assert(!ach.open && !notices && !ach.have);
    puts("ok without engine");
    return 0;
#else
    assert(ach.title && ach.read && ach_ready());
    struct peel_ach_item item;
    assert(!ach_count() && !ach_item(0, &item)); // nothing open yet

    // No title yet: nothing is tried, so the first frames do not decide anything.
    ach_frame();
    assert(!ach.tried && !ach.open);

    title = 0x0004000000AAAA00ull;
    ach_frame();
    assert(ach.tried && ach.open);
    for (int i = 0; i < 3; i++) ach_frame();
    ach_notice();
    assert(!notices);

    // Two unlock on one frame. One notice shows at a time; the other waits for it to end.
    ram[0x2340] = ram[0x2341] = 1;
    ach_frame();
    ach_notice();
    printf("notices=%d shown=[%s]\n", notices, shown);
    assert(notices == 1 && !strcmp(shown, "Achievement unlocked  ·  5 points  ·  1 / 2\nFirst Steps"));
    assert(note.until == clock_now + 3.0);
    ach_notice();
    assert(notices == 1);

    // Another notice takes the slot after half a second: ours comes back when that one ends.
    clock_now += 0.5;
    note.until = clock_now + 1.6;
    strcpy(shown, "Saved");
    ach_notice();
    assert(notices == 1);
    clock_now += 1.7;
    note.until = 0; // peel.c clears it when a notice has been taken down
    ach_notice();
    assert(notices == 2 && !strcmp(shown, "Achievement unlocked  ·  5 points  ·  1 / 2\nFirst Steps"));
    assert(note.until == clock_now + 3.0);

    // Saving a state puts its own notice up at once and blocks. That time does not count.
    clock_now += 2.9;
    note.until = clock_now + 1.6;
    ach_notice();
    clock_now += 1.7;
    note.until = 0;
    ach_notice();
    assert(notices == 3 && strstr(shown, "First Steps"));

    // The pause menu opens over it: its time ends there unseen, so it comes back after.
    clock_now += 0.2;
    ach_notice();
    clock_now += 60;
    ach_notice();
    assert(notices == 3);                       // peel.c takes the old one down first
    note.until = 0;
    ach_notice();
    assert(notices == 4 && strstr(shown, "First Steps") && note.until == clock_now + 3.0);

    // Seen for its time: the next one follows.
    clock_now += 2.9;
    ach_notice();
    clock_now += 0.2;
    note.until = 0;
    language = 1;
    ach_notice();
    assert(notices == 5 && !strcmp(shown, "업적 달성  ·  1점  ·  2 / 2\nSecond")); // the set was opened in English
    clock_now += 2.9;
    ach_notice();
    clock_now += 0.2;
    note.until = 0;
    ach_notice();
    assert(notices == 5);

    // The list the pause menu shows.
    assert(ach.id == 0x0004000000AAAA00ull && ach_count() == 2);
    assert(ach_item(0, &item) && item.id == 1 && item.unlocked && !strcmp(item.title, "First Steps"));
    assert(ach_item(1, &item) && item.id == 2 && item.unlocked && item.points == 1 && item.missable);
    assert(!ach_item(2, &item));

    snprintf(path, sizeof path, "%s/progress/0004000000AAAA00.json", argv[1]);
    assert(!access(path, R_OK));
    ach_reset();
    ach_close();
    assert(!ach.open);

    // A long title fits whole.
    memset(&ach, 0, sizeof ach); memset(ram, 0, sizeof ram);
    language = 0; note.until = 0;
    ach_init(core);
    title = 0x0004000000BBBB00ull;
    ach_frame(); ach_frame();
    ram[0x2340] = 1;
    ach_frame();
    ach_notice();
    assert(notices == 6);
    size_t n = strlen(shown);
    assert(n > 120 && !strcmp(shown + n - 120,
        "가나다라마바사아자차가나다라마바사아자차가나다라마바사아자차가나다라마바사아자차"));
    ach_close();

    // What a save is past already comes without a notice, and the next real unlock has one.
    snprintf(path, sizeof path, "%s/sets/0004000000DDDD00.json", argv[1]);
    put(path, "{\"format\":1,\"title_id\":\"0004000000DDDD00\",\"title\":\"Test\",\"achievements\":["
        "{\"id\":1,\"title\":\"Old\",\"description\":\"d\",\"points\":1,\"trigger\":\"d0xH08012340=0_0xH08012340=1\",\"past\":\"0xH08012344=1_0xH08012340=1\"},"
        "{\"id\":2,\"title\":\"Old too\",\"description\":\"d\",\"points\":1,\"trigger\":\"d0xH08012341=0_0xH08012341=1\",\"past\":\"0xH08012344=1_0xH08012341=1\"},"
        "{\"id\":3,\"title\":\"New\",\"description\":\"d\",\"points\":1,\"trigger\":\"d0xH08012342=0_0xH08012342=1\"}]}");
    memset(&ach, 0, sizeof ach); memset(ram, 0, sizeof ram);
    note.until = 0;
    ram[0x2340] = ram[0x2341] = 1;
    ach_init(core);
    title = 0x0004000000DDDD00ull;
    ach_frame(); ach_frame();
    ram[0x2344] = 1;
    ach_frame(); ach_notice();
    assert(notices == 6 && !ach.have);
    assert(ach_item(0, &item) && item.unlocked && !item.unlock_time && ach_item(2, &item) && !item.unlocked);
    ram[0x2342] = 1;
    ach_frame(); ach_notice();
    assert(notices == 7 && strstr(shown, "3 / 3\nNew"));
    // The player resets: all of it is locked, its notice does not come back, and it stays that way.
    note.until = 0;
    assert(ach_forget());
    ach_frame(); ach_frame(); ach_notice();
    assert(notices == 7);
    for (int i = 0; i < 3; i++) assert(ach_item(i, &item) && !item.unlocked);
    ach_close();
    assert(!ach_forget());

    // Texts in the language of the menu.
    memset(&ach, 0, sizeof ach); memset(ram, 0, sizeof ram);
    setenv("PEEL_MENU_LANGUAGE", "ko", 1);
    ach_init(core);
    title = 0x0004000000BBBB00ull;
    ach_frame();
    assert(ach_item(1, &item) && !strcmp(item.title, "둘째") && !strcmp(item.description, "설명"));
    ach_close();
    unsetenv("PEEL_MENU_LANGUAGE");

    // A title without a set: tried once, then left alone.
    memset(&ach, 0, sizeof ach);
    ach_init(core);
    title = 0x0004000000CCCC00ull;
    ach_frame();
    assert(ach.tried && !ach.open);
    ach_frame(); ach_notice();
    assert(notices == 7);

    // Switched off by the user.
    memset(&ach, 0, sizeof ach);
    setenv("PEEL_ACHIEVEMENTS", "0", 1);
    ach_init(core);
    title = 0x0004000000AAAA00ull;
    ach_frame();
    assert(!ach.title && !ach.tried);

    puts("ok");
    return 0;
#endif
}
