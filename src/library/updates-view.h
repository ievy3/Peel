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
        tr(channel_text::row),
        tr({"Download and install","다운로드 및 설치","下载并安装","下載並安裝"}),
        tr({"Restore previous version","이전 버전 복구","恢复上一版本","還原上一版本"})
    };
    const char* status=tr({"Ready to check","업데이트를 확인하세요","准备检查","準備檢查"});
    switch(u.state) {
    case Updates::Checking: status=tr({"Checking GitHub…","GitHub 확인 중…","正在检查…","正在檢查…"}); break;
    case Updates::Latest:
        // Not an error and not a reason to change channel: say what the channel has.
        status=!u.previews && u.reason=="none"?tr(channel_text::noStable):
               !u.previews && u.reason=="older"?tr(channel_text::noNewerStable):
               tr({"No newer version","새 버전이 없습니다","没有新版本","沒有新版本"});
        break;
    case Updates::Available: status=tr({"Update available","새 버전이 있습니다","发现新版本","發現新版本"}); break;
    case Updates::Download: status=tr({"Downloading…","다운로드 중…","正在下载…","正在下載…"}); break;
    case Updates::Verify: status=tr({"Verifying files…","파일 검증 중…","正在验证…","正在驗證…"}); break;
    case Updates::Install: case Updates::Restart: status=tr({"Installing…","설치 중…","正在安装…","正在安裝…"}); break;
    case Updates::Error:
        status=u.error=="unavailable"?tr(channel_text::unavailable):
            u.error=="unsigned"?tr(channel_text::unsignedZip):
            u.error=="signature"?tr(channel_text::badSignature):
            u.error=="crypto"?tr(channel_text::noCrypto):
            u.error=="network"?tr({"Check Wi-Fi and try again","Wi-Fi 연결을 확인하세요","请检查网络","請檢查網路"}):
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
            restore && !u.previousVerifies?tr(channel_text::oldBackup):
            tr({"Press A again to confirm. B cancels.","A를 다시 누르면 진행하고 B로 취소합니다.","再次按 A 确认，按 B 取消。","再次按 A 確認，按 B 取消。"});
    } else if (u.state==Updates::Error && u.error=="unavailable" && !restore)
        note=tr(channel_text::retry);
    else if (u.state==Updates::Error && u.error=="unsigned" && !restore)
        note=tr(channel_text::unsignedNote);
    else if (u.state==Updates::Error && u.error=="signature" && !restore)
        note=tr(channel_text::badSignatureNote);
    else if (u.state==Updates::Error && u.error=="crypto" && !restore)
        note=tr(channel_text::noCryptoNote);
    else if (u.row==2)
        note=nullptr;  // Two lines below explain both channels.
    else if (u.row==1)
        note=tr({"Startup only checks. You decide when to install.","시작 시에는 새 버전만 확인하고 설치는 직접 선택합니다.","启动时仅检查，安装需确认。","啟動時僅檢查，安裝需確認。"});
    else if (u.state==Updates::Latest && !u.previews && u.reason=="none")
        note=tr(channel_text::noStableNote);
    else if (u.state==Updates::Latest && !u.previews && u.reason=="older")
        note=tr(channel_text::keepNote);
    int rows=5;
    peel::Text newest=u.previews?channel_text::latestBeta:channel_text::latestStable;
#ifdef PEEL_UPDATE_PAGE // the browser and the system's own installer do the rest
    rows=2;
    newest={"Latest version","최신 버전","最新版本","最新版本"};
    if (available) choices[0]=tr({"Download in the browser","브라우저에서 받기","在浏览器中下载","在瀏覽器中下載"});
    if (u.state==Updates::Error)
        status=u.error=="storage"?tr({"Could not save the setting","설정을 저장하지 못했습니다","无法保存设置","無法儲存設定"}):
            u.error=="limit"?tr({"GitHub is busy. Try again later","잠시 후 다시 확인해 주세요","GitHub 繁忙，请稍后再试","GitHub 忙碌，請稍後再試"}):
            tr({"Check the internet connection","인터넷 연결을 확인하세요","请检查网络连接","請檢查網路連線"});
    note=u.row==1?tr({"Asks GitHub once at each start. Nothing is installed.","앱을 켤 때 GitHub에 한 번 확인합니다. 설치는 하지 않습니다.","每次启动时向 GitHub 查询一次，不会安装。","每次啟動時向 GitHub 查詢一次，不會安裝。"}):PEEL_UPDATE_PAGE;
