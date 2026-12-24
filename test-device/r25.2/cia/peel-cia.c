// Copyright 2026 Peel 3DS contributors
// Licensed under GPLv3 or any later version
//
// peel-cia: installed titles from a shell, through the functions of azahar_libretro.so beside it.
// A process of its own, so that all the memory is free again before a game starts.
//
//   peel-cia inspect <path> [language]    one JSON line
//   peel-cia install <path> `progress N`, 100 only after the commit
//   peel-cia list [language]                  one JSON line for each title
//   peel-cia path <title id>                  the file to launch
//   peel-cia remove <title id>
//   peel-cia recover                          finishes what was interrupted
//
// PEEL_SAVE: save directory, as for the game. PEEL_CORE: another core.
// Exit status: enum peel_status, 64 for a wrong command line, 65 if the core cannot be used.
// The last line of stderr is `reason <word>`.

#define _GNU_SOURCE
#include "../../include/peel_paths.h"
#include <dlfcn.h>
#include <errno.h>
#include <inttypes.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "peel_api.h"

enum { USAGE = 64, NO_CORE = 65 };

static volatile sig_atomic_t cancelled;

static void on_signal(int signal) {
    (void)signal;
    cancelled = 1;
}

static const char* word(int status) {
    static const char* const words[] = {
        "ok",          "not_found", "io",        "not_cia",       "truncated",     "encrypted",
        "encrypted_ncch", "unsupported", "no_space", "busy",      "cancelled",     "hash_mismatch",
        "write",       "not_installed", "internal", "incomplete", "bad_argument"};
    if (status == USAGE) return "usage";
    if (status == NO_CORE) return "no_core";
    return status >= 0 && status <= PEEL_BAD_ARGUMENT ? words[status] : "internal";
}

// Without the destructors of the core's static objects, which are not made for this
static _Noreturn void leave(int status) {
    if (fflush(stdout) != 0 && status == 0) status = PEEL_IO;
    fprintf(stderr, "reason %s\n", word(status));
    _exit(status);
}

static void* core;

static void* function(const char* name) {
    void* const found = dlsym(core, name);
    if (!found) {
        fprintf(stderr, "peel-cia: the core has no %s\n", name);
        leave(NO_CORE);
    }
    return found;
}

static void load_core(void) {
    char path[4096];
    const char* const wanted = getenv("PEEL_CORE");
    if (wanted && *wanted) {
        snprintf(path, sizeof(path), "%s", wanted);
    } else {
        const ssize_t size = readlink("/proc/self/exe", path, sizeof(path) - 32);
        char* const slash = size > 0 ? memrchr(path, '/', (size_t)size) : NULL;
        if (!slash) leave(NO_CORE);
        strcpy(slash + 1, "azahar_libretro.so");
    }
    core = dlopen(path, RTLD_LAZY | RTLD_LOCAL);
    if (!core) {
        fprintf(stderr, "peel-cia: %s\n", dlerror());
        leave(NO_CORE);
    }
}

static int is_dir(const char* path) {
    struct stat st;
    return stat(path, &st) == 0 && S_ISDIR(st.st_mode);
}

static int open_titles(void) {
    const char* save = getenv("PEEL_SAVE");
    if (!save || !*save) { // (the rule of run-peel and manage.py)
        save = PEEL_LEGACY_ROOT "/save";
        if (!is_dir(save)) {
            save = PEEL_DATA_ROOT "/save";
            if (is_dir(PEEL_DATA_ROOT)) mkdir(save, 0777);
        }
    }
    int (*open_v1)(const char*) = function("peel_titles_open_v1");
    return open_v1(save);
}

static void put_string(const char* key, const char* text) {
    printf(",\"%s\":\"", key);
    for (const unsigned char* c = (const unsigned char*)text; *c; c++) {
        if (*c == '"' || *c == '\\') printf("\\%c", *c);
        else if (*c < 0x20) printf("\\u%04x", *c);
        else putchar(*c);
    }
    putchar('"');
}

static const char* kind_name(uint32_t kind) {
    static const char* const names[] = {"unsupported", "game", "demo", "update", "dlc"};
    return kind < sizeof(names) / sizeof(*names) ? names[kind] : names[0];
}

static int item(void* ctx, const struct peel_title* t) {
    (void)ctx;
    printf("{\"title_id\":\"%016" PRIx64 "\",\"kind\":\"%s\",\"version\":%u,\"bytes\":%" PRIu64
           ",\"complete\":%s,\"contents\":%u,\"present\":%u,\"region\":%u",
           t->title_id, kind_name(t->kind), t->version, t->bytes, t->complete ? "true" : "false",
           t->content_count, t->present_count, t->region_mask);
    if (t->kind == PEEL_KIND_APP || t->kind == PEEL_KIND_DEMO) {
        printf(",\"save\":%s", t->has_save ? "true" : "false");
    }
    if (t->kind == PEEL_KIND_APP) {
        if (t->has_update) printf(",\"update\":%u", t->update_version);
        else printf(",\"update\":null");
        printf(",\"dlc\":%u", t->dlc_contents);
    } else if (t->kind != PEEL_KIND_DEMO) {
        printf(",\"base\":%s", t->base_installed ? "true" : "false");
    }
    put_string("product", t->product_code);
    put_string("name", t->name);
    puts("}");
    return cancelled;
}

