// SPDX-License-Identifier: GPL-3.0-or-later
// Included in View. The top panel stays informational, actions are on the bottom.
static string ciaEncryptionHint(const Labels& words,const string& reason) {
    auto tr=[&](peel::Text s)->string{return s.get(words.lang);};
    if(reason=="encrypted_tmd")
        return tr({"CIA metadata (TMD) marks content as encrypted.","CIA 패키지 정보(TMD)에 암호화 표시가 있습니다.","CIA 元数据 (TMD) 标记了加密内容。","CIA 中繼資料 (TMD) 標記了加密內容。"});
    if(reason=="encrypted_ncch")
        return tr({"An internal content header (NCCH) indicates encryption.","내부 콘텐츠 헤더(NCCH)에 암호화 표시가 있습니다.","内部内容头 (NCCH) 标记为已加密。","內部內容標頭 (NCCH) 標記為已加密。"});
    if(reason=="encrypted")
        return tr({"Encrypted content is unsupported.","암호화된 파일은 지원하지 않습니다.","不支持加密内容。","不支援加密內容。"});
    return string();
}

// Page 6. The top panel lists the selected combo, the bottom one picks it.
void communityView(const Labels& words,const Catalog& m) {
    const auto& t=m.tools;
    auto tr=[&](peel::Text s)->string{return s.get(words.lang);};
    auto info=[&](int i,string name,string value) {
        int y=105+i*57;
        box(0,22,y,596,49,12,0x22232b);
        textAt(0,name,40,y+12,17,muted,253);
        textAt(0,value,293,y+11,18,paper,305,2);
    };
    auto option=[&](int i,int symbol,string title,string value="") {
        int y=88+i*62;
        bool active=t.row==i;
        box(1,22,y,596,54,13,active?gold:0x25262e);
        if(symbol>=0)mark(1,39,y+16,21,symbol,active?ink:muted);
        int gap=symbol>=0?30:0;
        textAt(1,title,40+gap,y+14,18,active?ink:paper,(value.empty()?554:346)-gap);
        textAt(1,value,392,y+14,17,active?ink:muted,206,2);
    };
    auto tenths=[](int n,const string& unit){return std::to_string(n/10)+"."+std::to_string(n%10)+unit;};
    auto seconds=[&](int ms){return tenths((ms+50)/100,tr({" s","초"," 秒"," 秒"}));};
    auto speed=[&](const peel::recommend::Combo& c){
        return c.measured && c.speed>=0?tenths(c.speed,"%"):tr({"No measurement","측정 없음","无测量","無測量"});
    };
    textAt(0,tr({"Shared settings","공유 세팅","共享设置","共享設定"}),27,18,17,gold,585);
    textAt(0,m.games[m.index()].title,26,49,25,paper,580);
    bool shareRow=t.row==t.shareRow();
    if(!shareRow && !t.busy()) {
        const auto& c=t.combos[t.row];
        info(0,tr({"vs. full speed","원래 속도 대비","相对原速","相對原速"}),speed(c));
        info(1,tr({"Longest pause","가장 긴 멈춤","最长停顿","最長停頓"}),c.measured && c.pause>=0?seconds(c.pause):"—");
        info(2,tr({"Verified · Cards","검증 · 카드","验证 · 设置卡","驗證 · 設定卡"}),std::to_string(c.measured)+"  ·  "+std::to_string(c.cards));
        int i=3;
        if(c.values.empty()) info(i++,tr({"Settings","설정","设置","設定"}),tr({"Peel defaults","Peel 기본값","Peel 默认值","Peel 預設值"}));
        for(size_t j=0;j<c.values.size() && i<6;++j,++i) {
            const auto& kv=c.values[j];
            auto choice=peel::recommend::choice(kv.first,kv.second);
            string name=kv.first=="peel_dynamic_scale"?peel::recommend::scaleName.get(words.lang):
                peel::options[peel::recommend::row(kv.first)].name.get(words.lang);
            string value=choice->title.get(words.lang);
            if(i==5 && c.values.size()-j>1) {name=tr({"More","그 외","其他","其他"});value="+"+std::to_string(c.values.size()-j);}
            info(i,name,value);
        }
    } else {
        info(0,tr({"Source","출처","来源","來源"}),"Peel 3DS Settings");
        info(1,tr({"Applies to","적용 범위","应用范围","套用範圍"}),tr({"This game only","이 게임만","仅此游戏","僅此遊戲"}));
        info(2,tr({"Kept as is","그대로 두는 것","保持不变","維持不變"}),tr({"Stick, theme, fast-forward","스틱 · 테마 · 빨리 감기","摇杆、主题、快进","搖桿、主題、快轉"}));
        info(3,tr({"Before applying","적용하기 전","应用前","套用前"}),tr({"Current values backed up","지금 설정 백업","备份当前设置","備份目前設定"}));
    }
    textAt(1,tr({"Shared settings","공유 세팅","共享设置","共享設定"}),100,25,22,gold,440,1);
    for(int i=0;i<t.shareRow();++i) {
        const auto& c=t.combos[i];
        option(i,c.measured?MARK_CHECK:-1,peel::recommend::summary(c,words.lang),speed(c));
    }
    option(t.shareRow(),MARK_EXPORT,tr({"Share my settings · QR","내 세팅 올리기 · QR","分享我的设置 · 二维码","分享我的設定 · QR 碼"}));
    string hint, sub="ievy3.github.io / Peel-3DS-Settings";
    auto color=muted;
    if(t.busy()) hint=t.job=="share"?tr({"Working…","처리 중…","处理中…","處理中…"}):tr({"Getting shared settings…","공유 세팅 받는 중…","正在获取共享设置…","正在取得共享設定…"});
    else if(t.armed && t.undoArmed) {color=gold;hint=tr({"Press X again to restore the settings before applying.","X를 한 번 더 누르면 적용 전 설정으로 되돌립니다.","再按 X 恢复应用前的设置。","再按 X 還原套用前的設定。"});}
    else if(t.armed) {color=gold;hint=tr({"Back up this game's settings and switch to this combo?","이 게임의 지금 설정을 백업하고 이 조합으로 바꿀까요?","备份此游戏当前设置并换成此组合？","備份此遊戲目前設定並換成此組合？"});}
    else if(t.notice=="applied") {color=0x79dfc2;hint=tr({"Applied · Next launch. X restores the previous settings.","적용 완료 · 다음 실행부터. X로 되돌릴 수 있어요.","已应用 · 下次启动生效。按 X 可恢复。","已套用 · 下次啟動生效。按 X 可還原。"});}
    else if(t.notice=="undone") {color=0x79dfc2;hint=tr({"Previous settings restored","이전 설정으로 되돌렸어요","已恢复之前的设置","已還原先前的設定"});}
    else if(t.notice=="error") {
        color=0xff8270;
        hint=t.job=="recommend" && t.reason=="network"?tr({"No internet. Check Wi-Fi and reopen.","인터넷에 연결할 수 없어요. Wi-Fi를 확인하고 다시 여세요.","无法联网。请检查 Wi-Fi 后重新打开。","無法連線。請檢查 Wi-Fi 後重新開啟。"}):
             t.job=="recommend"?tr({"Could not read the settings list.","세팅 목록을 읽지 못했어요.","无法读取设置列表。","無法讀取設定清單。"}):
             tr({"Could not finish. Check storage and files.","완료하지 못했습니다. 저장 공간과 파일을 확인하세요.","操作失败，请检查存储。","操作失敗，請檢查儲存空間。"});
    }
    else if(shareRow) hint=t.fetched && t.combos.empty()?tr({"No shared settings for this game yet. Be the first!","이 게임은 아직 공유된 세팅이 없어요. 처음으로 올려 보세요!","此游戏还没有共享设置，来分享第一份吧！","此遊戲還沒有共享設定，來分享第一份吧！"}):
        tr({"Changed settings and the last clean run. No names or paths.","바꾼 설정과 마지막 정상 플레이 기록만 담습니다. 이름·경로 제외",
            "仅含修改过的设置和上次正常游玩记录，不含名称和路径。","僅含變更過的設定和上次正常遊玩記錄，不含名稱和路徑。"});
    else hint=tr({"Other settings follow your global settings.","나머지 설정은 전체 설정을 따릅니다.","其他设置沿用全局设置。","其他設定沿用全域設定。"});
    textAt(1,hint,22,343,17,color,596,1);
    textAt(1,sub,22,374,15,muted,596,1);
    if(t.busy()) return;
    cardButton(22,416,181,56,"B",t.armed?tr({"Cancel","취소","取消","取消"}):tr({"Back","뒤로","返回","返回"}));
    if(t.undoable && !(t.armed && !t.undoArmed))
        cardButton(209,416,160,56,"X",tr({"Undo","되돌리기","恢复","還原"}),t.undoArmed);
    if(!t.undoArmed) cardButton(375,416,243,56,"A",t.armed?tr({"Apply","적용","应用","套用"}):
        shareRow?tr({"Share","올리기","分享","分享"}):tr({"Select","선택","选择","選擇"}),true);
}

