// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// Built-in cheat database (#51): UI strings and the launch hook. manage.py owns
// runtime/cheats.db, the state files and the managed block in each cheat file.
#include "include/peel_paths.h"
#include <chrono>
#include <ctime>
#include <fcntl.h>
#include <fstream>
#include <functional>
#include <poll.h>
#include <signal.h>
#include <spawn.h>
#include <string_view>
#include <sys/wait.h>
extern char** environ;

namespace peel::cheats {
inline constexpr Text builtinTab{"Built-in","내장","内置","內建"};
inline constexpr Text myTab{"My cheats","내 치트","我的金手指","我的金手指"};
inline constexpr Text header{"Built-in cheats","내장 치트","内置金手指","內建金手指"};
inline constexpr Text notice{"Cheats may affect saves. Back up first.","세이브에 영향을 줄 수 있어요. 먼저 백업하세요.",
    "不保证有效，可能影响存档和进度","不保證有效，可能影響存檔與進度"};
inline constexpr Text confirm{"Turn on built-in cheat?","내장 치트를 켤까요?","要开启内置金手指吗？","要開啟內建金手指嗎？"};
inline constexpr Text community{"From a community list, not tested in Peel.","커뮤니티 목록에서 가져왔고 Peel에서 검증되지 않았습니다.",
    "来自社区列表，未在 Peel 中验证。","來自社群清單，未在 Peel 中驗證。"};
inline constexpr Text backup{"Back up your save first.","먼저 세이브를 백업하세요.","请先备份存档。","請先備份存檔。"};
inline constexpr Text unverified{"Unverified","미검증","未验证","未驗證"};
inline constexpr Text verified{"Verified","작동 확인","已验证","已驗證"};
inline constexpr Text reported{"Reported","문제 제보","有问题反馈","有問題回報"};
inline constexpr Text madeFor{"Made for v%s · installed v%s","v%s용 · 설치 v%s","适用 v%s · 已装 v%s","適用 v%s · 已裝 v%s"};
inline constexpr Text madeForUpdate{"For v%s · Update v%s","v%s용 · 업데이트 v%s","适用 v%s · 更新 v%s","適用 v%s · 更新 v%s"};
inline constexpr Text versionUnknown{"Game version unknown","게임 버전 확인 불가","无法确定游戏版本","無法確定遊戲版本"};
inline constexpr Text needsUpdate{"Needs a game update","게임 업데이트 필요","需要游戏更新","需要遊戲更新"};
inline constexpr Text noEntries{"No built-in cheats for this game","이 게임의 내장 치트가 없습니다","此游戏没有内置金手指","此遊戲沒有內建金手指"};
inline constexpr Text noMatches{"No matches","검색 결과 없음","无匹配结果","無符合結果"};
inline constexpr Text search{"Search","검색","搜索","搜尋"};
inline constexpr Text category{"Category: %s","분류: %s","分类：%s","分類：%s"};
inline constexpr Text database{"DB %s · Total %d","내장 DB %s · %d개","内置库 %s · %d 个","內建庫 %s · %d 個"};
inline constexpr Text switchName{"Built-in cheats","내장 치트","内置金手指","內建金手指"};
inline constexpr Text switchHelp{"Bundled list in the Cheats menu. Your own cheat files stay.","치트 메뉴의 내장 목록. 직접 만든 치트 파일은 그대로",
    "金手指菜单中的内置列表。自己的文件保留不变","金手指選單中的內建清單。自己的檔案保持不變"};
inline constexpr Text attention{"Cheat file needs attention","치트 파일을 확인해 주세요","金手指文件需要检查","金手指檔案需要檢查"};
inline constexpr Text limit{"Up to 64 built-in cheats can be on","내장 치트는 64개까지 켤 수 있음","最多开启 64 个内置金手指","最多開啟 64 個內建金手指"};
inline constexpr Text keysBuiltin{"L/R tab  ← → page  SELECT category","L/R 탭  ← → 페이지  SELECT 분류","L/R 切换  ← → 翻页  SELECT 分类","L/R 切換  ← → 翻頁  SELECT 分類"};
inline constexpr Text keysMine{"L/R tab  ← → page","L/R 탭  ← → 페이지","L/R 切换  ← → 翻页","L/R 切換  ← → 翻頁"};
inline constexpr Text searching{"Search: %s","검색: %s","搜索：%s","搜尋：%s"};
inline constexpr Text gone{"Removed from DB (%d)","켜 둔 치트 %d개가 DB에서 빠짐","%d 个已开启的金手指已移除","%d 個已開啟的金手指已移除"};
inline constexpr Text unavailable{"Built-in list unavailable","내장 목록을 열 수 없음","无法读取内置列表","無法讀取內建清單"};
inline constexpr Text forVersion{"For v%s","v%s용","适用 v%s","適用 v%s"};
inline constexpr Text anyVersion{"Version unspecified","버전 미표기","未标注版本","未標註版本"};
inline constexpr Text keyCombo{"Needs a key combo","버튼 조합 필요","需要按键组合","需要按鍵組合"};
inline constexpr Text reportedText{"Users reported problems with this cheat.","이 치트에 문제 제보가 있습니다.","有用户反馈此金手指有问题。","有使用者回報此金手指有問題。"};
inline constexpr Text changed{"Enabled codes updated (%d)","켜 둔 치트 %d개의 코드가 DB에서 바뀜","%d 个已开启的金手指代码已更新","%d 個已開啟的金手指代碼已更新"};
inline constexpr Text adopted{"Cheat file was changed outside Peel; kept your changes","Peel 밖에서 바뀐 치트 파일을 반영했습니다","已保留在 Peel 外部的修改","已保留在 Peel 外部的修改"};
inline constexpr Text inMine{"Already on in My cheats","내 치트에서 이미 켜져 있음","已在我的金手指中开启","已在我的金手指中開啟"};
inline constexpr Text sameCode{"Same code is in My cheats","같은 코드가 내 치트에 있음","我的金手指中有相同代码","我的金手指中有相同代碼"};
inline constexpr Text pressAgain{"Press A again to turn on","A를 한 번 더 누르면 켭니다","再按 A 开启","再按 A 開啟"};
inline constexpr Text switchedOff{"Off · START to turn on","꺼짐 · START로 켜기","已关闭 · 按 START 开启","已關閉 · 按 START 開啟"};
inline constexpr Text hubDetail{"Built-in list or your own codes.","내장 목록 또는 직접 넣은 코드.","内置列表或自己的代码。","內建清單或自己的代碼。"};
inline constexpr Text detailsHint{"Built-in list and Gateway codes by Title ID.","타이틀 ID별 내장 목록과 Gateway 코드.",
    "按游戏 ID 管理内置列表与 Gateway 代码。","按遊戲 ID 管理內建清單與 Gateway 代碼。"};
// Path line status of the in-tab master switch (7.7).
inline constexpr Text switchOn{"START  Disable built-in","START  내장 끄기","START  关闭内置","START  關閉內建"};
inline constexpr Text switchOff{"START  Enable built-in","START  내장 켜기","START  开启内置","START  開啟內建"};
inline constexpr Text update{"Update v%s","업데이트 v%s","更新 v%s","更新 v%s"};
inline constexpr Text placeholder{"Search cheat names","치트 이름 검색","搜索金手指名称","搜尋金手指名稱"};
inline constexpr Text nameKeys{"Name characters","이름 글자","名称字符","名稱字元"};
// 7.4 order. "keys" filters flag b and is not a stored category.
inline constexpr const char* codes[]={"all","money","health","items","stats","unlock","time","move","keys","other"};
inline constexpr Text categories[]={{"All","전체","全部","全部"},{"Money","돈","金钱","金錢"},{"Health","체력","生命","生命"},
    {"Items","아이템","道具","道具"},{"Stats","능력치","属性","屬性"},{"Unlock","해금","解锁","解鎖"},{"Time","시간","时间","時間"},
    {"Movement","이동","移动","移動"},{"Key combo","버튼 조합","按键组合","按鍵組合"},{"Other","기타","其他","其他"}};
inline const char* categoryName(const string& code,Language lang) {
    for(size_t i=0;i<std::size(codes);++i) if(code==codes[i]) return categories[i].get(lang);
    return categories[std::size(codes)-1].get(lang);
}
// Replace %s and %d in order.
inline string fill(const string& pattern,std::initializer_list<string> values) {
    string out;
    auto it=values.begin();
    for(size_t i=0;i<pattern.size();++i) {
        if(pattern[i]=='%' && i+1<pattern.size() && (pattern[i+1]=='s' || pattern[i+1]=='d') && it!=values.end()) {
            out+=*it++;++i;
        } else out+=pattern[i];
    }
    return out;
}

// Launch hook (6.5). Sync only when Peel keeps state for the title or the cheat
// file carries a managed block, e.g. a save folder copied from another device.
inline const fs::path stateDir=PEEL_DATA_ROOT "/cheats";
inline bool needsSync(const string& tid) {
    std::error_code ec;
    if(fs::exists(stateDir/(tid+".state"),ec)) return true;
    auto root=fs::is_directory(PEEL_LEGACY_ROOT "/save",ec)?fs::path(PEEL_LEGACY_ROOT "/save"):fs::path(PEEL_DATA_ROOT "/save");
    std::ifstream in(root/"Azahar/cheats"/(tid+".txt"),std::ios::binary);
    if(!in) return false;
    constexpr size_t limit=1024*1024;  // the same limit as manage.py
    string data(limit+1,'\0');
    in.read(data.data(),data.size());
    size_t n=size_t(in.gcount());
    return n<=limit && std::string_view(data.data(),n).find("*peel-db")!=std::string_view::npos;
}
// Exit status of python3 -IB ./manage.py, -1 when it cannot start, -2 on timeout.
inline int runManage(const vector<string>& args,int ms=3000) {
    int p[2];
    if(pipe2(p,O_CLOEXEC)<0) return -1;
    vector<string> all={"/usr/bin/python3","-IB","./manage.py"};
    all.insert(all.end(),args.begin(),args.end());
    vector<char*> argv;
    for(auto& s:all) argv.push_back(s.data());
    argv.push_back(nullptr);
    posix_spawn_file_actions_t io;
    posix_spawn_file_actions_init(&io);
    posix_spawn_file_actions_adddup2(&io,p[1],STDOUT_FILENO);
    pid_t pid=-1;
    int rc=posix_spawn(&pid,argv[0],&io,nullptr,argv.data(),environ);
    posix_spawn_file_actions_destroy(&io);
    ::close(p[1]);
    if(rc) {::close(p[0]);return -1;}
    string reply;
    bool late=false;
    auto end=std::chrono::steady_clock::now()+std::chrono::milliseconds(ms);
    for(;;) {
        int left=int(std::chrono::duration_cast<std::chrono::milliseconds>(end-std::chrono::steady_clock::now()).count());
        pollfd e{p[0],POLLIN,0};
        int r=left>0?::poll(&e,1,left):0;
        if(r<0 && errno==EINTR) continue;
        if(r<=0) {late=true;::kill(pid,SIGKILL);break;}
        char buf[256];
        ssize_t n=::read(p[0],buf,sizeof buf);
        if(n<0 && errno==EINTR) continue;
        if(n<=0) break;
        if(reply.size()<4096) reply.append(buf,n);
    }
    ::close(p[0]);
    int status=0;
    while(::waitpid(pid,&status,0)<0 && errno==EINTR) {}
    if(!reply.empty()) fprintf(stderr,"Cheat sync: %s",reply.c_str());
    return late?-2:WIFEXITED(status)?WEXITSTATUS(status):-1;
}
using Spawn=std::function<int(const vector<string>&)>;
// A retry (safe, mods or last) starts without built-ins. The state stays, so the next
// normal launch restores them. A failure never blocks the game: manage.py leaves a .err marker.
inline int syncBeforeLaunch(string tid,bool switchOn,bool retry,const Spawn& spawn=[](const vector<string>& a){return runManage(a);}) {
#ifdef PEEL_NO_HELPER
    return 0;
#endif
    for(auto& c:tid) c=char(std::toupper((unsigned char)c));
    if(tid.size()!=16 || tid.find_first_not_of("0123456789ABCDEF")!=string::npos ||
       tid=="0000000000000000" || !needsSync(tid)) return 0;
    int rc=spawn({"cheat-sync",tid,switchOn && !retry?"on":"off","0","-","-"});
    if(rc) fprintf(stderr,"Built-in cheat sync failed (%d), launching anyway\n",rc);
    if(rc<0) {
        // Killed at the timeout or never started: manage.py could not leave its marker (6.4a).
        std::error_code ec;
        fs::create_directories(stateDir,ec);
        char day[16]{};
        time_t now=time(nullptr);
        struct tm local{};
        strftime(day,sizeof day,"%Y-%m-%d",localtime_r(&now,&local));
        std::ofstream(stateDir/(tid+".err"))<<"sync-error timeout "<<day<<"\n";
    }
    return rc;
}
}
