// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
static int media_enabled(void) { return !strcmp(envs("PEEL_REC","0"),"1"); }
static void media_draw(struct tool_view *t,int lang) {
    const char *off=TXT("Off","끔","关","關"),*on=TXT("On","켬","开","開");
    const char *names[]={TXT("Allow recording","녹화 허용","允许录制","允許錄影"),
        rec.on?TXT("Stop recording","녹화 중지","停止录制","停止錄影"):
               TXT("Start recording","녹화 시작","开始录制","開始錄影"),
        TXT("Camera image","카메라 이미지","相机图片","相機圖片"),
        "amiibo"};
    const char *next=TXT("Next","다음","下一项","下一項");
    const char *values[]={media_enabled()?on:off,rec.on||media_enabled()?"A":"-",
        core_camera_image?next:"-",core_amiibo_load?next:"-"};
    for(int i=0;i<4;i++) tool_row(68+55*i,t->row==i,names[i],values[i]);
    const char *help=t->row<2?
        TXT("Enable for this session, then start or stop here. AVI files go to /data/recordings.",
            "이번 게임에서 녹화를 허용한 뒤 이곳에서 시작하거나 중지하세요. AVI는 /data/recordings 에 저장됩니다.",
            "本次游戏允许录制后可在此开始或停止。AVI 保存到 /data/recordings。",
            "本次遊戲允許錄影後可在此開始或停止。AVI 儲存到 /data/recordings。"):
        t->row==2?
        TXT("F + L2 cycles PNG files in /data/peel/camera. After the last image the camera turns off.",
            "F + L2로 /data/peel/camera 의 PNG를 순서대로 선택합니다. 마지막 사진 다음에는 꺼집니다.",
            "F + L2 切换 /data/peel/camera 中的 PNG。最后一张之后关闭。",
            "F + L2 切換 /data/peel/camera 中的 PNG。最後一張之後關閉。"):
        TXT("F + B cycles your .bin files in /data/peel/amiibo when a game requests a tag.",
            "게임이 태그를 요청하면 F + B로 /data/peel/amiibo 의 .bin 파일을 선택합니다.",
            "游戏请求时按 F + B 选择 /data/peel/amiibo 中的 .bin 文件。",
            "遊戲請求時按 F + B 選擇 /data/peel/amiibo 中的 .bin 檔案。");
    if((t->row==2 && !core_camera_image) || (t->row==3 && !core_amiibo_load))
        help=TXT("Requires a newer core.","새 코어가 필요합니다.","需要更新核心。","需要更新核心。");
    pm_box(22,305,596,114,12,PM_PANEL,255,0,0);
    pm_para(42,320,556,17,26,3,PM_DIM,help);
}
static int media_action(int row,unsigned down) {
    if(!row) {
        int enable=!media_enabled();
        if(setenv("PEEL_REC",enable?"1":"0",1)) return 0;
        if(!enable && rec.on) { rec_req=1;return 1; }
        return 0;
    }
    if(!(down&256)) return 0;
    if(row==1 && (rec.on || media_enabled())) rec_req=1;
    else if(row==2 && core_camera_image) dev_req=1;
    else if(row==3 && core_amiibo_load) dev_req=2;
    else return 0;
    return 1;
}