void toolsView(const Labels& words,const Catalog& m) {
    const auto& t=m.tools;
    auto tr=[&](peel::Text s)->string{return s.get(words.lang);};
    auto num=[](const string& path){long n=-1;std::ifstream f(path);if(!(f>>n))return -1L;return n;};
    auto size=[](uint64_t n){
        if(n<1024)return std::to_string(n)+" B";
        if(n<1024*1024)return std::to_string((n+512)/1024)+" KiB";
        char a[48];snprintf(a,sizeof a,"%.1f MiB",n/1048576.0);return string(a);
    };
    auto ver=[](string s){return s=="-"?string("—"):"v"+s;};
    auto info=[&](int i,string name,string value) {
        int y=105+i*57;
        box(0,22,y,596,49,12,0x22232b);
        textAt(0,name,40,y+12,17,muted,253);
        textAt(0,value,293,y+11,18,paper,305,2);
    };
    auto option=[&](int i,int symbol,string title,string value="") {
        int y=88+i*62;
        bool active=t.row==i;
        box(1,22,y,596,54,13,active?gold:0x25262e);
        if(symbol>=0)mark(1,39,y+16,21,symbol,active?ink:muted);
        int gap=symbol>=0?30:0;
        textAt(1,title,40+gap,y+14,18,active?ink:paper,(value.empty()?554:346)-gap);
        textAt(1,value,392,y+14,17,active?ink:muted,206,2);
    };
    resetTitles(-1); nextTick=0; motion={};
    if(t.showingReport()) {
        if(t.qr.empty()) {
            mark(0,294,151,52,MARK_CHECK,gold);
            textAt(0,t.shareView?tr({"Settings card saved locally","기기에 세팅 카드 저장 완료","设置卡已保存到本机","設定卡已儲存至本機"}):
                   tr({"Report saved locally","기기에 진단 저장 완료","诊断已保存到本机","診斷已儲存至本機"}),24,224,22,paper,592,1);
            textAt(0,tr({"QR code unavailable","QR 코드 생성 불가","无法生成二维码","無法產生 QR 碼"}),24,267,17,muted,592,1);
        } else {
            // Render whole physical pixels, including a four-module white quiet zone.
            int unit=std::min(w,h)/(t.side+10);
            int x0=(w-t.side*unit)/2,y0=(h-t.side*unit)/2;
            for(int j=-4;j<t.side+4;++j) for(int i=-4;i<t.side+4;++i) {
                bool black=i>=0 && j>=0 && i<t.side && j<t.side && t.qr[j*t.side+i]=='1';
                for(int k=0;k<unit;++k)
                    std::fill_n(panels[0].data()+(y0+j*unit+k)*w+x0+i*unit,unit,black?0:0xffffff);
            }
        }
        if(t.shareView) {
            textAt(1,tr({"Share settings on GitHub","GitHub에 세팅 공유","在 GitHub 分享设置","在 GitHub 分享設定"}),22,24,25,gold,596,1);
            textAt(1,"ievy3 / Peel-3DS-Settings",22,69,17,muted,596,1);
            box(1,22,118,596,154,18,0x24252d);
            if(t.qr.empty()) {
                textAt(1,tr({"The card is on SD1.","세팅 카드 파일은 SD1에 있어요.","设置卡文件在 SD1 上。","設定卡檔案在 SD1 上。"}),35,153,19,paper,570,1);
                textAt(1,tr({"Paste it into the Share settings form.","세팅 공유 양식에 붙여 넣으세요.","请粘贴到分享设置表单。","請貼到分享設定表單。"}),35,208,17,muted,570,1);
            } else {
                textAt(1,tr({"Scan with your phone to open a GitHub draft.","스캔하면 GitHub 세팅 공유 양식이 열립니다.","用手机扫码打开草稿。","用手機掃碼開啟草稿。"}),35,138,18,paper,570,1);
                textAt(1,tr({"Add the game name and notes, then review.","게임 이름과 메모를 적고 내용을 확인하세요.","填写游戏名称和备注后检查。","填寫遊戲名稱和備註後檢查。"}),35,181,17,paper,570,1);
                textAt(1,tr({"Submitting makes it public under CC0.","제출하면 CC0으로 공개됩니다.","提交后将以 CC0 公开。","提交後將以 CC0 公開。"}),35,222,17,gold,570,1);
                textAt(1,tr({"Settings and measurements only · Nothing is sent automatically","설정과 측정값만 포함 · 자동 전송 없음","仅含设置和测量值，不会自动上传","僅含設定和測量值，不會自動上傳"}),22,298,16,muted,596,1);
            }
            textAt(1,"/data/peel/shared/",22,339,16,muted,596,1);
            textAt(1,t.exported,22,366,16,paper,596,1);
            cardButton(22,416,596,56,"B",tr({"Close","닫기","关闭","關閉"}));
            return;
        }
        if(m.prefs.diagnostics() && !t.finding.empty()) {
            textAt(1,tr({"Last run · Auto diagnosis","마지막 실행 · 자동 진단","上次运行 · 自动诊断","上次執行 · 自動診斷"}),22,12,16,muted,596,1);
            auto& f=t.finding;
            string result=f=="memory"?tr({"Memory guard stopped the game","메모리 보호 기능으로 종료됨","触发内存保护，游戏已停止","觸發記憶體保護，遊戲已停止"}):
                f=="crypto"?tr({"Loader detected an encryption flag","로더가 암호화 표시를 감지함","检测到加密标志","偵測到加密標記"}):
                f=="load"?tr({"Game failed to load","게임 로드 실패","游戏加载失败","遊戲載入失敗"}):
                f=="state"?tr({"Save or restore failed","저장 또는 복원 실패","存档或恢复失败","存檔或復原失敗"}):
                f=="incomplete"?tr({"No exit record · Cause unknown","종료 기록 없음 · 원인 미확인","无退出记录 · 原因未知","無結束記錄 · 原因未知"}):
                f=="error"?tr({"Game ended with an error","오류로 게임 종료","游戏异常结束","遊戲異常結束"}):
                f=="both"?tr({"Frame gaps and audio interruptions","화면 지연과 오디오 출력 불안정","画面停顿和音频中断","畫面停頓和音訊中斷"}):
                f=="audio"?tr({"Audio output interruptions","오디오 출력 불안정","音频输出不稳定","音訊輸出不穩定"}):
                f=="gaps"?tr({"Long gaps between frames","화면 표시 지연 감지","画面出现停顿","畫面出現停頓"}):
                f=="slow"?tr({"Below target speed","목표 속도 미달","低于目标速度","低於目標速度"}):
                f=="partial"?tr({"Measurements only","측정값만 표시 · 재측정 필요","仅显示测量值","僅顯示測量值"}):
                f=="limited"?tr({"Some readings unavailable","일부 측정값 없음","部分数据不可用","部分資料無法取得"}):
                f=="clean"?tr({"Speed and frame timing look steady","속도와 화면 표시 간격이 안정적이에요","速度和帧间隔稳定","速度和影格間隔穩定"}):
                tr({"No run data","실행 기록 없음","无运行记录","無執行記錄"});
            string step=f=="memory"?tr({"Close other apps and retry at 1×.","다른 앱을 종료하고 1배에서 다시 시도하세요.","请关闭其他应用并以 1× 重试。","請關閉其他應用程式並以 1× 重試。"}):
                f=="crypto" || f=="load"?tr({"Check your decrypted dump and SD card.","직접 덤프한 복호화 파일과 SD 카드를 확인하세요.","请检查自行导出的已解密文件和 SD 卡。","請檢查自行匯出的已解密檔案與 SD 卡。"}):
                f=="state"?tr({"Start normally and check free storage.","일반 실행 후 저장 공간을 확인하세요.","请正常启动并检查存储空间。","請正常啟動並檢查儲存空間。"}):
                f=="partial" || f=="limited"?tr({"Play 60 s at fixed scale, then quit from F.","고정 배율로 60초 이상 플레이한 뒤 F 메뉴에서 종료하세요.","固定倍率游玩 60 秒后从 F 菜单退出。","固定倍率遊玩 60 秒後從 F 選單退出。"}):
                f=="both" || f=="audio" || f=="gaps" || f=="slow" || f=="clean"?tr({"Open Performance advice for that game.","해당 게임의 실측 기반 추천을 확인하세요.","请查看该游戏的性能建议。","請查看該遊戲的效能建議。"}):
                tr({"If it happens again, include this report.","반복되면 제보에 진단 파일을 첨부하세요.","若再次发生，请附上诊断文件。","若再次發生，請附上診斷檔。"});
            textAt(1,result,22,38,22,f=="clean"?paper:gold,596,1);
            textAt(1,step,22,77,17,paper,596,1);
        } else {
            textAt(1,tr({"Report on GitHub","GitHub 이슈 작성","在 GitHub 报告","在 GitHub 回報"}),22,24,25,gold,596,1);
            textAt(1,"ievy3 / Peel-3DS",22,69,17,muted,596,1);
        }
        box(1,22,118,596,154,18,0x24252d);
        if(t.qr.empty()) {
            textAt(1,tr({"The JSON file is on SD1.","진단 JSON 파일은 SD1에 있어요.","诊断 JSON 文件在 SD1 上。","診斷 JSON 檔案在 SD1 上。"}),35,153,19,paper,570,1);
            textAt(1,tr({"Review it before sharing.","공유 전에 파일 내용을 확인하세요.","分享前请检查文件。","分享前請檢查檔案。"}),35,208,17,muted,570,1);
        } else {
            textAt(1,tr({"Scan with your phone to open a GitHub draft.","스캔하면 GitHub 이슈 작성 화면이 열립니다.","用手机扫码打开草稿。","用手機掃碼開啟草稿。"}),35,138,18,paper,570,1);
            textAt(1,tr({"Add the game and steps, then review.","게임명과 재현 방법을 적고 내용을 확인하세요.","填写游戏和重现步骤后检查。","填寫遊戲和重現步驟後檢查。"}),35,181,17,paper,570,1);
            textAt(1,tr({"Submitting on GitHub makes the issue public.","GitHub에서 제출하면 공개됩니다.","提交后内容将公开。","提交後內容將公開。"}),35,222,17,gold,570,1);
            textAt(1,tr({"Draft includes a short summary · No files sent","초안에는 진단 요약만 포함 · 파일 자동 전송 없음","草稿仅含诊断摘要，不会自动上传文件","草稿僅含診斷摘要，不會自動上傳檔案"}),22,298,16,muted,596,1);
        }
        textAt(1,"/data/peel/diagnostics/",22,339,16,muted,596,1);
        textAt(1,t.exported,22,366,16,paper,596,1);
        cardButton(22,416,596,56,"B",tr({"Close","닫기","关闭","關閉"}));
        return;
    }
    if(t.entry.open) {cheatEntry(words,t);return;}
    if(t.cal.active) {
        const auto &c=t.cal;
        bool ok=c.centered() && (!c.measuring || c.complete());
        auto title=tr({"Left stick calibration","왼쪽 스틱 보정","左摇杆校准","左搖桿校準"});
        stickPanel(words,c);
        textAt(1,title,22,24,23,gold,596,1);
        string names[]={tr({"Left","왼쪽","左","左"}),tr({"Right","오른쪽","右","右"}),
                        tr({"Up","위","上","上"}),tr({"Down","아래","下","下"})};
        for(int i=0;i<4;i++) {
            int y=87+58*i, reach=c.reach(i);
            textAt(1,names[i],36,y+8,18,paper,105);
            box(1,145,y+15,362,12,6,0x383943);
            if(reach) box(1,145,y+15,362*reach/100,12,std::min(6,reach),reach>=60?0x79dfc2:gold);
            textAt(1,c.measuring?std::to_string(reach)+"%":"—",513,y+8,18,paper,84,2);
        }
        string help=c.failed?tr({"Could not write settings","설정을 저장할 수 없습니다","无法保存设置","無法儲存設定"}):
            c.reset?tr({"Reset the left stick to factory ranges?","왼쪽 스틱 보정을 초기화할까요?","重置左摇杆校准？","重設左搖桿校準？"}):
            !c.connected?tr({"Built-in gamepad unavailable","내장 게임패드를 찾지 못했습니다","未检测到内置手柄","找不到內建控制器"}):
            !c.measuring?tr({"Release the stick, then press A.","스틱에서 손을 떼고 A를 누르세요.","松开摇杆，然后按 A。","放開搖桿，然後按 A。"}):
            !c.complete()?tr({"Slowly roll the stick along the outer edge.","스틱을 끝까지 밀고 테두리를 따라 천천히 돌리세요.","沿外圈缓慢转动摇杆。","沿外圈緩慢轉動搖桿。"}):
            tr({"Finish a full circle, release the stick, then press A.","한 바퀴를 다 돌린 후 손을 떼고 A를 누르세요.","转满一圈，松开摇杆后按 A。","轉滿一圈，放開搖桿後按 A。"});
        textAt(1,help,22,325,19,c.failed?0xff8270:gold,596,1);
        if(!c.reset) textAt(1,tr({"All games · Applies on next launch","모든 게임 · 다음 실행부터 적용","所有游戏 · 下次启动生效","所有遊戲 · 下次啟動生效"}),22,368,16,muted,596,1);
        cardButton(22,416,181,56,"B",tr({"Cancel","취소","取消","取消"}));
        if(!c.reset) cardButton(209,416,160,56,"X",tr({"Reset","초기화","重置","重設"}));
        if(ok || c.reset) cardButton(375,416,243,56,"A",c.reset?tr({"Confirm","확인","确认","確認"}):
            c.measuring?tr({"Save","저장","保存","儲存"}):tr({"Start","시작","开始","開始"}),true);
        return;
    }
    if(t.page==4) {
        auto title=tr({"Installed content","설치 콘텐츠","已安装内容","已安裝內容"});
        auto type=[&](const string& k) {
            return k=="game"?tr({"Game","본편","游戏","遊戲"}):k=="update"?tr({"Update","업데이트","更新","更新"}):string("DLC");
        };
        textAt(1,title,105,21,24,gold,430,1);
        if(t.total>4) {
            textAt(1,"< L",25,24,19,muted,70,1);
            textAt(1,"R >",545,24,19,muted,70,1);
        }
        bool ready=t.visibleContent() && t.notice!="error" && !t.busy();
        if(ready) {
            auto& sel=t.contents[t.row];
            textAt(0,sel.name,24,24,24,paper,592,1);
            textAt(0,"…/title/"+sel.tid.substr(0,8)+"/"+sel.tid.substr(8)+"/content",24,66,16,muted,592,1);
            info(0,tr({"Content","유형","类型","類型"}),type(sel.kind));
            info(1,"Title ID",sel.tid);
            info(2,tr({"Version","버전","版本","版本"}),ver(sel.version));
            info(3,tr({"Size","용량","大小","大小"}),size(sel.bytes));
            textAt(0,tr({"Only this item will be removed.","선택한 항목 하나만 삭제합니다.","仅删除所选项目。","僅刪除所選項目。"}),24,346,19,gold,592,1);
            textAt(0,tr({"Saves, states and CIA files stay on the device.","세이브, 스테이트, 원본 CIA 파일은 유지됩니다.","保留存档、即时存档和 CIA 文件。","保留存檔、即時存檔和 CIA 檔案。"}),24,388,17,paper,592,1);
            textAt(0,tr({"Old states may no longer load. Use in-game saves.","기존 스테이트가 호환되지 않을 수 있어요. 게임 내 저장을 사용하세요.","旧即时存档可能不兼容。请用游戏内存档。","舊即時存檔可能不相容。請使用遊戲內存檔。"}),24,426,16,muted,592,1);
            for(int i=0;i<t.visibleContent();i++) {
                auto& e=t.contents[i];
                option(i,-1,e.name,type(e.kind)+"  "+size(e.bytes));
            }
            string hint=t.armed?tr({"Remove","삭제할 항목","删除","刪除"})+"  "+type(sel.kind)+"  ·  "+sel.tid:
                std::to_string(t.offset+t.row+1)+" / "+std::to_string(t.total);
            textAt(1,hint,22,359,18,t.armed?gold:muted,596,1);
            if(t.armed)cardButton(209,416,160,56,"X",tr({"Delete","삭제","删除","刪除"}),true);
            else cardButton(375,416,243,56,"A",tr({"Review","삭제 검토","查看详情","檢視詳情"}));
        } else {
            textAt(0,title,22,215,26,gold,596,1);
            string status=t.busy()?tr({"Working…","처리 중…","处理中…","處理中…"}):
                t.notice=="error"?tr({"Could not complete. Reopen the list.","처리할 수 없습니다. 목록을 다시 열어 주세요.","操作失败，请重新打开列表。","操作失敗，請重新開啟清單。"}):
                tr({"No installed content","설치된 콘텐츠가 없습니다.","没有已安装的内容。","沒有已安裝的內容。"});
            textAt(1,status,22,210,19,paper,596,1);
        }
        if(!t.busy())cardButton(22,416,181,56,"B",t.armed?tr({"Cancel","취소","取消","取消"}):tr({"Back","뒤로","返回","返回"}));
        return;
    }
    if(t.community()) {communityView(words,m);return;}
    string head=t.cheatList()?tr({"Cheats","치트","金手指","金手指"}):t.page==2?tr({"Device & diagnostics","기기 및 진단","设备与诊断","裝置與診斷"}):
                (t.page==1 || t.page==5)?tr({"Save manager","세이브 관리","存档管理","存檔管理"}):
                t.package?tr({"CIA installer","CIA 설치","CIA 安装","CIA 安裝"}):
                tr({"Game details","게임 정보","游戏信息","遊戲資訊"});
    textAt(0,head,27,18,17,gold,585);
    textAt(0,t.page==2?"Peel 3DS  "+m.updates.current:m.games[m.index()].title,26,49,25,paper,580);
    if(!t.file.empty() && !t.package) {
        box(1,22,14,74,56,14,0x292b33);box(1,544,14,74,56,14,0x292b33);
        textAt(1,"L",22,29,20,paper,74,1);textAt(1,"R",544,29,20,paper,74,1);
    }
    if(t.cheatList()) {
        const bool ready=!t.busy() && t.notice!="error" && t.cheatRows()>0;
        auto numText=[](int n){return std::to_string(n);};
        textAt(1,tr({"Cheats","치트","金手指","金手指"})+"   "+
               numText(ready?t.offset/4+1:1)+" / "+numText(std::max(1,(t.cheatTotal+3)/4)),100,26,21,gold,440,1);
        info(0,"Title ID",t.id);
        info(1,tr({"Enabled","활성화","已启用","已啟用"}),numText(t.cheatEnabled)+" / "+numText(t.cheatTotal));
        box(0,22,225,596,108,14,0x22232b);
        textAt(0,ready?t.entries[t.row].label:tr({"Gateway cheat file","Gateway 치트 파일","Gateway 金手指文件","Gateway 金手指檔案"}),38,240,20,paper,564);
        textAt(0,ready?tr({"Code lines  ","코드 줄 수  ","代码行数  ","代碼行數  "})+numText(t.entries[t.row].lines):
               tr({"UTF-8 text · One file per title","UTF-8 텍스트 · 타이틀별 파일","UTF-8 文本 · 每游戏一个文件","UTF-8 文字 · 每遊戲一個檔案"}),38,285,17,muted,564);
        textAt(0,tr({"Active on next launch","다음 실행 시 적용","下次启动时生效","下次啟動時生效"}),22,359,18,gold,590,1);
        textAt(0,tr({"Use codes for your game version. Back up saves first.","게임 버전에 맞는 코드를 쓰고 세이브를 먼저 백업하세요.","请使用匹配版本的代码，先备份存档。","請使用相符版本的代碼，先備份存檔。"}),22,405,16,muted,596,1);
        if(ready) {
            for(int i=0;i<t.cheatRows();++i) {
                const auto& e=t.entries[i];
                option(i,-1,numText(t.offset+i+1)+"   "+e.label,e.enabled?tr({"On","켜짐","开","開"}):tr({"Off","꺼짐","关","關"}));
            }
        } else if(!t.busy()) {
            box(1,22,104,596,190,15,0x24252d);
            string msg=t.notice!="error"?tr({"Press X to enter a cheat or import a file here","X로 직접 입력하거나 아래에 파일을 넣으세요","按 X 输入或导入文件","按 X 輸入或匯入檔案"}):
                t.reason=="changed"?tr({"File changed. Reopen Cheats.","파일이 변경됐습니다. 치트를 다시 여세요.","文件已更改。请重新打开。","檔案已變更。請重新開啟。"}):
                tr({"Check file format and storage","파일 형식과 저장 공간을 확인하세요","请检查格式和存储空间","請檢查格式與儲存空間"});
            textAt(1,msg,35,130,20,paper,570,1);
            textAt(1,t.cheatPath.substr(0,t.cheatPath.find_last_of('/')+1),34,184,16,muted,572,1);
            textAt(1,t.id+".txt",34,226,20,gold,572,1);
        }
        string help=t.busy()?tr({"Working…","처리 중…","处理中…","處理中…"}):
              t.armed?tr({"Press Y again to disable all","Y를 한 번 더 누르면 모두 해제합니다","再按 Y 全部关闭","再按 Y 全部關閉"}):
              t.notice=="ok" && t.job=="cheat-add"?tr({"Saved · Press A to enable","저장 완료 · A로 활성화","已保存 · 按 A 启用","已儲存 · 按 A 啟用"}):
              ready?tr({"L / R   Change page","L / R   페이지 이동","L / R   翻页","L / R   翻頁"}):
              tr({"Reopen Cheats after copying the file.","파일을 넣은 뒤 치트를 다시 여세요.","复制后重新打开。","複製後重新開啟。"});
        textAt(1,help,22,342,17,t.armed?gold:paper,596,1);
        if(ready) textAt(1,t.cheatPath,22,374,15,muted,596,1);
        if(!t.busy()) {
            cardButton(22,416,133,56,"B",tr({"Back","뒤로","返回","返回"}));
            if(t.notice!="error" && t.cheatTotal<4096)
                cardButton(163,416,131,56,"X",tr({"Add","추가","添加","新增"}),!ready);
            if(ready && t.cheatEnabled)
                cardButton(302,416,154,56,"Y",tr({"All off","모두 끄기","全关","全關"}),t.armed);
            if(ready) cardButton(464,416,154,56,"A",tr({"Toggle","전환","切换","切換"}),!t.armed);
        }
        return;
    }
    textAt(1,head,100,25,22,gold,440,1);
    string hint,sub;
    bool allow=true;
    if(t.page==2) {
        const string thermal="/sys/class/thermal/";
        for(int i=0;i<2;++i) {
            auto zone=thermal+"thermal_zone"+std::to_string(i);
            long c=num(zone+"/temp"),freq=num(i?"/sys/class/devfreq/fde60000.gpu/cur_freq":
                "/sys/devices/system/cpu/cpufreq/policy0/scaling_cur_freq");
            long cool=num(thermal+"cooling_device"+std::to_string(i)+"/cur_state");
            char b[60];snprintf(b,sizeof b,"%.1f°C    %ld MHz",c/1000.,freq/(i?1000000:1000));
            info(i,string(i?"GPU":"CPU")+(cool>0?tr({" · Limited"," · 열 제한"," · 限频"," · 限頻"}):""),c<0||freq<0?"—":b);
        }
        std::ifstream ram("/proc/meminfo");string token,line;long kb=-1;
        while(ram>>token) {if(token=="MemAvailable:"){ram>>kb;break;}std::getline(ram,line);}
        info(2,tr({"Available RAM","가용 메모리","可用内存","可用記憶體"}),kb<0?"—":size(kb*1024));
        std::error_code ec;auto space=fs::space("/data/peel",ec);
        info(3,tr({"Free space","남은 공간","剩余空间","剩餘空間"}),ec?"—":size(space.available));
        auto battery=num("/sys/class/power_supply/battery/capacity");
        info(4,tr({"Battery","배터리","电量","電量"}),battery<0?"—":std::to_string(battery)+"%");
        struct stat guard{};char when[48]="—";
        if(!stat("/data/peel/guard.log",&guard) && guard.st_size)
            strftime(when,sizeof when,"%Y-%m-%d %H:%M",localtime(&guard.st_mtime));
        info(5,tr({"Last memory guard","최근 메모리 보호 종료","上次内存保护","上次記憶體保護"}),when);
        option(0,MARK_EXPORT,tr({"Export & GitHub QR","진단 내보내기 · GitHub QR","导出诊断与 GitHub 二维码","匯出診斷與 GitHub QR"}));
        option(1,MARK_RECONNECT,tr({"Reconnect both displays","두 화면 다시 연결","重新连接双屏","重新連接雙螢幕"}));
        option(2,MARK_AUDIO,tr({"Install OpenDSP","OpenDSP 설치","安装 OpenDSP","安裝 OpenDSP"}),"v1.3.1");
        option(3,MARK_CALIBRATE,tr({"Calibrate left stick","왼쪽 스틱 보정","校准左摇杆","校準左搖桿"}),"›");
        if(t.row==2) sub="sdmc:/3ds/   ·   dspfirm.cdc   /   opendsp.cdc";
        hint=t.row==3?tr({"Measure the center and all four directions.","중심과 네 방향의 최대 범위를 측정합니다.","测量中心和四个方向的范围。","測量中心和四個方向的範圍。"}):
            t.row==2?tr({"Homebrew audio · Existing files are kept.","홈브루 오디오 · 기존 파일은 덮어쓰지 않습니다.","自制软件音频 · 保留已有文件","自製軟體音訊 · 保留現有檔案"}):
            t.row?tr({"Both screens briefly go dark, then the library reopens.","두 화면이 잠시 꺼졌다가 게임 목록이 다시 열립니다.","双屏将短暂关闭，然后重新打开游戏库。","雙螢幕將短暫關閉，然後重新開啟遊戲庫。"}):
            tr({"Local report only. Game names and paths are omitted.","게임 이름과 경로를 뺀 보고서를 기기에 저장합니다.","仅本地保存，不含游戏名和路径。","僅本機儲存，不含遊戲名稱和路徑。"});
        if(!t.row) sub="/data/peel/diagnostics/"+t.exported;
        if(!t.row && t.interrupted && t.exported.empty() && t.notice.empty())
            hint=tr({"Last run interrupted. A saves a local report. B skips.",
                     "이전 실행이 중단됐습니다. A 기록 저장 · B 건너뛰기",
                     "上次运行中断。按 A 保存本地报告，按 B 跳过。",
                     "上次執行中斷。按 A 儲存本機報告，按 B 略過。"});
    } else if(t.page==5) {
        auto label=tr({"Backups","백업 목록","备份列表","備份清單"});
        textAt(1,label+" · "+(t.sd2?"SD2":"SD1"),100,25,20,gold,440,1);
        bool have=t.archiveCount>0;
        string stamp=have?t.stamp.substr(0,8)+" "+t.stamp.substr(9,2)+":"+t.stamp.substr(11,2)+":"+t.stamp.substr(13,2):"—";
        info(0,"Title ID",t.id.empty()?"—":t.id);
        info(1,t.slot?tr({"Slot","슬롯","栏位","欄位"})+" "+std::to_string(t.slot):tr({"In-game save","게임 내 저장","游戏存档","遊戲存檔"}),stamp);
        info(2,tr({"Size","용량","大小","大小"}),have?size(t.archiveBytes):"—");
        info(3,label,have?std::to_string(t.archiveIndex+1)+" / "+std::to_string(t.archiveCount)+(t.archiveKind=="auto"?"  · AUTO":""):"—");
        textAt(0,tr({"SD saves only · No NAND or extdata","SD 세이브만 지원 · NAND와 추가 데이터 제외","仅 SD 存档，不含 NAND 和额外数据","僅 SD 存檔，不含 NAND 和額外資料"}),22,380,17,muted,596,1);
        option(0,MARK_BACKUP,tr({"Choose backup","백업 선택","选择备份","選擇備份"}),have?"< "+stamp+" >":"—");
        option(1,MARK_LOAD,tr({"Restore selected","선택한 백업 복원","恢复所选备份","還原所選備份"}),t.sd2?"—":"SD1");
        option(2,MARK_BACKUP,t.sd2?tr({"Import a copy","사본 가져오기","导入副本","匯入副本"}):tr({"Export a copy","사본 내보내기","导出副本","匯出副本"}),t.sd2?"SD2 → SD1":"SD1 → SD2");
        option(3,MARK_SAVE,tr({"Auto backup on quit","종료 시 자동 백업","退出时自动备份","退出時自動備份"}),t.slot || t.sd2?"—":(t.autoSave?peel::on:peel::off).title.get(words.lang));
        allow=t.row==3?(!t.slot && !t.sd2 && t.notice!="error"):(have && (t.row!=1 || !t.sd2));
        hint=t.row==3?tr({"In-game saves only · Keep 3 automatic copies","일반 세이브 전용 · 자동 백업만 3개 유지","仅游戏存档 · 保留 3 个自动备份","僅遊戲存檔 · 保留 3 個自動備份"}):
             !have?tr({"No backups here","백업이 없습니다","暂无备份","暫無備份"}):
             t.sd2?tr({"Import to SD1 before restoring.","SD1으로 가져온 뒤 복원하세요.","恢复前请先导入 SD1。","還原前請先匯入 SD1。"}):
             tr({"The current save is backed up before restoring.","복원 전 현재 데이터를 별도 보관합니다.","恢复前会备份当前存档。","還原前會備份目前存檔。"});
        sub=t.sd2?"SD2 / roms / peel-backups":"SD1 / peel / vault";
    } else if(t.page==1) {
        auto regular=tr({"In-game save","게임 내 저장","游戏存档","遊戲存檔"});
        auto slot=tr({"Slot ","슬롯 ","栏位 ","欄位 "});
        info(0,regular,!t.slot && !t.busy() && t.present?"OK":t.gameSave()?t.id:"—");
        for(int i=1;i<=5;++i) {
            auto& s=m.slots.item[i-1];
            info(i,(t.slot==i?"›  ":"")+slot+std::to_string(i),s.bytes?string(s.date)+"    "+size(s.bytes):"—");
        }
        option(0,MARK_SAVE,tr({"Save type","저장 종류","存档类型","存檔類型"}),"<  "+(t.slot?slot+std::to_string(t.slot):regular)+"  >");
        option(1,MARK_BACKUP,tr({"Back up","백업","备份","備份"}));
        option(2,MARK_LOAD,tr({"Restore latest backup","최근 백업 복원","还原最新备份","還原最新備份"}),t.backup=="-"?"—":t.backup);
        option(3,MARK_ERASE,tr({"Back up and delete","백업 후 삭제","备份并删除","備份並刪除"}));
        allow=t.row==0 || (t.row==2?!t.backup.empty() && t.backup!="-":t.present);
        if(!allow) hint=tr({"No data available","해당 데이터 없음","无可用数据","無可用資料"});
        else if(!t.row) hint=tr({"Left / Right to select a save","좌우로 저장 데이터 선택","左右选择存档","左右選擇存檔"});
        else if(t.row==2) hint=tr({"Replaces this save. Current data is archived first.","현재 데이터를 별도 보관한 뒤 덮어씁니다.","覆盖前会保留现有存档。","覆蓋前會保留目前存檔。"});
        else if(t.row==3) hint=tr({"A verified copy is saved before deletion.","복구용 사본을 검증한 후 삭제합니다.","备份验证后才删除。","備份驗證後才刪除。"});
        else hint="/data/peel/vault/";
        sub=t.slot?slot+std::to_string(t.slot):regular;
    } else {
        if(t.stats && !t.package) {
            auto metric=[](long long n,const string& unit){
                return n<0?string("—"):std::to_string(n/10)+"."+std::to_string(n%10)+unit;
            };
            uint64_t stateBytes=0;
            for(auto& s:m.slots.item)stateBytes+=s.bytes;
            info(0,tr({"Play time","플레이 시간","游玩时长","遊玩時間"}),m.played.empty()?"—":m.played);
            info(1,tr({"Sessions","플레이 횟수","游玩次数","遊玩次數"}),std::to_string(m.sessions));
            info(2,tr({"Last measured speed","최근 측정 속도","上次实测速度","上次實測速度"}),metric(m.lastSpeed,"%"));
            info(3,tr({"Last measured FPS","최근 측정 FPS","上次实测帧率","上次實測幀率"}),metric(m.lastFPS," FPS"));
            info(4,tr({"Game file","게임 파일","游戏文件","遊戲檔案"}),t.bytes?size(t.bytes):"—");
            info(5,tr({"State slots 1–5","스테이트 슬롯 1~5","即时存档 1–5","即時存檔 1–5"}),size(stateBytes));
        } else {
        info(0,"Title ID",t.id.empty()?"—":t.id);
        info(1,tr({"File size","파일 크기","文件大小","檔案大小"}),size(t.bytes));
        if(t.package) {
            string type=t.kind=="game"?tr({"Game","게임","游戏","遊戲"}):t.kind=="update"?tr({"Update","업데이트","更新","更新"}):t.kind=="dlc"?"DLC":"—";
            info(2,tr({"Package","패키지","安装包","安裝包"}),type+(t.version.empty()?"":"    v"+t.version));
            info(3,tr({"Content / Free","콘텐츠 / 여유 공간","内容 / 可用","內容 / 可用"}),t.gate.empty()?"—":size(t.needed)+" / "+size(t.freeBytes));
        } else {
            info(2,tr({"Region","지역","区域","區域"}),t.region);
            info(3,tr({"Format","형식","格式","格式"}),t.file.extension().string());
        }
        info(4,tr({"Installed game","설치된 게임","已安装游戏","已安裝遊戲"}),ver(t.base));
        info(5,tr({"Update / DLC","업데이트 / DLC","更新 / DLC","更新 / DLC"}),ver(t.update)+"   /   "+ver(t.dlc));
        }
        if(t.package) {
            allow=t.gate=="ready";
            option(0,MARK_INSTALL,tr({"Install CIA","CIA 설치","安装 CIA","安裝 CIA"}),allow?"A":"—");
            if(auto warning=ciaEncryptionHint(words,t.gate); !warning.empty()) hint=warning;
            else if(t.gate=="missing") hint=tr({"This build has no CIA installer.","현재 빌드에는 CIA 설치 모듈이 없습니다.","此版本无 CIA 安装程序。","此版本無 CIA 安裝程式。"});
            else if(t.gate=="space") hint=tr({"Insufficient space","저장 공간 부족","空间不足","空間不足"});
            else if(t.gate=="unsupported" || t.gate=="invalid") hint=tr({"Unsupported package or invalid ticket","지원하지 않는 파일 또는 유효하지 않은 티켓","不支持的文件或无效票据","不支援的檔案或無效票證"});
            else if(t.gate=="busy") hint=tr({"Title storage is busy. Try again.","설치 저장소 사용 중. 다시 시도하세요.","存储忙，请重试","儲存空間忙碌，請重試"});
            else if(allow && t.version==(t.kind=="game"?t.base:t.kind=="update"?t.update:t.dlc))
                hint=tr({"Already installed. Reinstall this version?","이미 설치된 버전입니다. 다시 설치할까요?","已安装此版本。重新安装？","已安裝此版本。重新安裝？"});
            else if(allow && std::atoi(t.version.c_str())<std::atoi((t.kind=="game"?t.base:t.kind=="update"?t.update:t.dlc).c_str()))
                hint=tr({"Older version. Replace the newer installation?","더 오래된 버전입니다. 설치된 최신 버전을 교체할까요?","将替换较新版本。继续？","將取代較新版本。繼續？"});
            else if(allow && (t.kind=="dlc" || t.kind=="update")) hint=tr({"Old states may fail. Use in-game saves.","이전 상태는 호환되지 않을 수 있어요. 게임 내 저장을 사용하세요.","旧即时存档可能不兼容。请用游戏内存档。","舊即時存檔可能不相容。請使用遊戲內存檔。"});
            else if(allow) hint=tr({"Install or replace this title?","이 타이틀을 설치하거나 교체할까요?","安装或替换此内容？","安裝或替換此內容？"});
            sub=tr({"Only your own dumps are supported. Encrypted files cannot be installed.","직접 덤프한 파일만 지원하며, 암호화된 파일은 설치되지 않습니다.","仅支持自行导出的文件，无法安装加密文件。","僅支援自行匯出的檔案，無法安裝加密檔案。"});
        } else {
            bool preset=LibraryTools::preset(m.prefs);
            option(0,preset?MARK_UNDO:MARK_SHIELD,preset?tr({"Undo compatibility preset","호환성 설정 복구","撤销兼容设置","復原相容設定"}):
                    tr({"Compatibility preset","호환성 설정 적용","兼容设置","相容設定"}),"1×");
            option(1,MARK_STYLUS,tr({"Stick stylus","스틱 터치 포인터","摇杆触控","搖桿觸控"}),peel::options[peel::stickRow].choices[m.prefs.index(peel::stickRow,true)].title.get(words.lang));
            if(t.canCheat()) option(2,MARK_CHEATS,tr({"Cheats","치트","金手指","金手指"}),"Gateway   ›");
            if(t.canCheat()) option(3,MARK_EXPORT,tr({"Shared settings","공유 세팅","共享设置","共享設定"}),
                                   tr({"Get · Share  ›","받기 · 올리기  ›","获取 · 分享  ›","取得 · 分享  ›"}));
            hint=t.row==3?tr({"Get settings other players shared, or share yours.","다른 사람이 올린 세팅을 받거나 내 세팅을 올립니다.",
                              "获取其他玩家分享的设置，或分享你的设置。","取得其他玩家分享的設定，或分享你的設定。"}):
                t.row==2?tr({"Manage Gateway codes by Title ID.","타이틀 ID별 Gateway 코드를 관리합니다.","按游戏 ID 管理 Gateway 代码。","按遊戲 ID 管理 Gateway 代碼。"}):
                t.row?tr({"Toggle stick pointer. Touch stays enabled.","스틱 포인터만 전환합니다. 화면 터치는 유지됩니다.","切换摇杆指针，保留触控。","切換搖桿指標，保留觸控。"}):
                preset?tr({"Restore previous values, keeping later edits.","이후 변경한 항목은 유지합니다.","保留之后的更改。","保留後續變更。"}):
                tr({"1× · No SGSR · Wait for shaders · Default sampling","1배 · SGSR 끔 · 셰이더 대기 · 기본 샘플링","1倍 · 关闭 SGSR · 等待着色器 · 默认采样","1倍 · 關閉 SGSR · 等待著色器 · 預設取樣"});
            sub=t.row==3?"ievy3.github.io / Peel-3DS-Settings":
                tr({"This game · Next launch","이 게임만 · 다음 실행 시 적용","仅此游戏 · 下次启动生效","僅此遊戲 · 下次啟動生效"});
        }
    }
    auto color=muted;
    if(t.busy()) {hint=tr({"Working…","처리 중…","处理中…","處理中…"}); if(t.percent>=0) hint+=" "+std::to_string(t.percent)+"%";}
    else if(t.notice=="error") {
        color=0xff8270;
        auto warning=ciaEncryptionHint(words,t.reason);
        hint=t.page==5?tr({"Check the backup and SD card.","백업과 SD 카드를 확인하세요.","请检查备份和 SD 卡。","請檢查備份和 SD 卡。"}):
             t.reason=="hash"?tr({"Content hash mismatch. Installation stopped.","내용 해시가 일치하지 않아 설치를 중단했습니다.","内容哈希不匹配，安装已停止","內容雜湊不符，已停止安裝"}):
             !warning.empty()?warning:
             t.reason=="invalid"||t.reason=="unsupported"?tr({"Invalid or unsupported data","손상되었거나 지원하지 않는 데이터","数据无效或不支持","資料無效或不支援"}):
             tr({"Could not finish. Check storage and files.","완료하지 못했습니다. 저장 공간과 파일을 확인하세요.","操作失败，请检查存储。","操作失敗，請檢查儲存空間。"});
    } else if(!t.notice.empty()) {
        color=0x79dfc2;
        hint=t.notice=="dsp-ready"?tr({"OpenDSP is already installed.","OpenDSP가 이미 설치되어 있습니다.","已安装 OpenDSP。","已安裝 OpenDSP。"}):
             t.notice=="dsp-new"?tr({"OpenDSP installed.","OpenDSP 설치 완료","OpenDSP 安装完成","OpenDSP 安裝完成"}):
             t.notice=="dsp-kept"?tr({"Existing DSP files kept. Only missing files were added.","기존 DSP 파일을 유지하고 없는 파일만 추가했습니다.","保留已有文件，仅添加缺失文件。","保留現有檔案，僅新增缺少的檔案。"}):
             t.notice=="calibrated"?tr({"Calibration saved · Next launch","보정 저장 완료 · 다음 실행부터 적용","校准已保存 · 下次启动生效","校準已儲存 · 下次啟動生效"}):
             t.notice=="reset"?tr({"Calibration reset","스틱 보정 초기화 완료","校准已重置","校準已重設"}):
             tr({"Done","완료","完成","完成"});
    }
    textAt(1,hint,22,343,17,color,596,1);
    textAt(1,sub,22,374,15,muted,596,1);
    if(!t.busy()) {
        cardButton(22,416,181,56,"B",t.armed?tr({"Cancel","취소","取消","取消"}):tr({"Back","뒤로","返回","返回"}));
        if(!t.armed && t.page==0 && !t.package)cardButton(209,416,160,56,"X",t.stats?tr({"Details","정보","详情","詳情"}):tr({"Stats","통계","统计","統計"}));
        if(!t.armed && (t.page==1 || t.page==5))cardButton(209,416,160,56,"X",t.page==5?(t.sd2?"SD1":"SD2"):tr({"History","백업 목록","历史","歷史"}));
        if(allow) cardButton(375,416,243,56,"A",t.armed?tr({"Confirm","확인","确认","確認"}):tr({"Select","선택","选择","選擇"}),true);
    }
}
