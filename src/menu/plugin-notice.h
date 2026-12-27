// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// Runtime-only ABI. Keep the r29 build and both r30 variants loadable.
struct plugin_report_v1 {
    uint32_t size,version;
    uint64_t title_id;
    uint32_t state,reason,active,matches,plugin_version,targets;
    char name[64],author[64],path[256];
};
_Static_assert(sizeof(struct plugin_report_v1)==424,"3GX status ABI");
static int (*plugin_status)(struct plugin_report_v1*);
static int plugin_read(struct plugin_report_v1 *r) {
    *r=(struct plugin_report_v1){.size=sizeof *r};
    return plugin_status && !plugin_status(r) && r->version==1 && r->size>=32;
}
static const char *plugin_message(unsigned reason,int lang) {
    switch(reason) {
    case 0:return pm_pick(lang,"3GX loaded","3GX 로드 완료","3GX 已加载","3GX 已載入");
    case 1:return pm_pick(lang,"3GX: file missing","3GX 파일 없음","3GX 文件不存在","找不到 3GX 檔案");
    case 2:case 11:return pm_pick(lang,"3GX: invalid path","3GX 경로 오류","3GX 路径无效","3GX 路徑無效");
    case 3:return pm_pick(lang,"3GX: read failed","3GX 읽기 실패","3GX 读取失败","3GX 讀取失敗");
    case 4:return pm_pick(lang,"3GX: too large","3GX 크기 초과","3GX 文件过大","3GX 檔案過大");
    case 5:return pm_pick(lang,"3GX: unsupported format","3GX 형식 미지원","3GX 格式不支持","3GX 格式不支援");
    case 6:return pm_pick(lang,"3GX: console only","3GX 실기 전용","3GX 仅限实机","3GX 僅限實機");
    case 7:return pm_pick(lang,"3GX: wrong title","3GX 타이틀 불일치","3GX 游戏不匹配","3GX 遊戲不符");
    case 8:return pm_pick(lang,"3GX: damaged file","3GX 파일 손상","3GX 文件损坏","3GX 檔案損壞");
    case 9:return pm_pick(lang,"3GX: missing loader","3GX 로더 없음","3GX 缺少加载器","3GX 缺少載入器");
    case 10:return pm_pick(lang,"3GX: low memory","3GX 메모리 부족","3GX 内存不足","3GX 記憶體不足");
    case 12:return pm_pick(lang,"3GX: no homebrew support","3GX 홈브루 미지원","3GX 不支持自制软件","3GX 不支援自製軟體");
    case 13:return pm_pick(lang,"3GX: checksum failed","3GX 검사 실패","3GX 校验失败","3GX 驗證失敗");
    case 14:return pm_pick(lang,"Core lacks 3GX support","이 코어는 3GX 미지원","当前核心不支持 3GX","此核心不支援 3GX");
    case 15:return pm_pick(lang,"State 3GX active until restart","재시작까지 스테이트의 3GX 사용","重启前使用存档内的 3GX","重啟前使用存檔內的 3GX");
    case 17:return pm_pick(lang,"Restart to apply 3GX","재시작 후 3GX 적용","重启后应用 3GX","重啟後套用 3GX");
    default:return pm_pick(lang,"3GX not loaded","3GX 로드 실패","未加载 3GX","未載入 3GX");
    }
}
static unsigned plugin_start_status(void) {
    if(getenv("PEEL_PLUGIN_MISSING"))return 1;
    if(!*envs("PEEL_3GX",""))return 0;
    struct plugin_report_v1 r;
    if(!plugin_read(&r))return 14;
    return r.state==2?0:r.state==3 && r.reason?r.reason:16;
}
static int plugin_rejected(long frame,unsigned first_status) {
    return first_status==13 || (frame>0 && frame%15==0 && plugin_start_status()==13);
}
static int plugin_state_notice(void) {
    struct plugin_report_v1 r;
    if(!plugin_read(&r))return 0;
    if(r.active)return r.matches?0:15;
    return r.state==2?17:0;
}
