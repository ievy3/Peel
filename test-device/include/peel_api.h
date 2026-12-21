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

/* ---- Where rendering waits, and render targets drawn at half size ---- */

#define PEEL_RENDER_METRICS_VERSION 1

/* Totals since the core was loaded; they only grow. The first 32 bytes are the part that was
 * agreed on first; later versions only add fields at the end. Times are in microseconds and are
 * the time a thread of the core stood still, which is not the time the GPU needed. The waits of
 * different threads overlap, so a sum over a second can be more than a second. */
struct peel_render_metrics {
    uint32_t size;
    uint32_t version;
    uint64_t wait_us; /* waits for the GPU: present_wait + readback + stream_wait + behind_wait */
    uint64_t scaled;  /* images of a render target drawn at half size */
    uint64_t defects; /* ... that were then used at full size: lines are missing in them */

    uint64_t presents;         /* retro_run calls that had an image to show */
    uint64_t presents_late;    /* ... whose image the GPU had not finished: the last one again */
    uint64_t present_waits;    /* ... that waited for it (emulation thread) */
    uint64_t present_wait_us;
    uint64_t readbacks;        /* pixels read back to guest memory (decoder thread) */
    uint64_t readback_us;
    uint64_t stream_waits;     /* stream buffers the GPU still read (decoder thread) */
    uint64_t stream_wait_us;
    uint64_t behind_waits;     /* an image more ahead of the GPU than allowed (decoder thread) */
    uint64_t behind_wait_us;
    uint64_t decoder_waits;    /* the emulation thread waited for the decoder thread */
    uint64_t decoder_wait_us;  /* (not in wait_us: CPU work, and the GPU waits above) */
    uint64_t images_drawn;     /* by the game's top screen; 0 without PEEL_GL_FRAMESKIP */
    uint64_t images_skipped;
    uint64_t unscaled;         /* images of targets that could be halved drawn at full size */
    uint64_t texels_saved;     /* guest pixels not drawn because of `scaled` */
    uint64_t checks;           /* pictures looked at, see PEEL_RENDER_CHECK in API.md; else 0 */
    uint64_t check_doubled;    /* ... in which every second line repeats the one before */
    uint64_t check_us;         /* what looking cost the threads of the core */

    /* Only read if `size` reaches here. GPU time of this process, from the kernel. Stays 0 with
     * gpu_valid 0 unless somebody has switched the kernel's job timing on; the core never does. */
    uint64_t gpu_fragment_us;
    uint64_t gpu_vertex_us;
    uint32_t gpu_mhz;          /* clock as of the last job; 0: not known */
    uint32_t gpu_valid;
};

/* 0, or PEEL_BAD_ARGUMENT (and nothing is written). Any size from 8 bytes on; `size` comes back
 * as the number of bytes written. Same thread and times as peel_metrics_v1. */
int peel_render_metrics_v1(struct peel_render_metrics* out);

/* ---- Modifications ---- */

#define PEEL_MOD_STATUS_VERSION 1

enum peel_mod_selection { PEEL_MOD_UNKNOWN = 0, PEEL_MOD_LEGACY = 1, PEEL_MOD_OFF = 2, PEEL_MOD_PROFILE = 3 };

enum peel_mod_header {
    PEEL_MOD_HEADER_NONE = 0,        /* no file: the header of the title itself */
    PEEL_MOD_HEADER_APPLIED = 1,
    /* From here on only for a profile, and the title is not started */
    PEEL_MOD_HEADER_NOT_A_FILE = 2,  /* a link, a directory, ... */
    PEEL_MOD_HEADER_UNREADABLE = 3,
    PEEL_MOD_HEADER_BAD_SIZE = 4,    /* neither 1024 nor 2048 bytes */
    PEEL_MOD_HEADER_BAD_CONTENT = 5, /* damaged or encrypted */
    PEEL_MOD_HEADER_OTHER_TITLE = 6
};

enum peel_mod_source {
    PEEL_MOD_FROM_NOWHERE = 0,
    PEEL_MOD_FROM_PROFILE = 1,       /* exheader.bin in the folder of the profile */
    PEEL_MOD_FROM_LEGACY_FOLDER = 2, /* exheader.bin in the folder of the title */
    PEEL_MOD_FROM_BESIDE_ROM = 3     /* <file>.exheader */
};

enum peel_mod_code {
    PEEL_MOD_CODE_NONE = 0, /* no patch */
    PEEL_MOD_CODE_APPLIED = 1,
    PEEL_MOD_CODE_CUT_OFF = 2, /* applied, but the program is larger than its header allows: the
                                  exheader.bin that belongs to the patch is missing. Started. */
    /* From here on the title is not started */
    PEEL_MOD_CODE_BAD_FORMAT = 3,
    PEEL_MOD_CODE_OTHER_SOURCE = 4, /* made for another version of the title */
    PEEL_MOD_CODE_FAILED = 5
};

struct peel_mod_status {
    uint32_t size;
    uint32_t version;
    uint64_t title_id; /* whose folder of modifications it is */
    uint32_t selection;
    uint32_t header;
    uint32_t header_source;
    uint32_t code;
    char profile[104]; /* name of the folder, for PEEL_MOD_PROFILE */
};

