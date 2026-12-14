// SPDX-License-Identifier: GPL-3.0-or-later
// Included by View. Both screens use the library's 640 x 480 logical layout.
void software(const Labels& words,const Updates& u) {
    resetTitles(-1);
    motion={};
    for (auto& p:panels) std::fill(p.begin(),p.end(),ui(ink));
    auto tr=[&](peel::Text t){return t.get(words.lang);};
    const char* title=tr({"Software update","소프트웨어 업데이트","软件更新","軟體更新"});
    const char* choices[]={
        tr({"Check for updates","업데이트 확인","检查更新","檢查更新"}),
        tr({"Check on startup","시작할 때 확인","启动时检查","啟動時檢查"}),
        tr({"Include pre-releases","프리릴리즈 포함","包括预发布版","包括預發佈版"}),
        tr({"Download and install","다운로드 및 설치","下载并安装","下載並安裝"}),
        tr({"Restore previous version","이전 버전 복구","恢复上一版本","還原上一版本"})
    };
    const char* status=tr({"Ready to check","업데이트를 확인하세요","准备检查","準備檢查"});
    switch(u.state) {
    case Updates::Checking: status=tr({"Checking GitHub…","GitHub 확인 중…","正在检查…","正在檢查…"}); break;
    case Updates::Latest: status=tr({"No newer version","새 버전이 없습니다","没有新版本","沒有新版本"}); break;
    case Updates::Available: status=tr({"Update available","새 버전이 있습니다","发现新版本","發現新版本"}); break;
    case Updates::Download: status=tr({"Downloading…","다운로드 중…","正在下载…","正在下載…"}); break;
    case Updates::Verify: status=tr({"Verifying files…","파일 검증 중…","正在验证…","正在驗證…"}); break;
    case Updates::Install: case Updates::Restart: status=tr({"Installing…","설치 중…","正在安装…","正在安裝…"}); break;
    case Updates::Error:
        status=u.error=="network"?tr({"Check Wi-Fi and try again","Wi-Fi 연결을 확인하세요","请检查网络","請檢查網路"}):
            u.error=="space"?tr({"Not enough storage","저장 공간이 부족합니다","空间不足","空間不足"}):
            u.error=="storage"?tr({"Check the SD card","SD 카드를 확인하세요","请检查存储卡","請檢查記憶卡"}):
            u.error=="changed"?tr({"Release changed. Check again.","배포 파일이 바뀌었습니다. 다시 확인하세요","请重新检查版本","請重新檢查版本"}):
            u.error=="busy"?tr({"Reopen Peel to retry","Peel을 다시 실행하세요","请重新打开 Peel","請重新開啟 Peel"}):
            tr({"Verification failed","파일 검증에 실패했습니다","验证失败","驗證失敗"});
        break;
    default: break;
    }
    const bool available=u.state==Updates::Available;
    const bool restore=u.row==4;
    const char* note=tr({"Your saves and settings stay on the card.","세이브와 설정은 그대로 유지됩니다.","保留存档和设置。","保留存檔與設定。"});
    if (u.busy()) note=tr({"Keep the device powered on.","완료될 때까지 전원을 끄지 마세요.","请勿关机。","請勿關機。"});
    else if (u.confirm) {
        status=restore?tr({"Restore and restart?","이전 버전으로 복구할까요?","恢复并重新启动？","還原並重新啟動？"}):
                       tr({"Install and restart?","설치 후 다시 시작할까요?","安装并重启？","安裝並重新啟動？"});
        note=restore && u.previous=="v0.1.3"?
            tr({"v0.1.3 requires manual updates.","v0.1.3에서는 직접 업데이트해야 합니다.","v0.1.3 需手动更新。","v0.1.3 需手動更新。"}):
            tr({"Press A again to confirm. B cancels.","A를 다시 누르면 진행하고 B로 취소합니다.","再次按 A 确认，按 B 取消。","再次按 A 確認，按 B 取消。"});
    } else if (u.row==2)
        note=tr({"Pre-releases may contain experimental features.","프리릴리즈에는 실험 기능이 포함될 수 있습니다.","预发布版可能包含实验性功能。","預發佈版可能包含實驗性功能。"});
    else if (u.row==1)
        note=tr({"Startup only checks. You decide when to install.","시작 시에는 새 버전만 확인하고 설치는 직접 선택합니다.","启动时仅检查，安装需确认。","啟動時僅檢查，安裝需確認。"});
    header(0);
    box(0,22,84,596,288,20,0x202126);
    uint32_t accent=u.state==Updates::Error?0xff8270:gold;
    label(0,title,0,109,18,muted,550,true);
    label(0,status,0,153,27,accent,562,true);
    if (u.state==Updates::Download) {
        box(0,73,216,494,8,4,0x40424c);
        if (u.percent>0) box(0,73,216,494*u.percent/100,8,4,gold);
        label(0,std::to_string(u.percent)+"%",0,256,27,paper,460,true);
    } else {
        box(0,319,220,2,93,1,0x393a44);
        textAt(0,tr({"Installed","설치된 버전","当前版本","目前版本"}),40,230,17,muted,265,1);
        textAt(0,u.current,40,267,25,paper,265,1);
        textAt(0,restore?tr({"Backup","백업 버전","备份","備份"}):tr({"Latest release","최신 버전","最新版本","最新版本"}),335,230,17,muted,265,1);
        string tag=restore?u.previous:u.latest;
        textAt(0,tag.empty()?"—":tag,335,267,25,accent,265,1);
    }
    label(0,note,0,407,17,paper,606,true);
    mark(1,24,24,22,MARK_CUBE,gold);
    textAt(1,title,58,21,21,paper,400);
    textAt(1,"GitHub",455,24,16,muted,155,2);
    const char* on=tr({"On","켬","开","開"});
    const char* off=tr({"Off","끔","关","關"});
    char size[32]="";
    if (!u.bytes.empty()) snprintf(size,sizeof size,"%.1f MiB",std::atof(u.bytes.c_str())/1048576);
    for (int i=0;i<5;++i) {
        bool active=i==u.row, disabled=(i==3 && !available)||(i==4 && u.previous.empty());
        int y=72+i*65;
        box(1,22,y,596,56,13,active?gold:0x272831);
        textAt(1,choices[i],42,y+16,19,active?ink:disabled?muted:paper,382);
        string value=i==0?"GitHub":i==1?(u.startup?on:off):i==2?(u.previews?on:off):
                     disabled?"—":i==3?size:u.previous;
        textAt(1,value,422,y+17,17,active?ink:disabled?muted:gold,172,2);
    }
    if (!u.busy()) {
        cardButton(22,415,178,51,"B",u.confirm?tr({"Cancel","취소","取消","取消"}):tr({"Back","뒤로","返回","返回"}));
        if (u.worker<0 && !(u.row==3 && !available) && !(restore && u.previous.empty()))
            cardButton(430,415,188,51,"A",u.confirm?tr({"Confirm","확인","确认","確認"}):tr({"Select","선택","选择","選擇"}),true);
    }
}