#endif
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
        textAt(0,restore?tr({"Backup","백업 버전","备份","備份"}):tr(newest),335,230,17,muted,265,1);
        string tag=restore?u.previous:u.latest;
        textAt(0,tag.empty()?"—":tag,335,267,25,accent,265,1);
    }
    if (note) label(0,note,0,407,17,paper,606,true);
    else {
        label(0,tr(channel_text::aboutStable),0,392,17,u.previews?paper:gold,606,true);
        label(0,tr(channel_text::aboutBeta),0,420,17,u.previews?gold:paper,606,true);
    }
    mark(1,24,24,22,MARK_UPDATE,gold);
    rowText(1,title,58,13,44,21,paper,400);
    rowText(1,"GitHub",461,13,44,16,muted,155,2);
    const char* on=tr({"On","켬","开","開"});
    const char* off=tr({"Off","끔","关","關"});
    char size[32]="";
    if (!u.bytes.empty()) snprintf(size,sizeof size,"%.1f MiB",std::atof(u.bytes.c_str())/1048576);
#ifdef PEEL_UPDATE_PAGE
    {
        const char* steps[]={
            tr({"Download the new APK from GitHub.","GitHub에서 새 APK를 받으세요.","从 GitHub 下载新 APK。","從 GitHub 下載新 APK。"}),
            tr({"Open it to install over this version.","받은 파일을 열어 그대로 덮어 설치하세요.","打开文件直接覆盖安装。","開啟檔案直接覆蓋安裝。"}),
            tr({"Do not uninstall Peel first.","먼저 Peel을 삭제하지 마세요.","请勿先卸载 Peel。","請勿先解除安裝 Peel。"})};
        for (int i=0;i<3;++i) {
            rowText(1,std::to_string(i+1),40,222+i*56,50,20,gold,40);
            rowText(1,steps[i],72,222+i*56,50,17,paper,530);
        }
    }
#endif
    for (int i=0;i<rows;++i) {
        bool active=i==u.row, disabled=(i==3 && !available)||(i==4 && u.previous.empty());
        int y=72+i*65;
        box(1,22,y,596,56,13,active?gold:0x272831);
        static constexpr int actions[]={MARK_FIND,MARK_POWER,MARK_PREVIEW,MARK_DOWNLOAD,MARK_UNDO};
        mark(1,39,y+17,22,actions[rows==2 && !i && available?3:i],active?ink:disabled?muted:gold);
        rowText(1,choices[i],72,y,56,19,active?ink:disabled?muted:paper,343);
        string value=i==0?(rows==2 && available?size:"GitHub"):i==1?(u.startup?on:off):i==2?tr(u.previews?channel_text::beta:channel_text::stable):
                     disabled?"—":i==3?size:u.previous;
        rowText(1,value,422,y,56,17,active?ink:disabled?muted:gold,172,2);
    }
    if (!u.busy()) {
        cardButton(22,415,124,51,"B",u.confirm?tr({"Cancel","취소","取消","取消"}):tr({"Back","뒤로","返回","返回"}));
        if (u.canRead()) cardButton(154,415,166,51,"X",tr({"What's new","변경 사항","更新说明","更新說明"}));
        if (u.canPreview()) cardButton(328,415,148,51,"Y",tr({"Preview","미리보기","预览","預覽"}));
        if (u.worker<0 && !(u.row==3 && !available) && !(restore && u.previous.empty()))
            cardButton(484,415,134,51,"A",u.confirm?tr({"Confirm","확인","确认","確認"}):tr({"Select","선택","选择","選擇"}),true);
    }
}

