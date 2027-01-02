// SPDX-License-Identifier: GPL-3.0-or-later
// Shared by the picker and the lightweight frontend. Only the core writes .ps1 files.
#pragma once
#include "../include/peel_paths.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#define XXH_INLINE_ALL
#include <xxhash.h>

#ifndef PEEL_SLOT_ROOT
#define PEEL_SLOT_ROOT PEEL_DATA_ROOT "/states/r24u"
#endif
enum { SLOT_COUNT=5, SLOT_W=244, SLOT_H=147 };
struct slot_info {
    char dir[256], path[300], date[32];
    time_t when;
    long ns;
    uint64_t bytes;
};
struct slot_set { struct slot_info item[SLOT_COUNT]; int latest; };
struct slot_picture {
    uint64_t bytes, stamp;
    uint32_t version, mode;
    uint32_t pixels[SLOT_W*SLOT_H];
};

// Must match PeelState::identify, including the path passed to the core.
static inline int slot_scan(struct slot_set *set,const char *rom) {
    memset(set,0,sizeof *set);
    set->latest=-1;
    if (!rom || !*rom) return 0;
    FILE *in=fopen(rom,"rb");
    if (!in) return 0;
    struct stat st;
    if (fstat(fileno(in),&st) || !S_ISREG(st.st_mode) || st.st_size<=0) { fclose(in); return 0; }
    uint64_t id=XXH64(rom,strlen(rom),st.st_size);
    unsigned char sample[16384];
    size_t n=st.st_size<16384?(size_t)st.st_size:sizeof sample;
    for (int i=0;i<3;i++) {
        if (fseeko(in,(st.st_size-(off_t)n)*i/2,SEEK_SET) || fread(sample,1,n,in)!=n) {
            fclose(in); return 0;
        }
        id=XXH64(sample,n,id);
    }
    fclose(in);
    for (int i=0;i<SLOT_COUNT;i++) {
        struct slot_info *s=&set->item[i];
        if (i) snprintf(s->dir,sizeof s->dir,"%s/slot%d",PEEL_SLOT_ROOT,i+1);
        else snprintf(s->dir,sizeof s->dir,"%s",PEEL_SLOT_ROOT);
        snprintf(s->path,sizeof s->path,"%s/%016llx.ps1",s->dir,(unsigned long long)id);
        if (lstat(s->path,&st) || !S_ISREG(st.st_mode) || st.st_size<=0) continue;
        s->when=st.st_mtime; s->ns=st.st_mtim.tv_nsec; s->bytes=st.st_size;
        struct tm local;
        if (localtime_r(&s->when,&local)) strftime(s->date,sizeof s->date,"%Y-%m-%d %H:%M",&local);
        int last=set->latest;
        if (last<0 || s->when>set->item[last].when ||
            (s->when==set->item[last].when && s->ns>=set->item[last].ns)) set->latest=i;
    }
    return 1;
}
static inline int slot_picture_read(const struct slot_info *s,struct slot_picture *pic) {
    if (!s->bytes) return 0;
    char path[320]; snprintf(path,sizeof path,"%s.thumb",s->path);
    FILE *in=fopen(path,"rb");
    if (!in) return 0;
    int ok=fread(pic,sizeof *pic,1,in)==1 && pic->version==1 && pic->bytes==s->bytes &&
           pic->stamp==(uint64_t)s->when && pic->mode<=2;
    fclose(in);
    return ok;
}
static inline int slot_picture_write(const struct slot_info *s,struct slot_picture *pic) {
    char path[320],tmp[352];
    snprintf(path,sizeof path,"%s.thumb",s->path);
    snprintf(tmp,sizeof tmp,"%s.XXXXXX",path);
    struct stat st;
    if (stat(s->path,&st)) return 0;
    pic->version=1; pic->stamp=st.st_mtime; pic->bytes=st.st_size;
    int fd=mkstemp(tmp);
    if (fd<0) return 0;
    FILE *out=fdopen(fd,"wb");
    if (!out) { close(fd); unlink(tmp); return 0; }
    int ok=fwrite(pic,sizeof *pic,1,out)==1 && !fflush(out) && !fsync(fd);
    if (fclose(out) || !ok || rename(tmp,path)) { unlink(tmp); return 0; }
    return 1;
}