// Reject unusable DLC tickets in both the preview and installation paths.
// ticket_ok is a structural check and does not authenticate a ticket.
static int validate_package(const char* path, struct peel_cia_info* info) {
    int (*inspect_v1)(const char*, struct peel_cia_info*) = function("peel_cia_inspect_v1");
    int rc = inspect_v1(path, info);
    if (rc == PEEL_OK && info->kind == PEEL_KIND_DLC && !info->ticket_ok) {
        return PEEL_UNSUPPORTED;
    }
    return rc;
}

static int inspect(const char* path, int language) {
    struct peel_cia_info i = {.size = sizeof(i), .language = language};
    const int status = validate_package(path, &i);
    printf("{\"status\":%d,\"reason\":\"%s\"", status, word(status));
    if (i.content_count != 0) { // (the TMD could be read)
        printf(",\"title_id\":\"%016" PRIx64 "\",\"kind\":\"%s\",\"version\":%u,\"contents\":%u"
               ",\"present\":%u,\"bytes\":%" PRIu64 ",\"needed\":%" PRIu64 ",\"free\":%" PRIu64
               ",\"ticket\":%s,\"region\":%u",
               i.title_id, kind_name(i.kind), i.version, i.content_count, i.present_count,
               i.content_bytes, i.needed_bytes, i.free_bytes, i.ticket_ok ? "true" : "false",
               i.region_mask);
        if (i.installed) printf(",\"installed\":%u", i.installed_version);
        else printf(",\"installed\":null");
        put_string("product", i.product_code);
        put_string("name", i.name);
    }
    puts("}");
    return status;
}

static int progress(void* ctx, uint64_t done, uint64_t total) {
    int* const last = ctx;
    const int percent = (int)(done * 100 / total);
    if (percent != *last) {
        *last = percent;
        printf("progress %d\n", percent);
        fflush(stdout);
    }
    return cancelled;
}

static int parse_id(const char* text, uint64_t* id) {
    char* end;
    if (strlen(text) != 16 || strspn(text, "0123456789abcdefABCDEF") != 16) return 0;
    *id = strtoull(text, &end, 16);
    return 1;
}

static _Noreturn void usage(void) {
    fputs("usage: peel-cia inspect <file> [language] | install <file> | "
          "list [language] | path <title id> | remove <title id> | recover\n",
          stderr);
    leave(USAGE);
}

int main(int argc, char** argv) {
    const struct sigaction stop = {.sa_handler = on_signal, .sa_flags = SA_RESTART};
    sigaction(SIGINT, &stop, NULL);
    sigaction(SIGTERM, &stop, NULL);
    signal(SIGPIPE, SIG_IGN);
    if (argc < 2) usage();
    const char* const command = argv[1];
    const int first = 2;
    const char* const argument = argc > first ? argv[first] : NULL;
    const int more = argc - first;
    uint64_t id = 0;
    int status;

    if (!strcmp(command, "inspect") && (more == 1 || more == 2)) {
        load_core();
        status = open_titles();
        // (Busy: the file can still be looked at, without what is installed)
        if (status == PEEL_OK || status == PEEL_BUSY) {
            status = inspect(argument, more == 2 ? atoi(argv[first + 1]) : 1);
        }
    } else if (!strcmp(command, "install") && more == 1) {
        load_core();
        status = open_titles();
        if (status == PEEL_OK) {
            int (*install_v1)(const char*, int, int (*)(void*, uint64_t, uint64_t), void*) =
                function("peel_cia_install_v1");
            int last = -1;
            struct peel_cia_info info = {.size = sizeof(info), .language = 1};
            status = validate_package(argument, &info);
            if (status == PEEL_OK) status = install_v1(argument, 0, progress, &last);
        }
    } else if (!strcmp(command, "list") && more <= 1) {
        load_core();
        status = open_titles();
        if (status == PEEL_OK) {
            int (*list_v1)(int (*)(void*, const struct peel_title*), void*, int) =
                function("peel_titles_list_v1");
            status = list_v1(item, NULL, argument ? atoi(argument) : 1);
        }
    } else if (!strcmp(command, "path") && more == 1 && parse_id(argument, &id)) {
        load_core();
        status = open_titles();
        if (status == PEEL_OK) {
            int (*path_v1)(uint64_t, char*, size_t) = function("peel_title_path_v1");
            char path[4096];
            status = path_v1(id, path, sizeof(path));
            if (status == PEEL_OK) puts(path);
        }
    } else if (!strcmp(command, "remove") && more == 1 && parse_id(argument, &id)) {
        load_core();
        status = open_titles();
        if (status == PEEL_OK) {
            int (*remove_v1)(uint64_t) = function("peel_title_remove_v1");
            status = remove_v1(id);
        }
    } else if (!strcmp(command, "recover") && more == 0) {
        load_core();
        status = open_titles();
    } else {
        usage();
    }
    leave(status);
}