// Included by View. Keep the update actions outside the read-only notes screen.
void whatsNew(const Labels& words,const Updates& u) {
    resetTitles(-1);
    motion={};
    for (auto& p:panels) std::fill(p.begin(),p.end(),ui(ink));
    auto tr=[&](peel::Text t){return t.get(words.lang);};
    const auto& notes=u.notes();
    const bool preview=u.notesPage==Updates::Preview;
    const int count=int(notes.items.size());
    const int lang=words.lang;
    auto category=[&](const string& kind){
        if (kind=="new") return tr({"New","신규","新增","新增"});
        if (kind=="fix") return tr({"Fix","수정","修复","修正"});
        if (kind=="ui") return tr({"UI","화면","界面","介面"});
        return tr({"Change","변경","调整","變更"});
    };
    auto icon=[](const string& kind) {
        return kind=="new"?MARK_SPARK:kind=="fix"?MARK_CHECK:kind=="ui"?MARK_LAYOUT:MARK_SLIDERS;
    };
    auto tint=[&](const string& kind) {
        if (light) return kind=="new"?0x00654fu:kind=="fix"?0x00659au:kind=="ui"?muted:gold;
        return kind=="new"?0x79dfc2u:kind=="fix"?0x7fd1ffu:kind=="ui"?0xc6c4ceu:gold;
    };
    header(0);
    box(0,22,84,596,303,20,0x202126);
    mark(1,24,25,23,MARK_NOTES,gold);
    rowText(1,preview?tr({"Update preview","업데이트 미리보기","更新预览","更新預覽"}):
        tr({"What's new","업데이트 노트","更新说明","更新說明"}),60,14,45,23,paper,340);
    rowText(1,preview?u.latest:u.current,403,14,45,17,gold,213,2);
    if (count) {
        const auto& item=notes.items[notes.selected];
        const auto accent=tint(item.kind);
        mark(0,49,112,24,icon(item.kind),accent);
        rowText(0,category(item.kind),85,103,40,18,accent,220);
        rowText(0,std::to_string(notes.selected+1)+" / "+std::to_string(count),403,103,40,17,muted,184,2);
        textAt(0,item.title[lang],48,158,26,paper,544);
        box(0,48,211,544,2,1,0x393a44);
        rnds::TextStyle style{font,float(px(19))};
        char lines[4][HELP_BYTES];
        int n=help_wrap(item.detail[lang].c_str(),px(544),lines,4,[](const char* s,void* data){
            auto& st=*static_cast<rnds::TextStyle*>(data);
            return int(std::ceil(rnds::layoutLine(rnds::utf8to32(s),st).width));
        },&style);
        for(int i=0;i<n;i++)textAt(0,lines[i],48,236+i*32,19,paper,545);
        textAt(0,preview?tr({"Preview only. Install from Updates.","미리보기입니다. 설치는 업데이트 메뉴에서 진행하세요.","仅供预览。请从更新菜单安装。","僅供預覽。請從更新選單安裝。"}):
            tr({"Read again in System  /  Updates  /  X","시스템  /  업데이트  /  X로 다시 보기","在系统  /  更新中按 X 再次查看","在系統  /  更新中按 X 再次查看"}),22,421,16,muted,596,1);
        for (int i=notes.first();i<std::min(count,notes.first()+ReleaseNotes::pageSize);i++) {
            const auto& e=notes.items[i];
            bool active=i==notes.selected;
            int y=ReleaseNotes::top+(i-notes.first())*ReleaseNotes::pitch;
            box(1,22,y,596,ReleaseNotes::height,14,active?gold:0x272831);
            mark(1,42,y+(ReleaseNotes::height-24)/2,24,icon(e.kind),active?ink:tint(e.kind));
            rowText(1,e.title[lang],83,y,ReleaseNotes::height,19,active?ink:paper,406);
            rowText(1,category(e.kind),495,y,ReleaseNotes::height,16,active?ink:tint(e.kind),100,2);
        }
    } else {
        const char* hint=u.fetchingNotes?tr({"Loading preview…","미리보기를 불러오는 중…","正在加载预览…","正在載入預覽…"}):
            tr({"Preview unavailable","미리보기를 불러올 수 없습니다","无法预览","無法預覽"});
        textAt(0,hint,32,213,23,gold,576,1);
        textAt(1,hint,32,213,19,muted,576,1);
    }
    cardButton(22,415,132,51,"B",tr({"Back","뒤로","返回","返回"}));
    if(count>ReleaseNotes::pageSize) {
        cardButton(166,415,133,51,"←",tr({"Prev","이전","上一页","上一頁"}));
        cardButton(311,415,133,51,"→",tr({"Next","다음","下一页","下一頁"}));
    } else if (count) rowText(1,tr({"Up / Down   Details","위 / 아래   자세히 보기","上下选择查看详情","上下選擇查看詳情"}),162,415,51,16,muted,286,1);
    cardButton(456,415,162,51,"A",tr({"Done","확인","完成","完成"}),true);
}