/* What the last start of a title did, also after one that failed. Since retro_load_game all 0
 * until the program is loaded. 0, or PEEL_BAD_ARGUMENT. Any thread. */
int peel_mod_status_v1(struct peel_mod_status* out);

/* ---- 3GX plugin (r30) ---- */

#define PEEL_PLUGIN_STATUS_VERSION 1

enum peel_plugin_state { PEEL_PLUGIN_OFF = 0, PEEL_PLUGIN_PENDING = 1, PEEL_PLUGIN_LOADED = 2,
                         PEEL_PLUGIN_FAILED = 3 };

enum peel_plugin_reason {
    PEEL_PLUGIN_OK = 0,
    PEEL_PLUGIN_NOT_FOUND = 1,
    PEEL_PLUGIN_NOT_A_FILE = 2,     /* a link, a folder, a device */
    PEEL_PLUGIN_UNREADABLE = 3,
    PEEL_PLUGIN_TOO_LARGE = 4,      /* file over 16 MiB, or a section over 5 MiB */
    PEEL_PLUGIN_NOT_3GX = 5,        /* wrong magic: no 3GX, or older than 3GX$0002 */
    PEEL_PLUGIN_CONSOLE_ONLY = 6,
    PEEL_PLUGIN_OTHER_TITLE = 7,    /* not in the file's list of titles */
    PEEL_PLUGIN_DAMAGED = 8,
    PEEL_PLUGIN_NO_LOADER_FUNCTION = 9,
    PEEL_PLUGIN_NO_MEMORY = 10,     /* no room in the emulated console */
    PEEL_PLUGIN_BAD_PATH = 11,      /* PEEL_3GX relative, too long or with control characters */
    PEEL_PLUGIN_HOMEBREW = 12,
    PEEL_PLUGIN_CHECKSUM = 13       /* the plugin's start code rejected it: the game is ended */
};

struct peel_plugin_status {
    uint32_t size;
    uint32_t version;
    uint64_t title_id;       /* the title the selection was for (as peel_mod_status) */
    uint32_t state;
    uint32_t reason;         /* for PEEL_PLUGIN_FAILED */
    uint32_t active;         /* plugin code runs in the game now (also one from a save state) */
    uint32_t active_matches; /* what runs now is the file PEEL_3GX names */
    uint32_t plugin_version;
    uint32_t targets;        /* titles the file lists; 0 = any */
    char name[64];           /* from the file: plain text only */
    char author[64];
    char active_path[256];
};

/* The 3GX plugin of the last retro_load_game and what runs now. 0, or PEEL_BAD_ARGUMENT. Any
 * thread. Settled once the game is loaded (after the first retro_run with a HW renderer). */
int peel_plugin_status_v1(struct peel_plugin_status* out);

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
    uint32_t load_diag; /* r30: what the game file looked like when retro_load_game refused it
                           (PEEL_DIAG_*); 0 = not looked at. Was `reserved` (always 0) */
    char file[96];
    char function[96];
    char detail[248]; /* text, always ends with 0 */
};

/* load_diag: bits 0-7 stage, bit 8 the content looks unencrypted, bits 16-23 errno */
enum peel_diag_stage {
    PEEL_DIAG_NONE = 0,
    PEEL_DIAG_OPEN = 1,          /* the file could not be opened (errno in bits 16-23) */
    PEEL_DIAG_SHORT = 2,         /* shorter than a header */
    PEEL_DIAG_UNKNOWN_MAGIC = 3, /* neither NCSD (.3ds/.cci) nor NCCH (.cxi) */
    PEEL_DIAG_PARTITION = 4,     /* NCSD: the first partition is empty or outside the file */
    PEEL_DIAG_CRYPTO_FLAG = 5,   /* NCCH says it is encrypted (no NoCrypto flag) */
    PEEL_DIAG_HEADER_OK = 6,     /* the header looks fine: the loader refused for another reason */
    PEEL_DIAG_COMPRESSED = 7,    /* a compressed container (.zcci, .zcxi): not looked into */
    PEEL_DIAG_READ = 8           /* reading failed in the middle (errno in bits 16-23) */
};
#define PEEL_DIAG_PLAIN_CONTENT 0x100u /* with stage 5: the ExeFS reads as plain text */

/* A copy of the record as it is now. 0, or PEEL_BAD_ARGUMENT. */
int peel_exit_reason_v1(struct peel_exit* out);

/* ---- Stalls ---- */

/* The last "peel-stall v1" line the core logged since retro_load_game (PEEL_STALL_LOG_S),
 * with " end=<s>s" added once that stall is over. Always ends with 0,
 * cut to `size`. PEEL_OK, PEEL_NOT_FOUND (none, or the log is off; `out` is ""), or
 * PEEL_BAD_ARGUMENT. Any thread, also while retro_run hangs; still there after unload. */
int peel_stall_report_v1(char* out, size_t size);

#ifdef __cplusplus
}
#endif

#endif
