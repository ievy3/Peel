// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Automatic saves can fail when nobody sees the result: while the device powers
// off, just before a low-memory exit, or on a full card. A small record per game
// is written before each one and removed once it is complete. The next launch
// reports what is left. A record still marked "begin" was cut short.
struct save_status { char state; int code; };
enum { SAVE_SKIP_MEMORY = 100, SAVE_SKIP_OTHER = 101, SAVE_SLEEP_SLOW = 102 };
// A power-off after sleep leaves eight seconds. From here on the card is too slow for it.
enum { SLEEP_SAVE_SLOW_SECONDS = 5 };

static int save_status_path(char *path,size_t size,int make) {
    const char *key=slots_ready?strrchr(slots.item[0].path,'/'):NULL;
    if(!key || !key[1])return 0;
    if(make) {
        mkdir(PEEL_DATA_ROOT "/states",0755);
        mkdir(PEEL_SLOT_ROOT,0755);
        mkdir(PEEL_SLOT_ROOT "/status",0755);
    }
    int n=snprintf(path,size,PEEL_SLOT_ROOT "/status%s.txt",key);
    return n>0 && (size_t)n<size;
}
static void save_status_write(char state,int code) {
    char path[320];
    if(!save_status_path(path,sizeof path,1))return;
    FILE *f=fopen(path,"w");
    if(!f)return;
    fprintf(f,"1 %c %d\n",state,code);
    fclose(f);
}
static void save_status_begin(int sleep) { save_status_write('b',sleep?SAVE_SLEEP_SLOW:0); }
static void save_status_end(int rc) {
    char path[320];
    if(rc)save_status_write('f',rc);
    else if(save_status_path(path,sizeof path,0))unlink(path);
}
// Takes the record, so each failure is reported once.
static int save_status_take(struct save_status *s) {
    char path[320];
    if(!save_status_path(path,sizeof path,0))return 0;
    FILE *f=fopen(path,"r");
    if(!f)return 0;
    int version=0;
    int ok=fscanf(f,"%d %c %d",&version,&s->state,&s->code)==3 && version==1 &&
           (s->state=='b' || s->state=='f');
    fclose(f);
    unlink(path);
    return ok;
}
static const char *save_status_text(struct save_status s,int lang) {
    if(s.code==SAVE_SLEEP_SLOW)return s.state=='b'?
        pm_pick(lang,"Sleep save ran out of time. Use a faster SD card","절전 저장 시간 초과 · 빠른 SD카드를 사용하세요",
            "休眠保存超时，请使用更快的 SD 卡","休眠儲存逾時，請使用更快的 SD 卡"):
        pm_pick(lang,"Sleep save was slow. Use a faster SD card","절전 저장이 느립니다 · 빠른 SD카드를 사용하세요",
            "休眠保存较慢，请使用更快的 SD 卡","休眠儲存較慢，請使用更快的 SD 卡");
    if(s.state=='b')return pm_pick(lang,"Last auto-save was interrupted","지난 자동 저장이 중간에 끊겼습니다",
        "上次自动保存被中断","上次自動儲存被中斷");
    if(s.code==SAVE_SKIP_MEMORY)return pm_pick(lang,"Last auto-save skipped: low memory","지난 자동 저장 건너뜀: 메모리 부족",
        "上次自动保存已跳过：内存不足","上次自動儲存已略過：記憶體不足");
    if(s.code==4)return pm_pick(lang,"Last auto-save failed: check free space","지난 자동 저장 실패: 저장 공간 확인",
        "上次自动保存失败：请检查剩余空间","上次自動儲存失敗：請檢查剩餘空間");
    return pm_pick(lang,"Last auto-save failed","지난 자동 저장 실패","上次自动保存失败","上次自動儲存失敗");
}
// The newest automatic state that can still be loaded, in any scale mode.
static void save_status_latest(char *text,size_t size,int lang) {
    struct slot_info best={0};
    for(unsigned mode=0;mode<3;mode++)for(int kind=1;kind<=2;kind++) {
        struct slot_info s;
        if(slot_extra_info(&s,&slots,mode,kind) && s.bytes &&
           (!best.bytes || s.when>best.when || (s.when==best.when && s.ns>best.ns)))best=s;
    }
    if(best.bytes)snprintf(text,size,"%s  %s",
        pm_pick(lang,"Latest auto-save","가장 최근 자동 저장","最近的自动保存","最近的自動儲存"),best.date);
    else snprintf(text,size,"%s",pm_pick(lang,"No auto-save to load","불러올 자동 저장이 없습니다",
        "没有可读取的自动保存","沒有可讀取的自動儲存"));
}
