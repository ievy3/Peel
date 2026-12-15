// SPDX-License-Identifier: GPL-3.0-or-later
void sessionView(const Labels& words,const Catalog& m) {
    using S=SessionTools;
    const auto& s=m.session;
    auto tr=[&](peel::Text t){return t.get(words.lang);};
    const char* desk=tr({"Game tools","게임 도구","游戏工具","遊戲工具"});
    const char* titles[]={desk,desk,
        tr({"Shader cache","셰이더 캐시","着色器缓存","著色器快取"}),
        tr({"Quick resume","빠른 이어하기","快速继续","快速繼續"}),
        tr({"Recovery","실행 복구","启动恢复","啟動復原"})};
    string name[5],value[5],caption,detail;
    if(s.page==S::Desk) {
        name[0]=titles[S::Continue];name[1]=titles[S::Cache];
        name[2]=tr({"Performance advice","실측 기반 추천","性能建议","效能建議"});
        value[0]=S::enabled(m.prefs)?tr({"On","켜짐","开","開"}):tr({"Off","꺼짐","关","關"});
        const char* hints[]={
            tr({"Saves separately on Quit. Keep in-game saves.","게임 종료 시 별도 저장합니다. 게임 내 저장도 해 주세요.","退出时单独保存。请保留游戏内存档。","退出時單獨儲存。請保留遊戲內存檔。"}),
            tr({"Inspect sizes before clearing cache files.","캐시 용량을 확인하고 정리합니다.","查看容量并清理缓存。","查看容量並清理快取。"}),
            tr({"Review measurements from previous runs.","이전 실행에서 측정한 결과를 확인합니다.","查看以前的测量结果。","查看先前的測量結果。"})};
        detail=hints[s.row];
    } else if(s.page==S::Cache) {
        name[0]=tr({"This title · compiled only","현재 타이틀 · 컴파일 캐시","当前游戏 · 已编译","目前遊戲 · 已編譯"});
        name[1]=tr({"This title · all shaders","현재 타이틀 · 모든 셰이더","当前游戏 · 所有着色器","目前遊戲 · 所有著色器"});
        name[2]=tr({"All titles · compiled over 90 days ago","모든 타이틀 · 90일 지난 컴파일 캐시","所有游戏 · 90 天前编译","所有遊戲 · 90 天前編譯"});
        for(int i=0;i<3;i++)value[i]=s.cache.size(i);
        detail=tr({"Shared Mesa cache and saves are kept.","공유 Mesa 캐시와 세이브는 유지됩니다.","保留共享 Mesa 缓存和存档。","保留共享 Mesa 快取和存檔。"});
        caption=s.cache.valid?s.cache.id+"   ·   Mesa "+peel::options[10].choices[m.prefs.index(10,true)].value:tr({"Title ID unavailable","타이틀 ID 확인 불가","无法获取游戏 ID","無法取得遊戲 ID"});
    } else if(s.page==S::Continue) {
        name[0]=tr({"Resume","이어하기","继续","繼續"});value[0]=s.quick.date;
        name[1]=tr({"Start normally","일반 실행","正常启动","正常啟動"});
        detail=tr({"Use the same game version, settings and mods.","같은 게임 버전, 설정과 모드를 사용하세요.","请使用相同版本、设置和模组。","請使用相同版本、設定和模組。"});
    } else {
        name[0]=tr({"Try once without mods","이번만 모드 없이 실행","临时禁用模组","暫時停用模組"});
        name[1]=tr({"Try compatibility settings once","이번만 호환 설정으로 실행","临时兼容设置","暫用相容設定"});
        name[2]=tr({"Undo compatibility settings","호환성 설정 복원","撤销兼容设置","復原相容設定"});
        name[3]=tr({"Export diagnostics","진단 정보 내보내기","导出诊断","匯出診斷"});
        name[4]=tr({"Return to library","게임 목록으로","返回游戏库","返回遊戲庫"});
        caption=s.reason==72?tr({"Core reported an error","코어 오류가 보고됨","核心报告错误","核心回報錯誤"}):
            s.reason==73?tr({"Mod failed to load","모드 불러오기 실패","模组加载失败","模組載入失敗"}):
            s.reason==74?tr({"State could not be restored","상태 불러오기 실패","存档读取失败","存檔讀取失敗"}):
            s.reason==75?tr({"Quick save failed","빠른 저장 실패","快速保存失败","快速儲存失敗"}):
            s.reason==76?tr({"Could not prepare retry","임시 실행 준비 실패","临时启动准备失败","暫時啟動準備失敗"}):
            s.reason==77?tr({"Low memory stop","메모리 부족으로 중지","内存不足","記憶體不足"}):
            tr({"Game stopped unexpectedly","예상치 못한 게임 종료","游戏意外结束","遊戲意外結束"});
        detail=tr({"Temporary runs leave your profile unchanged.","임시 실행은 게임 설정을 변경하지 않습니다.","临时启动不更改游戏设置。","暫時啟動不變更遊戲設定。"});
        value[4]="B";
    }
    resetTitles(-1);header(0);
    slot_picture pic{};
    if(s.page==S::Continue && slot_picture_read(&s.quick,&pic)) {
        rnds::Bitmap b;b.w=SLOT_W;b.h=SLOT_H;b.px.resize(SLOT_W*SLOT_H*4);
        for(int i=0;i<SLOT_W*SLOT_H;i++) {
            uint32_t p=pic.pixels[i];
            b.px[4*i]=p>>16;b.px[4*i+1]=p>>8;b.px[4*i+2]=p;b.px[4*i+3]=255;
        }
        draw(0,rnds::resize(b,px(432),px(260)),px(104),px(76));
        label(0,m.games[m.index()].title,0,348,20,paper,580,true);
    } else {
        picture(0,artwork.get(m.index(),m.games[m.index()],m.keys[m.index()]),265,86,110,20);
        label(0,m.games[m.index()].title,0,213,22,paper,575,true);
        label(0,caption,0,261,18,muted,580,true);
        label(0,name[s.row],0,323,23,gold,580,true);
    }
    label(0,detail,0,408,17,paper,590,true);
    textAt(1,titles[s.page],24,23,23,paper,574);
    static constexpr int actions[][5]={
        {},{MARK_RESUME,MARK_CACHE,MARK_ADVICE},{MARK_COMPILE,MARK_CACHE_ALL,MARK_CLOCK},
        {MARK_RESUME,MARK_PLAY},{MARK_NO_MODS,MARK_SHIELD,MARK_UNDO,MARK_EXPORT,MARK_LIBRARY}
    };
    for(int i=0;i<s.count();i++) {
        int y=79+i*58;
        box(1,22,y,596,51,12,i==s.row?0x38352e:0x24252d);
        if(i==s.row)box(1,22,y+9,5,33,2,gold);
        mark(1,39,y+15,21,actions[s.page][i],i==s.row?gold:muted);
        textAt(1,name[i],71,y+12,18,i==s.row?gold:paper,value[i].empty()?520:326);
        textAt(1,value[i],404,y+13,16,muted,192,2);
    }
    int status=s.page==S::Continue && !s.compatible?-4:s.notice;
    const char* notices[]={"",tr({"Could not apply. Check files and try again.","적용 실패. 파일을 확인하고 다시 시도하세요.","操作失败，请检查文件。","操作失敗，請檢查檔案。"}),
        "",
        tr({"No matching cache files","정리할 캐시 없음","没有匹配的缓存","沒有相符的快取"}),
        tr({"Check saved Auto scale mode or missing preview.","저장 당시의 자동 배율과 미리보기를 확인하세요.","检查动态分辨率或预览。","檢查動態解析度或預覽。"}),
        tr({"No active mod profile","적용 중인 모드 없음","无启用的模组","無啟用的模組"}),
        tr({"No compatibility settings to undo","적용된 호환성 설정 없음","没有兼容设置","沒有相容設定"})};
    if(s.armed || status)label(1,s.armed?tr({"Delete selected cache? Rebuilding may stutter.","선택한 캐시를 지울까요? 재생성 시 끊길 수 있습니다.","清除所选缓存？重建时可能卡顿。","清除所選快取？重建時可能卡頓。"}):
        status>0?tr({"Done","완료","完成","完成"}):notices[-status],0,367,16,gold,592,true);
    cardButton(22,397,196,62,"B",tr({"Back","뒤로","返回","返回"}));
    cardButton(229,397,389,62,s.armed?"X":"A",s.armed?tr({"Delete","삭제","删除","刪除"}):
        s.page==S::Cache?tr({"Review","확인","查看","檢視"}):tr({"Select","선택","选择","選擇"}),true);
}