// Dedicated state streams per ROM and scale mode, outside the manual slot list.
static inline int slot_extra_info(struct slot_info *out,const struct slot_set *slots,unsigned mode,int kind) {
    memset(out,0,sizeof *out);
    const char *key=strrchr(slots->item[0].path,'/');
    if (!key || !key[1] || mode>2) return 0;
    const char *name=kind==2?"rescue":kind==1?"quick":"undo";
    int n=snprintf(out->dir,sizeof out->dir,"%s/%s-%u",PEEL_SLOT_ROOT,name,mode);
    if (n<0 || (size_t)n>=sizeof out->dir) return 0;
    n=snprintf(out->path,sizeof out->path,"%s%s",out->dir,key);
    if (n<0 || (size_t)n>=sizeof out->path) return 0;
    struct stat st;
    if (!lstat(out->path,&st) && S_ISREG(st.st_mode) && st.st_size>0) {
        out->bytes=st.st_size;
        out->when=st.st_mtime; out->ns=st.st_mtim.tv_nsec;
        struct tm local;
        if (localtime_r(&out->when,&local))
            strftime(out->date,sizeof out->date,"%Y-%m-%d %H:%M",&local);
    }
    return 1;
}

static inline int slot_undo_info(struct slot_info *out,const struct slot_set *slots,unsigned mode) {
    return slot_extra_info(out,slots,mode,0);
}
// Quick Resume is independent of all five manual slots and the undo stream.
static inline int slot_quick_info(struct slot_info *out,const struct slot_set *slots,unsigned mode) {
    return slot_extra_info(out,slots,mode,1);
}
// No preview is needed under pressure. The directory identifies the scale mode.
static inline int slot_rescue_info(struct slot_info *out,const struct slot_set *slots,unsigned mode) {
    return slot_extra_info(out,slots,mode,2);
}
#ifdef PEEL_BACKGROUND_SAVE
#include <dirent.h>
static inline int slot_later(const struct timespec *a,time_t s,long ns) {
    return a->tv_sec>s || (a->tv_sec==s && a->tv_nsec>ns);
}
static inline void slot_newest(const char *dir,int depth,struct timespec *out) {
    DIR *d=depth?opendir(dir):NULL;
    if (!d) return;
    for (struct dirent *e;(e=readdir(d));) {
        char path[1024]; struct stat st;
        if (!strcmp(e->d_name,".") || !strcmp(e->d_name,"..")) continue;
        int n=snprintf(path,sizeof path,"%s/%s",dir,e->d_name);
        if (n<0 || (size_t)n>=sizeof path || lstat(path,&st)) continue;
        if (S_ISDIR(st.st_mode)) slot_newest(path,depth-1,out);
        else if (S_ISREG(st.st_mode) && slot_later(&st.st_mtim,out->tv_sec,out->tv_nsec)) *out=st.st_mtim;
    }
    closedir(d);
}
// When the game itself last saved. Zero when it never did or has no title ID.
static inline struct timespec slot_game_saved(const char *root,unsigned long long title) {
    struct timespec t={0,0};
    char path[1024];
    const char *zero="00000000000000000000000000000000";
    unsigned high=(unsigned)(title>>32), low=(unsigned)title;
    if (!title) return t;
    int n=snprintf(path,sizeof path,"%s/Azahar/sdmc/Nintendo 3DS/%s/%s/title/%08x/%08x/data",root,zero,zero,high,low);
    if (n>0 && (size_t)n<sizeof path) slot_newest(path,8,&t);
    // Extra data. Its ID is nearly always the unique ID of the title.
    n=snprintf(path,sizeof path,"%s/Azahar/sdmc/Nintendo 3DS/%s/%s/extdata/00000000/%08x",root,zero,zero,low>>8);
    if (n>0 && (size_t)n<sizeof path) slot_newest(path,8,&t);
    return t;
}
// A checkpoint from before the last save in the game would take that progress back.
static inline int slot_current(const struct slot_info *s,const struct timespec *saved) {
    return s->bytes && !slot_later(saved,s->when,s->ns);
}
#endif
enum { SLOT_BUSY=3, SLOT_RESTORE_FAILED=5, SLOT_BACKUP_FAILED=8, SLOT_RESUME_TRIES=15, SLOT_RESUME_GAP=20 };
// Busy is returned before deserialization begins. Only that result may be
// retried by the picker; a partially restored core must never run again.
// The caller spaces the attempts 20 frames apart, about five seconds in all.
static inline int slot_resume_retry(int result, int *attempts) {
    if (result!=SLOT_BUSY || *attempts>=SLOT_RESUME_TRIES) return 0;
    ++*attempts;
    return 1;
}
typedef int (*slot_io)(const char*,const char*,int);
static inline int slot_protected_load(slot_io io,const char *rom,const struct slot_info *target,
                                      const struct slot_info *backup,int protect) {
    if (!target->bytes) return 1;
    if (protect) {
        // The core streams to a temporary file, fsyncs and renames before it returns.
        if (!backup->dir[0] || !strcmp(target->dir,backup->dir) || io(backup->dir,rom,0))
            return SLOT_BACKUP_FAILED;
    }
    return io(target->dir,rom,1);
}
