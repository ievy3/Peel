// Copyright 2026 Peel 3DS contributors, based on Azahar Emulator Project
// Licensed under GPLv3 or any later version
// Refer to the LICENSE.txt file included.

// C interface of azahar_libretro.so beside libretro: installed titles, live counters and the
// reason of an exit. Every function is found with dlsym and never throws. Every struct starts
// with its size: the caller sets it to sizeof(its own struct) and gets at most that much, so a
// newer core works with an older caller and the other way round.

#ifndef PEEL_API_H
#define PEEL_API_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ---- Titles. One worker process only, never in the process that runs a game. ---- */

enum peel_status {
    PEEL_OK = 0,
    PEEL_NOT_FOUND = 1,           /* the file or the save directory is not there */
    PEEL_IO = 2,                  /* reading failed */
    PEEL_NOT_CIA = 3,             /* no CIA, or its header or TMD makes no sense */
    PEEL_TRUNCATED = 4,           /* the file is shorter than its header says */
    PEEL_ENCRYPTED_TITLE_KEY = 5, /* contents encrypted with the title key */
    PEEL_ENCRYPTED_NCCH = 6,      /* contents with NCCH encryption */
    PEEL_UNSUPPORTED = 7,         /* system, TWL, download play, or contents that are no NCCH */
    PEEL_NO_SPACE = 8,
    PEEL_BUSY = 9,                /* a game runs, or another process holds the lock */
    PEEL_CANCELLED = 10,
    PEEL_HASH_MISMATCH = 11,      /* a content differs from the SHA-256 in the TMD */
    PEEL_WRITE = 12,              /* writing, syncing or renaming failed */
    PEEL_NOT_INSTALLED = 13,
    PEEL_INTERNAL = 14,
    PEEL_INCOMPLETE = 15,         /* required contents are missing */
    PEEL_BAD_ARGUMENT = 16        /* also: no session open */
};

enum peel_kind { PEEL_KIND_APP = 1, PEEL_KIND_DEMO = 2, PEEL_KIND_UPDATE = 3, PEEL_KIND_DLC = 4 };

/* Install flags are reserved. Pass zero. SHA-256 checks are mandatory. */

struct peel_cia_info {
    uint32_t size;
    int32_t language; /* in: SMDH title slot 0-15 wanted for `name` (1 English, 7 Korean) */
    uint64_t title_id;
    uint32_t kind;
    uint32_t version;
    uint32_t content_count; /* in the TMD */
    uint32_t present_count; /* in this file */
    uint64_t content_bytes; /* of the contents in this file */
    uint64_t needed_bytes;  /* free space an install asks for, clusters and reserve included */
    uint64_t free_bytes;    /* 0 without a session */
    uint32_t installed;     /* 1 if a version of this title is installed (needs a session) */
    uint32_t installed_version;
    uint32_t region_mask; /* of the SMDH, 0 unknown, 0x7fffffff all */
    uint32_t ticket_ok;   /* 0: the ticket is unusable and will be left out */
    char product_code[24];
    char name[256]; /* UTF-8, may be empty */
};

struct peel_title {
    uint32_t size;
    uint32_t kind;
    uint64_t title_id;
    uint64_t bytes; /* of the content files there are */
    uint32_t version;
    uint32_t complete;         /* 1: all required contents are there with the right size */
    uint32_t content_count;    /* in the TMD */
    uint32_t present_count;    /* on the card */
    uint32_t base_installed;   /* update, DLC: the application is installed as a title as well */
    uint32_t has_update;       /* application */
    uint32_t update_version;   /* application */
    uint32_t dlc_contents;     /* application: DLC contents on the card, without its index 0 */
    uint32_t has_save;         /* application: there is a save data directory */
    uint32_t region_mask;
    char product_code[24];
    char name[256]; /* UTF-8. Update, DLC: of the application if known. May be empty */
};

/* Sets the paths (save_dir is PEEL_SAVE; "Azahar/" is added), takes the lock and finishes or
 * undoes what an interrupted install or removal left behind. Call it before every launch too. */
int peel_titles_open_v1(const char* save_dir);
void peel_titles_close_v1(void);

/* Writes nothing. `out` is filled as far as the file could be read, whatever is returned. */
int peel_cia_inspect_v1(const char* path, struct peel_cia_info* out);

/* PEEL_OK only once the title is committed. Until then the installed version is untouched.
 * progress(ctx, done, total): non-zero cancels. done == total is reported after the commit. */
int peel_cia_install_v1(const char* path, int flags,
                        int (*progress)(void* ctx, uint64_t done, uint64_t total), void* ctx);

