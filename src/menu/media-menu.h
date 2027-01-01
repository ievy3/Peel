#include "../include/peel_paths.h"
// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
static int media_enabled(void) { return !strcmp(envs("PEEL_REC","0"),"1"); }
enum media_reason { MEDIA_OK, MEDIA_PERMISSION, MEDIA_CORE, MEDIA_NO_IMAGE, MEDIA_NO_TAG, MEDIA_WAIT };
static int media_reason_for(int row) {
#ifdef PEEL_NO_RECORDING
    if(row<2)return MEDIA_CORE;     // shown as "Unsupported"
#endif
    if(row==1 && !rec.on && !media_enabled())return MEDIA_PERMISSION;
    if(row<2)return MEDIA_OK;
    if(row==2 && !core_camera_image)return MEDIA_CORE;
    if(row==3 && (!core_amiibo_load || !core_amiibo_waiting || !core_amiibo_remove))return MEDIA_CORE;
    if((row==2 && cam_pick>=0) || (row==3 && amiibo_on))return MEDIA_OK;
    if(row==3 && !core_amiibo_waiting())return MEDIA_WAIT;
    char files[DEV_MAX][DEV_NAME];
    if(row==2)return dev_list(envs("PEEL_CAMERA_DIR",PEEL_DATA_ROOT "/camera"),".png",files)?MEDIA_OK:MEDIA_NO_IMAGE;
    return dev_list(envs("PEEL_AMIIBO_DIR",PEEL_DATA_ROOT "/amiibo"),".bin",files)?MEDIA_OK:MEDIA_NO_TAG;
}
static void media_draw(struct tool_view *t,int lang) {
    const char *off=TXT("Off","끔","关","關"),*on=TXT("On","켬","开","開");
    const char *names[]={TXT("Allow recording","녹화 허용","允许录制","允許錄影"),
        rec.on?TXT("Stop recording","녹화 중지","停止录制","停止錄影"):
               TXT("Start recording","녹화 시작","开始录制","開始錄影"),
        TXT("Camera image","카메라 이미지","相机图片","相機圖片"),
        "amiibo"};
    const char *next=TXT("Next","다음","下一项","下一項");
    const char *values[]={media_enabled()?on:off,rec.on?TXT("Stop","중지","停止","停止"):TXT("Start","시작","开始","開始"),
        cam_pick<0?TXT("Choose","선택","选择","選擇"):next,
        amiibo_on && core_amiibo_waiting && !core_amiibo_waiting()?TXT("Remove","제거","移除","移除"):next};
    const int icons[]={MARK_VIDEO,MARK_RECORD,MARK_CAMERA,MARK_TAG};
    const char *status[]={"",TXT("Off","허용 필요","未开启","未開啟"),TXT("Unsupported","미지원","不支持","不支援"),
        TXT("No PNG","PNG 없음","无 PNG","無 PNG"),TXT("No BIN","BIN 없음","无 BIN","無 BIN"),
        TXT("Waiting","요청 대기","等待请求","等待請求")};
    int reason=0;
    for(int i=0;i<4;i++) {
        int why=media_reason_for(i);
        if(t->row==i)reason=why;
        tool_row(68+55*i,t->row==i,icons[i],names[i],why?status[why]:values[i],!i,why);
    }
    const char *help=t->row<2?
        TXT("Enable for this session, then start or stop here. AVI files go to /data/recordings.",
            "이번 게임에서 녹화를 허용한 뒤 이곳에서 시작하거나 중지하세요. AVI는 /data/recordings 에 저장됩니다.",
            "本次游戏允许录制后可在此开始或停止。AVI 保存到 /data/recordings。",
            "本次遊戲允許錄影後可在此開始或停止。AVI 儲存到 /data/recordings。"):
        t->row==2?
#ifdef PEEL_CAMERA_FILE
        TXT("F + ZL cycles PNG files in " PEEL_DATA_ROOT "/camera. After the last image the camera turns off.",
            "F + ZL로 " PEEL_DATA_ROOT "/camera 의 PNG를 순서대로 선택합니다. 마지막 사진 다음에는 꺼집니다.",
            "F + ZL 切换 " PEEL_DATA_ROOT "/camera 中的 PNG。最后一张之后关闭。",
            "F + ZL 切換 " PEEL_DATA_ROOT "/camera 中的 PNG。最後一張之後關閉。"):
#else
        TXT("F + L2 cycles PNG files in " PEEL_DATA_ROOT "/camera. After the last image the camera turns off.",
            "F + L2로 " PEEL_DATA_ROOT "/camera 의 PNG를 순서대로 선택합니다. 마지막 사진 다음에는 꺼집니다.",
            "F + L2 切换 " PEEL_DATA_ROOT "/camera 中的 PNG。最后一张之后关闭。",
            "F + L2 切換 " PEEL_DATA_ROOT "/camera 中的 PNG。最後一張之後關閉。"):
#endif
        TXT("F + B cycles your .bin files in " PEEL_DATA_ROOT "/amiibo when a game requests a tag.",
            "게임이 태그를 요청하면 F + B로 " PEEL_DATA_ROOT "/amiibo 의 .bin 파일을 선택합니다.",
            "游戏请求时按 F + B 选择 " PEEL_DATA_ROOT "/amiibo 中的 .bin 文件。",
            "遊戲請求時按 F + B 選擇 " PEEL_DATA_ROOT "/amiibo 中的 .bin 檔案。");
    if(reason==MEDIA_PERMISSION)help=TXT("Turn on Allow recording above to start capturing this session.",
        "위에서 녹화 허용을 켜면 이번 게임을 녹화할 수 있습니다.","请先开启上方的允许录制。","請先開啟上方的允許錄影。");
    if(reason==MEDIA_WAIT)help=TXT("Open the amiibo reader in the game first, then press F + B.",
        "게임에서 amiibo 읽기 화면을 연 다음 F + B를 누르세요.","请先在游戏中打开 amiibo 读取界面，再按 F + B。","請先在遊戲中開啟 amiibo 讀取畫面，再按 F + B。");
    if(reason==MEDIA_NO_IMAGE || reason==MEDIA_NO_TAG)help=reason==MEDIA_NO_IMAGE?
#ifdef PEEL_CAMERA_FILE
        TXT("Close this menu, press SCREEN and choose a picture for the 3DS camera.",
            "이 메뉴를 닫고 화면 버튼을 누른 뒤 3DS 카메라용 사진을 고르세요.",
            "关闭此菜单，按 SCREEN，然后选择 3DS 相机图片。","關閉此選單，按 SCREEN，然後選擇 3DS 相機圖片。"):
#else
        TXT("Add a PNG image to " PEEL_DATA_ROOT "/camera and reopen Media.",PEEL_DATA_ROOT "/camera 폴더에 PNG 파일을 넣고 미디어를 다시 여세요.",
            "请将 PNG 图片放入 " PEEL_DATA_ROOT "/camera，再打开媒体。","請將 PNG 圖片放入 " PEEL_DATA_ROOT "/camera，再開啟媒體。"):
#endif
        TXT("Add your .bin files to " PEEL_DATA_ROOT "/amiibo and reopen Media.",PEEL_DATA_ROOT "/amiibo 폴더에 .bin 파일을 넣고 미디어를 다시 여세요.",
            "请将 .bin 文件放入 " PEEL_DATA_ROOT "/amiibo，再打开媒体。","請將 .bin 檔案放入 " PEEL_DATA_ROOT "/amiibo，再開啟媒體。");
    if(reason==MEDIA_CORE && t->row<2)help=TXT("Recording is not available on this device.","이 기기에서는 녹화할 수 없습니다.",
        "此设备不支持录制。","此裝置不支援錄影。");
    else if(reason==MEDIA_CORE)help=TXT("Requires a newer core.","새 코어가 필요합니다.","需要更新核心。","需要更新核心。");
    t->blocked=reason!=MEDIA_OK;
    tool_help(reason?status[reason]:names[t->row],help,t->blocked);
}
static int media_action(int row,unsigned down) {
    if(!row) {
        if(media_reason_for(0)!=MEDIA_OK)return 0;
        int enable=!media_enabled();
        if(setenv("PEEL_REC",enable?"1":"0",1)) return 0;
        if(!enable && rec.on) { rec_req=1;return 1; }
        return 0;
    }
    if(!(down&256) || media_reason_for(row)!=MEDIA_OK) return 0;
    if(row==1 && (rec.on || media_enabled())) rec_req=1;
    else if(row==2 && core_camera_image) dev_req=1;
    else if(row==3 && core_amiibo_load) dev_req=2;
    else return 0;
    return 1;
}
