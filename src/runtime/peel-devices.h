// Peel: camera picture and amiibo from files, for the console parts the handheld lacks.
// Included by peel.c after state-notice.h. The core entry points are optional: an older core
// simply reports that the feature is unavailable.
//   F + L2 : next picture from $PEEL_CAMERA_DIR (default /data/peel/camera, PNG), then "off"
//   F + B  : put the next amiibo from $PEEL_AMIIBO_DIR (default /data/peel/amiibo, .bin) on
//            the reader while the game asks for one; otherwise take it off
// Licensed under GPLv2 or any later version.
#pragma once
#include "../include/peel_paths.h"
#include <dirent.h>
#include <strings.h>

static int (*core_camera_image)(const char *);
static int (*core_amiibo_waiting)(void);
static int (*core_amiibo_load)(const char *);
static void (*core_amiibo_remove)(void);
static int cam_pick = -1, amiibo_pick = -1, amiibo_on;

static void devices_bind(void *core) {
    if (!core) return;
    core_camera_image = dlsym(core, "peel_camera_image");
    core_amiibo_waiting = dlsym(core, "peel_amiibo_waiting");
    core_amiibo_load = dlsym(core, "peel_amiibo_load");
    core_amiibo_remove = dlsym(core, "peel_amiibo_remove");
}

static int dev_cmp(const void *a, const void *b) { return strcasecmp(a, b); }

// Sorted file names in dir ending with ext (case ignored). Returns the count.
enum { DEV_MAX = 64, DEV_NAME = 160 };
static int dev_list(const char *dir, const char *ext, char names[DEV_MAX][DEV_NAME]) {
    if(strlen(dir)>512-DEV_NAME-1) return 0;
    DIR *d = opendir(dir);
    if (!d) return 0;
    int n = 0; size_t el = strlen(ext);
    for (struct dirent *e; (e = readdir(d)) && n < DEV_MAX; ) {
        size_t l = strlen(e->d_name);
        if (e->d_name[0] == '.' || l <= el || l >= DEV_NAME || strcasecmp(e->d_name + l - el, ext)) continue;
        struct stat st;
        if(fstatat(dirfd(d),e->d_name,&st,AT_SYMLINK_NOFOLLOW) || !S_ISREG(st.st_mode)) continue;
        memcpy(names[n++], e->d_name, l + 1);
    }
    closedir(d);
    qsort(names, n, DEV_NAME, dev_cmp);
    return n;
}

static void dev_notice(const char *text) { notice_render(0, 0, 0, 0, text); }

static int camera_list(const char *dir, char names[DEV_MAX][DEV_NAME]) {
    int n = dev_list(dir, ".png", names);
#ifdef PEEL_CAMERA_FILE // the one that the player has chosen in the app goes first
    for (int i = 1; i < n; i++) if (!strcmp(names[i], PEEL_CAMERA_FILE)) {
        memmove(names[1], names[0], (size_t)i * DEV_NAME);
        strcpy(names[0], PEEL_CAMERA_FILE);
        break;
    }
#endif
    return n;
}

static void camera_next(void) {
    int lang = notice_language();
    char msg[200];
    if (!core_camera_image) { dev_notice(pm_pick(lang, "Camera picture needs a newer core", "이 코어는 카메라 그림을 지원하지 않음", "此核心不支持相机图片", "此核心不支援相機圖片")); return; }
    const char *dir = envs("PEEL_CAMERA_DIR", PEEL_DATA_ROOT "/camera");
    static char names[DEV_MAX][DEV_NAME];
    int n = camera_list(dir, names);
    if (!n) {
        if(cam_pick>=0) { core_camera_image(NULL);cam_pick=-1; }
        snprintf(msg, sizeof msg, "%s %s", pm_pick(lang, "No PNG in", "PNG 없음:", "没有 PNG:", "沒有 PNG:"), dir);
        dev_notice(msg); return;
    }
    cam_pick = cam_pick + 1 > n ? 0 : cam_pick + 1;   // 0..n-1 = pictures, n = off
    if (cam_pick == n) {
        core_camera_image(NULL); cam_pick = -1;
        dev_notice(pm_pick(lang, "Camera: off", "카메라: 끔", "相机: 关", "相機: 關"));
        say("카메라 그림 끔");
        return;
    }
    char path[512]; snprintf(path, sizeof path, "%.*s/%.*s", 512-DEV_NAME-1, dir, DEV_NAME-1, names[cam_pick]);
    int rc = core_camera_image(path);
    snprintf(msg, sizeof msg, "%s %s", rc ? pm_pick(lang, "Cannot read", "읽을 수 없음:", "无法读取:", "無法讀取:") : pm_pick(lang, "Camera:", "카메라:", "相机:", "相機:"), names[cam_pick]);
    dev_notice(msg);
    say("Camera result %d",rc);
}

#ifdef PEEL_CAMERA_FILE
// The app has put a new picture there. It counts as one of camera_next's.
static void camera_show(const char *name) {
    static char names[DEV_MAX][DEV_NAME];
    int n = camera_list(envs("PEEL_CAMERA_DIR", PEEL_DATA_ROOT "/camera"), names);
    for (int i = 0; i < n; i++) if (!strcmp(names[i], name)) { cam_pick = i - 1; camera_next(); return; }
    dev_notice(pm_pick(notice_language(), "Too many pictures in camera", "camera 폴더에 사진이 너무 많음", "camera 中图片过多", "camera 中圖片過多"));
}
#endif

static void amiibo_next(void) {
    int lang = notice_language();
    char msg[200];
    if (!core_amiibo_load || !core_amiibo_waiting || !core_amiibo_remove) {
        dev_notice(pm_pick(lang, "amiibo needs a newer core", "이 코어는 아미보를 지원하지 않음", "此核心不支持 amiibo", "此核心不支援 amiibo")); return;
    }
    if (!core_amiibo_waiting()) {
        if (amiibo_on) {
            core_amiibo_remove(); amiibo_on = 0;
            dev_notice(pm_pick(lang, "amiibo removed", "아미보를 뗌", "已移开 amiibo", "已移開 amiibo"));
            say("아미보 뗌");
        } else dev_notice(pm_pick(lang, "The game is not asking for an amiibo", "게임이 아미보를 기다리지 않음", "游戏未在等待 amiibo", "遊戲未在等待 amiibo"));
        return;
    }
    const char *dir = envs("PEEL_AMIIBO_DIR", PEEL_DATA_ROOT "/amiibo");
    static char names[DEV_MAX][DEV_NAME];
    int n = dev_list(dir, ".bin", names);
    if (!n) {
        snprintf(msg, sizeof msg, "%s %s", pm_pick(lang, "No .bin in", ".bin 없음:", "没有 .bin:", "沒有 .bin:"), dir);
        dev_notice(msg); return;
    }
    amiibo_pick = (amiibo_pick + 1) % n;
    char path[512]; snprintf(path, sizeof path, "%.*s/%.*s", 512-DEV_NAME-1, dir, DEV_NAME-1, names[amiibo_pick]);
    int rc = core_amiibo_load(path);
    amiibo_on = rc == 1;
    snprintf(msg, sizeof msg, "%s %s", rc == 1 ? pm_pick(lang, "amiibo:", "아미보:", "amiibo:", "amiibo:") : pm_pick(lang, "amiibo not accepted:", "아미보 인식 실패:", "amiibo 无法识别:", "amiibo 無法識別:"), names[amiibo_pick]);
    dev_notice(msg);
    say("amiibo result %d",rc);
}