/* item(ctx, title) for each title, by title ID; non-zero stops (and is still PEEL_OK). */
int peel_titles_list_v1(int (*item)(void* ctx, const struct peel_title* title), void* ctx,
                        int smdh_language);

/* The file to launch an application or demo with. Use it unchanged: another spelling of the same
 * path makes the core take the title for a game card. */
int peel_title_path_v1(uint64_t title_id, char* out, size_t size);

/* Removes this one title (and its ticket). Save data, updates and DLC stay. */
int peel_title_remove_v1(uint64_t title_id);

/* ---- Live counters. Between retro_run calls, on the thread that calls retro_run. ---- */

#define PEEL_METRICS_VERSION 1

/* Totals since the core was loaded; they only grow, also over a save state load or a new
 * renderer. Take the difference of two calls. */
struct peel_metrics {
    uint32_t size;
    uint32_t version;
    uint64_t host_us;       /* CLOCK_MONOTONIC now */
    uint64_t system_frames; /* emulated VBlanks; speed = VBlanks / (seconds * 59.83) */
    uint64_t game_frames;   /* frames the game has made */
    uint64_t shader_waits;  /* draws that waited for their program */
    uint64_t shader_blocked_us;
    uint64_t shader_worst_us;       /* the longest wait so far */
    uint64_t shader_waits_over_16ms;
    uint64_t shader_skipped_draws;  /* left out as their program was not there */
    uint64_t shader_general_draws;  /* drawn with a stand-in */
    uint64_t shader_general_waits;  /* waits for a stand-in */
    uint64_t shader_shared_draws;   /* drawn with the program of another configuration */
    uint64_t shader_ahead_queued;   /* programs asked for ahead of their draw */
    uint64_t programs_made;         /* made by the compiler threads */
    uint64_t programs_evicted;
    uint64_t bottom_checks;         /* presentations whose lower screen could be kept */
    uint64_t bottom_reused;         /* and was */
    uint64_t renderers;             /* renderers made */
    uint32_t programs_live;         /* as of the last frame */
    uint32_t async_mode;            /* AZAHAR_GL_ASYNC_SHADERS in effect */
    uint32_t mem_available_kb;
    uint32_t swap_free_kb;
    uint32_t rss_kb;
    uint32_t reserved;
};

/* 0, or PEEL_BAD_ARGUMENT. Reads two files in /proc: call it about once a second. */
int peel_metrics_v1(struct peel_metrics* out);

/* ---- Why the core stopped ---- */

#define PEEL_EXIT_MAGIC 0x584c4550u /* "PELX" */
#define PEEL_EXIT_VERSION 1
#define PEEL_EXIT_FILE_SIZE 4096

enum peel_exit_phase {
    PEEL_PHASE_NONE = 0,
    PEEL_PHASE_INIT = 1,    /* retro_init */
    PEEL_PHASE_LOADING = 2, /* retro_load_game */
    PEEL_PHASE_RUNNING = 3, /* the game is loaded */
    PEEL_PHASE_UNLOADED = 4,/* retro_unload_game has returned */
    PEEL_PHASE_DEINIT = 5   /* retro_deinit has returned: an orderly exit */
};

enum peel_exit_category {
    PEEL_EXIT_NONE = 0,
    PEEL_EXIT_WARNING = 1,         /* a RunLoop error the emulation goes on after */
    PEEL_EXIT_LOAD_FAILED = 2,
    PEEL_EXIT_GAME_POWER_OFF = 3,  /* the game asked to be shut down */
    PEEL_EXIT_GUEST_EXCEPTION = 4, /* the emulated processor crashed */
    PEEL_EXIT_CORE_FATAL = 5,
    PEEL_EXIT_ASSERT = 6           /* ASSERT or UNREACHABLE: the process dies of SIGTRAP */
};

/* The first bytes of the file PEEL_EXIT_RECORD names (4096 bytes, the rest is 0; not written
 * without that variable). Little-endian, no padding, 504 bytes. */
struct peel_exit {
    uint32_t size;
    uint32_t version;
    uint32_t magic;
    uint32_t pid;
    uint32_t phase;
    uint32_t category;    /* the gravest so far */
    int32_t core_status;  /* Core::System::ResultStatus of it */
    uint32_t event_count; /* RunLoop errors */
    uint64_t title_id;
    uint64_t start_time; /* seconds, CLOCK_REALTIME */
    uint64_t event_time;
    uint32_t line; /* ASSERT */
    uint32_t reserved;
    char file[96];
    char function[96];
    char detail[248]; /* text, always ends with 0 */
};

/* A copy of the record as it is now. 0, or PEEL_BAD_ARGUMENT. */
int peel_exit_reason_v1(struct peel_exit* out);

#ifdef __cplusplus
}
#endif

#endif
