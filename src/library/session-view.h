// SPDX-License-Identifier: GPL-3.0-or-later
void renameView(const Labels& words,const Catalog& m) {
    auto tr=[&](peel::Text t){return t.get(words.lang);};
    const auto* v=keyboard_display(words.lang);
    if(!v)return;
    const bool numeric=m.typing==2 || m.typing==4;
    auto titleText=m.typing==4?tr({"Subregion ID","지역 번호","地区编号","地區編號"}):
        m.typing==3?"Mii":m.typing==1?tr({"Console name","본체 이름","主机名称","主機名稱"}):
        m.typing==2?tr({"Play Coins","플레이 코인","游戏币","遊戲幣"}):tr({"Rename game","게임 이름 변경","重命名游戏","重新命名遊戲"});
    for(auto& p:panels)std::fill(p.begin(),p.end(),ui(ink));
    resetTitles(-1);
    textAt(0,titleText,PEEL_EDGE,20,PEEL_HEADING,gold,PEEL_INNER);
    box(0,20,76,600,235,18,0x222328);
    if(m.typing==4) {
        mark(0,272,106,96,MARK_CONSOLE,gold);
        titleBlock(std::to_string(m.mi.region),218,572,PEEL_HEADING);
        textAt(0,tr({"0 to 255","0부터 255까지","0 到 255","0 到 255"}),30,344,19,paper,580,1);
    } else if(m.typing==3) {
        mark(0,272,106,96,MARK_LIBRARY,gold);
        titleBlock(m.prefs.miiOption("default",words.lang),218,572,PEEL_HEADING);
        textAt(0,tr({"Up to 10 characters","최대 10글자","最多 10 个字符","最多 10 個字元"}),30,344,19,paper,580,1);
    } else if(m.typing) {
        const auto& c=m.tools.console;
        mark(0,272,106,96,m.typing==1?MARK_CONSOLE:MARK_COIN,gold);
        titleBlock(m.typing==1?c.name:std::to_string(c.coins),218,572,PEEL_HEADING);
        textAt(0,m.typing==1?tr({"Up to 10 characters","최대 10글자","最多 10 个字符","最多 10 個字元"}):
            tr({"0 to 300","0부터 300까지","0 到 300","0 到 300"}),30,344,19,paper,580,1);
        textAt(0,m.typing==1?tr({"Restore uses AZAHAR.","기본 이름을 선택하면 AZAHAR로 돌아갑니다.","恢复原名将使用 AZAHAR。","還原原名會使用 AZAHAR。"}):
            tr({"Applies to all games.","모든 게임에 적용됩니다.","适用于所有游戏。","套用至所有遊戲。"}),30,389,17,muted,580,1);
    } else {
    auto& game=m.games[m.index()];
    picture(0,artwork.get(m.index(),game,m.keys[m.index()]),276,94,88,16);
    titleBlock(game.title,218,572,PEEL_HEADING);
    textAt(0,game.source,34,260,PEEL_HINT,muted,572,1);
    textAt(0,tr({"Changes the name in Peel only.","Peel에 표시되는 이름만 변경됩니다.","仅更改 Peel 中的名称。","只變更 Peel 中的名稱。"}),30,344,19,paper,580,1);
    textAt(0,tr({"Restore uses the original name.","기본 이름을 선택하면 원래 이름으로 돌아갑니다.","恢复原名可清除自定义名称。","還原原名會清除自訂名稱。"}),30,389,17,muted,580,1);
    }
    textAt(1,*v->error?v->error:titleText,22,6,18,*v->error?0xff8270:paper,358);
    textAt(1,v->page,390,7,16,gold,94,2);
    textAt(1,std::to_string(v->used)+" / "+std::to_string(v->limit),498,7,16,muted,118,2);
    box(1,20,37,600,53,11,0x222328);
    int space=*v->reading?352:566;
    rnds::TextStyle style{font,float(px(23))};
    auto tail=rnds::utf8to32(v->tail);
    while(!tail.empty() && rnds::layoutLine(tail,style).width>px(space))tail.erase(0,1);
    string visible=TitleSearch::utf8(tail);
    lineText(1,visible,36,37,53,23,paper,space);
    if(*v->reading)lineText(1,v->reading,396,37,53,21,gold,208,2);
    auto keycap=[&](const keyboard_key& k,bool active){
        box(1,k.x,k.y,k.w,k.h,9,active?gold:0x292a33);
        const char* caption=k.label;
        if(k.action==KB_BUTTON && k.value==1 && !numeric)caption=tr({"Restore","기본 이름","恢复原名","還原原名"});
        if(k.action==KB_BUTTON && k.value==(numeric?1:2))caption=tr({"Save","저장","保存","儲存"});
        lineText(1,caption,k.x+3,k.y,k.h,19,active?ink:k.action==KB_BUTTON?gold:paper,k.w-6,1);
    };
    if(v->picker){
        box(1,126,26,388,427,18,0x222328);
        textAt(1,tr({"Keyboard language","키보드 언어","键盘语言","鍵盤語言"}),148,40,20,paper,344,1);
        for(int i=0;i<KB_LANG_COUNT;i++)keycap(v->languages[i],i==v->cursor);
    }else for(int i=0;i<v->count;i++)keycap(v->keys[i],i==v->focus);
    textAt(1,tr({"Y  Language    B  Delete    START  Save","Y  언어    B  지우기    START  저장","Y  语言    B  删除    START  保存","Y  語言    B  刪除    START  儲存"}),20,449,15,muted,600,1);
}
void sessionView(const Labels& words,const Catalog& m) {
    if(m.renaming){renameView(words,m);return;}
    using S=SessionTools;
    const auto& s=m.session;
    auto tr=[&](peel::Text t){return t.get(words.lang);};
    const char* desk=tr({"Game tools","게임 도구","游戏工具","遊戲工具"});
    auto summary=tr({"Game overrides","게임별 변경 사항","游戏个别设置","遊戲個別設定"});
    if(s.page==S::Overrides){
        resetTitles(-1);header(0);
        titleBlock(m.games[m.index()].title,96,576,PEEL_HEADING);
        textAt(1,s.review?tr({"Previous settings","이전 정상 설정","上次正常设置","上次正常設定"}):summary,22,21,22,paper,400);
        if(s.count()){
            const auto& item=s.changes[s.row];
            textAt(1,"‹    "+std::to_string(s.row/5+1)+" / "+std::to_string((s.count()+4)/5)+"    ›",432,21,20,gold,186,1);
            label(0,item.label,0,151,21,muted,582,true);
            for(int i=0;i<2;i++){
                int x=i?328:22-side();
                box(0,x,210,290+side(),112,15,0x24252d);
                textAt(0,i && s.review?tr({"Last working","마지막 정상 실행","上次正常运行","上次正常執行"}):i?tr({"Default","기본값","默认值","預設值"}):tr({"This game","이 게임","当前游戏","目前遊戲"}),x+8,225,16,muted,274+side(),1);
                textAt(0,i?item.base:item.value,x+8,260,22,i?paper:gold,274+side(),1);
            }
            for(int i=s.row/5*5;i<std::min(s.count(),s.row/5*5+5);i++){
                int y=79+i%5*58;
                box(1,22,y,596,51,12,i==s.row?0x38352e:0x24252d);
                if(i==s.row)box(1,22,y+9,5,33,2,gold);
                rowText(1,s.changes[i].label,40,y,51,18,i==s.row?gold:paper,328);
                rowText(1,s.changes[i].value,373,y,51,16,paper,226,2);
            }
            cardButton(229,397,389,62,s.armed?"X":"A",s.review?
                (s.successfulTrial?tr({"Save for this game","이 게임에 저장","保存到此游戏","儲存至此遊戲"}):tr({"Try previous settings","이전 설정으로 시험","试用上次设置","試用上次設定"})):
                s.armed?tr({"Reset this setting","이 항목 초기화","重置此项","重設此項"}):
                tr({"Review reset","초기화 검토","查看重置","檢視重設"}),true);
        }else label(1,tr({"No differences","변경 사항 없음","无差异","無差異"}),0,205,23,muted,570,true);
        label(0,s.review && s.notice>=0?(s.armed?tr({"X confirms all listed changes","X로 표시된 변경 전체 확인","X 确认全部更改","X 確認全部變更"}):
            s.successfulTrial?tr({"Trial finished · B keeps current settings","시험 완료 · B로 기존 설정 유지","试用完成 · B 保留原设置","試用完成 · B 保留原設定"}):
            tr({"One launch only · No changes saved","한 번만 실행 · 설정은 바뀌지 않습니다","仅启动一次，不保存","僅啟動一次，不儲存"})):
            s.armed?tr({"Reset only this setting?","이 항목만 기본값으로 되돌릴까요?","仅重置此项？","僅重設此項？"}):
            s.notice<0?tr({"Save failed. Reopen the library.","저장 실패. 목록을 다시 여세요.","保存失败，请重新打开游戏库。","儲存失敗，請重新開啟遊戲庫。"}):
            s.notice>0?tr({"Setting reset","초기화 완료","已重置","已重設"}):
            tr({"Only settings that differ from defaults appear here.","기본값과 다른 설정만 표시합니다.","仅显示不同于默认值的设置。","僅顯示不同於預設值的設定。"}),0,382,18,s.armed||s.notice?gold:muted,595,true);
        cardButton(22,397,196,62,"B",tr({"Back","뒤로","返回","返回"}));
        return;
    }
    const char* titles[]={desk,desk,
        tr({"Shader cache","셰이더 캐시","着色器缓存","著色器快取"}),
        tr({"Quick resume","빠른 이어하기","快速继续","快速繼續"}),
        tr({"Recovery","실행 복구","启动恢复","啟動復原"})};
    string name[5],value[5],caption,detail;
    if(s.page==S::Desk) {
        name[0]=titles[S::Continue];name[1]=titles[S::Cache];
        name[2]=tr({"Performance advice","실측 기반 추천","性能建议","效能建議"});
        name[3]=tr({"Rename game","게임 이름 변경","重命名游戏","重新命名遊戲"});
        name[4]=summary;
        value[0]=S::policyName(m.prefs,words.lang);
        const char* hints[]={
            S::policy(m.prefs)==S::Automatic?
            tr({"Saves on quit and resumes without asking.","종료 시 저장하고 다음 실행 때 바로 이어합니다.","退出时保存，下次直接继续。","退出時儲存，下次直接繼續。"}):
            tr({"Saves separately on Quit. Keep in-game saves.","게임 종료 시 별도 저장합니다. 게임 내 저장도 해 주세요.","退出时单独保存。请保留游戏内存档。","退出時單獨儲存。請保留遊戲內存檔。"}),
            tr({"Inspect sizes before clearing cache files.","캐시 용량을 확인하고 정리합니다.","查看容量并清理缓存。","查看容量並清理快取。"}),
            tr({"Review this game's measurements and suggestions.","이 게임의 측정 기록과 권장 조치를 확인합니다.","查看该游戏的测量记录和建议。","查看此遊戲的測量記錄和建議。"}),
            tr({"Only the name in Peel changes.","Peel에 표시되는 이름만 바뀝니다.","仅更改 Peel 中的名称。","只變更 Peel 中的名稱。"})};
        detail=s.row==4?tr({"Compare with defaults and reset one setting.","기본값과 비교하고 항목별로 초기화합니다.","比较默认值并单独重置。","比較預設值並個別重設。"}):hints[s.row];
    } else if(s.page==S::Cache) {
        name[0]=tr({"This title · compiled only","현재 타이틀 · 컴파일 캐시","当前游戏 · 已编译","目前遊戲 · 已編譯"});
        name[1]=tr({"This title · all shaders","현재 타이틀 · 모든 셰이더","当前游戏 · 所有着色器","目前遊戲 · 所有著色器"});
        name[2]=tr({"All titles · compiled over 90 days ago","모든 타이틀 · 90일 지난 컴파일 캐시","所有游戏 · 90 天前编译","所有遊戲 · 90 天前編譯"});
        for(int i=0;i<3;i++)value[i]=s.cache.size(i);
        detail=tr({"Shared Mesa cache and saves are kept.","공유 Mesa 캐시와 세이브는 유지됩니다.","保留共享 Mesa 缓存和存档。","保留共享 Mesa 快取和存檔。"});
        caption=s.cache.valid?s.cache.id+"   ·   Mesa "+peel::options[10].choices[m.prefs.index(10,true)].value:tr({"Title ID unavailable","타이틀 ID 확인 불가","无法获取游戏 ID","無法取得遊戲 ID"});
    } else if(s.page==S::Continue) {
        name[0]=tr({"Resume","이어하기","继续","繼續"});value[0]=s.quick.date;
        if(s.emergency) {
#ifdef PEEL_BACKGROUND_SAVE
            name[0]=tr({"Load auto-save","자동 저장 불러오기","读取自动存档","讀取自動存檔"});
#else
            name[0]=tr({"Restore checkpoint","긴급 저장 복원","恢复紧急存档","還原緊急存檔"});
#endif
            value[0]=s.rescue.date;
            if(s.alsoQuick){name[1]=titles[S::Continue];value[1]=s.quick.date;}
        }
        name[s.count()-1]=tr({"Start normally","일반 실행","正常启动","正常啟動"});
        detail=tr({"Use the same game version, settings and mods.","같은 게임 버전, 설정과 모드를 사용하세요.","请使用相同版本、设置和模组。","請使用相同版本、設定和模組。"});
    } else {
        name[0]=tr({"Try once without mods","이번만 모드 없이 실행","临时禁用模组","暫時停用模組"});
        name[1]=tr({"Try compatibility settings once","이번만 호환 설정으로 실행","临时兼容设置","暫用相容設定"});
        const bool preset=LibraryTools::preset(m.prefs);
        const string api=peel::options[peel::rendererRow].choices[S::otherRenderer(m.prefs)].title.get(words.lang);
        name[2]=preset?tr({"Undo compatibility settings","호환성 설정 복원","撤销兼容设置","復原相容設定"}):
            tr({"Try the other graphics API once","이번만 다른 그래픽 API로 실행","临时换用另一图形 API","暫時改用另一圖形 API"});
        if(!preset)value[2]=api;
        name[3]=tr({"Export diagnostics","진단 정보 내보내기","导出诊断","匯出診斷"});
        name[4]=tr({"Return to library","게임 목록으로","返回游戏库","返回遊戲庫"});
        caption=s.reason==139?tr({"Game stopped · SIGSEGV (139)","게임 종료 · SIGSEGV (139)","游戏退出 · SIGSEGV (139)","遊戲結束 · SIGSEGV (139)"}):
            s.reason==72?tr({"Core reported an error","코어 오류가 보고됨","核心报告错误","核心回報錯誤"}):
            s.reason==73?tr({"Mod failed to load","모드 불러오기 실패","模组加载失败","模組載入失敗"}):
            s.reason==74?tr({"State could not be restored","상태 불러오기 실패","存档读取失败","存檔讀取失敗"}):
            s.reason==75?tr({"Quick save failed","빠른 저장 실패","快速保存失败","快速儲存失敗"}):
            s.reason==76?tr({"Could not prepare retry","임시 실행 준비 실패","临时启动准备失败","暫時啟動準備失敗"}):
            s.reason==79?tr({"Cannot read file · Check SD card","파일 읽기 실패 · SD 카드 확인","无法读取文件 · 检查 SD 卡","無法讀取檔案 · 檢查 SD 卡"}):
            s.reason==80?tr({"File header incomplete","파일 헤더가 불완전합니다","文件头不完整","檔案標頭不完整"}):
            s.reason==81?tr({"Unrecognized file format","파일 형식을 인식할 수 없습니다","无法识别文件格式","無法辨識檔案格式"}):
            s.reason==82?tr({"Game partition invalid or unreadable","게임 파티션 오류 또는 읽기 실패","游戏分区无效或无法读取","遊戲分割區無效或無法讀取"}):
            s.reason==83?tr({"Encryption flag may be incorrect","암호화 표시와 실제 데이터가 다를 수 있습니다","加密标记可能与内容不符","加密標記可能與內容不符"}):
            s.reason==84?tr({"Header marks this file as encrypted","헤더에 암호화된 파일로 표시되어 있습니다","文件头标记为已加密","檔頭標記為已加密"}):
            s.reason==85?tr({"Header looks valid · Load failed","헤더는 정상으로 보이지만 불러오기 실패","文件头看似正常，但加载失败","檔頭看似正常，但載入失敗"}):
            s.reason==86?tr({"Compressed file failed to load","압축 파일 불러오기 실패","压缩文件加载失败","壓縮檔案載入失敗"}):
            s.reason==78?tr({"3GX checksum failed","3GX 무결성 검사 실패","3GX 校验失败","3GX 驗證失敗"}):
            s.reason==77?tr({"Low memory stop","메모리 부족으로 중지","内存不足","記憶體不足"}):
            tr({"Game stopped unexpectedly","예상치 못한 게임 종료","游戏意外结束","遊戲意外結束"});
        detail=s.row==3?tr({"Save a local report. You choose whether to share it.",
            "진단 파일을 기기에 저장합니다. 공유는 직접 선택합니다.",
            "仅保存本地报告，由你决定是否分享。","僅儲存本機報告，由你決定是否分享。"}):
            tr({"Temporary runs leave your profile unchanged.","임시 실행은 게임 설정을 변경하지 않습니다.","临时启动不更改游戏设置。","暫時啟動不變更遊戲設定。"});
        if(s.previous) {
            name[4]=tr({"Last working settings","마지막 정상 설정","上次正常设置","上次正常設定"});
            value[4]=std::to_string(s.changes.size())+"  ›";
        }else value[4]="B";
    }
    resetTitles(-1);header(0);
    slot_picture pic{};
    const bool rescue=s.page==S::Continue && s.emergency;
    if(rescue) {
#ifdef PEEL_BACKGROUND_SAVE
        caption=tr({"Saved automatically","자동으로 저장된 상태","自动保存的状态","自動儲存的狀態"});
#else
        caption=tr({"Low memory","메모리 부족","内存不足","記憶體不足"});
#endif
        detail=tr({"Check the save time before restoring.","복원하기 전에 저장 시각을 확인하세요.","恢复前请确认保存时间。","還原前請確認儲存時間。"});
    }
    if(s.page==S::Continue && s.row<s.count()-1 && s.compatible) {
        int mode=rescue && !s.row?s.rescueMode:s.quickMode;
        if(mode>=0 && mode!=S::currentMode(m.prefs)) {
            detail=tr({"This session only","이번 실행에만 적용","仅本次启动","僅本次啟動"});
            detail+="  ·  ";
            detail+=peel::lab::modeTitles[mode].get(words.lang);
            if(mode && !peel::lab::scaleReady(m.prefs))detail+="  (1×)";
        }
    }
    if(s.page==S::Continue && (!rescue || (s.alsoQuick && s.row==1)) && slot_picture_read(&s.quick,&pic)) {
        draw(0,rnds::resize(Catalog::previewImage(pic),px(432),px(260)),px(104),px(76));
        titleBlock(m.games[m.index()].title,368,580,20);
    } else {
        picture(0,artwork.get(m.index(),m.games[m.index()],m.keys[m.index()]),265,86,110,20);
        titleBlock(m.games[m.index()].title,229,576,PEEL_HEADING);
        label(0,caption,0,261,18,muted,580,true);
        label(0,name[s.row],0,323,23,gold,580,true);
    }
    label(0,detail,0,408,17,paper,590,true);
    // The power-off after sleep leaves only seconds for the save.
    if(s.page==S::Desk && !s.row)label(0,tr({"A slow SD card can miss the sleep save. Use a fast one.","절전 저장을 위해 빠른 SD카드를 권장합니다.",
        "SD 卡过慢可能导致休眠保存失败，建议使用高速卡。","SD 卡過慢可能導致休眠儲存失敗，建議使用高速卡。"}),0,436,16,gold,590,true);
#ifdef PEEL_BACKGROUND_SAVE
    textAt(1,rescue?tr({"Auto-save","자동 저장","自动存档","自動存檔"}):titles[s.page],PEEL_EDGE,20,PEEL_HEADING,paper,PEEL_INNER);
#else
    textAt(1,rescue?tr({"Emergency recovery","긴급 복구","紧急恢复","緊急復原"}):titles[s.page],PEEL_EDGE,20,PEEL_HEADING,paper,PEEL_INNER);
#endif
    static constexpr int actions[][5]={
        {},{MARK_RESUME,MARK_CACHE,MARK_ADVICE,MARK_RENAME,MARK_UNDO},{MARK_COMPILE,MARK_CACHE_ALL,MARK_CLOCK},
        {MARK_RESUME,MARK_PLAY,MARK_PLAY},{MARK_NO_MODS,MARK_SHIELD,MARK_UNDO,MARK_EXPORT,MARK_LIBRARY}
    };
    for(int i=0;i<s.count();i++) {
        if(s.hidden(i))continue;
        int y=79+s.line(i)*58;
        box(1,22,y,596,51,12,i==s.row?0x38352e:0x24252d);
        if(i==s.row)box(1,22,y+9,5,33,2,gold);
        mark(1,39,y+15,21,s.alsoQuick && rescue && i==1?MARK_RESUME:
             s.page==S::Recovery && i==2 && !LibraryTools::preset(m.prefs)?MARK_CUBE:actions[s.page][i],i==s.row?gold:muted);
        rowText(1,name[i],71,y,51,18,i==s.row?gold:paper,value[i].empty()?520:326);
        rowText(1,value[i],404,y,51,16,muted,192,2);
    }
    int status=s.page==S::Continue && !s.compatible?-4:s.notice;
    const char* notices[]={"",tr({"Could not apply. Check files and try again.","적용 실패. 파일을 확인하고 다시 시도하세요.","操作失败，请检查文件。","操作失敗，請檢查檔案。"}),
        "",
        tr({"No matching cache files","정리할 캐시 없음","没有匹配的缓存","沒有相符的快取"}),
        tr({"State changed or inconsistent. Reopen the menu.","저장 정보가 바뀌었거나 일치하지 않습니다. 다시 열어 주세요.","存档信息有变或不一致，请重新打开菜单。","存檔資訊有變或不一致，請重新開啟選單。"}),
        tr({"No active mod profile","적용 중인 모드 없음","无启用的模组","無啟用的模組"}),
        tr({"The other graphics API failed as well.","다른 그래픽 API에서도 실행에 실패했습니다.","另一图形 API 也启动失败。","另一圖形 API 也啟動失敗。"})};
    if(s.armed || status)label(1,s.armed?tr({"Delete selected cache? Rebuilding may stutter.","선택한 캐시를 지울까요? 재생성 시 끊길 수 있습니다.","清除所选缓存？重建时可能卡顿。","清除所選快取？重建時可能卡頓。"}):
        status>0?tr({"Done","완료","完成","完成"}):notices[-status],0,367,16,gold,592,true);
    cardButton(22,397,196,62,"B",tr({"Back","뒤로","返回","返回"}));
    cardButton(229,397,389,62,s.armed?"X":"A",s.armed?tr({"Delete","삭제","删除","刪除"}):
        s.page==S::Cache?tr({"Review","확인","查看","檢視"}):tr({"Select","선택","选择","選擇"}),true);
}
