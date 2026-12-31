// SPDX-License-Identifier: GPL-3.0-or-later
// Where no buttons are at hand, the hints name what is on the screen instead of a key.
#pragma once
#include "settings.h"

namespace peel {
struct TouchText { Text key, touch; };
// In this order. Each one may be a part of a longer line.
inline constexpr TouchText touchTexts[]={
    {{"Press Y on a game to add it.","게임을 선택하고 Y를 눌러 추가하세요.","选择游戏后按 Y 收藏。","選擇遊戲後按 Y 收藏。"},
     {"Select a game and tap the star below.","게임을 선택하고 아래의 별을 누르세요.","选择游戏后点下方的星标。","選擇遊戲後點下方的星號。"}},
    {{"X restores Dark.","X로 다크 테마를 복원합니다.","按 X 恢复深色。","按 X 恢復深色。"},
     {"Reset restores Dark.","초기화하면 다크 테마로 돌아갑니다.","点重置恢复深色。","點重設恢復深色。"}},
    {{"X restores System Default.","X를 누르면 시스템 언어로 돌아갑니다.","按 X 恢复跟随系统。","按 X 恢復跟隨系統。"},
     {"Reset restores System Default.","초기화하면 시스템 언어로 돌아갑니다.","点重置恢复跟随系统。","點重設恢復跟隨系統。"}},
    {{"X  Use global","X  전체 설정 따르기","X  跟随全局","X  跟隨全域"},
     {"Reset: use global","초기화: 전체 설정 따르기","重置: 跟随全局","重設: 跟隨全域"}},
    {{"X  Use game default","X  게임 기본값 사용","X  使用游戏默认","X  使用遊戲預設"},
     {"Reset: use game default","초기화: 게임 기본값 사용","重置: 使用游戏默认","重設: 使用遊戲預設"}},
    {{"X  Turn off for this game","X  이 게임의 모드 끄기","X  关闭当前游戏的模组","X  關閉目前遊戲的模組"},
     {"Reset: turn off for this game","초기화: 이 게임의 모드 끄기","重置: 关闭当前游戏的模组","重設: 關閉目前遊戲的模組"}},
    {{"X   Default","X   기본값","X   默认","X   預設"},{"Reset   Default","초기화   기본값","重置   默认","重設   預設"}},
    {{"Press Y to edit.","Y로 확인하세요.","按 Y 查看。","按 Y 查看。"},
     {"Tap This game to edit.","게임별 설정에서 확인하세요.","点游戏设置查看。","點遊戲設定查看。"}},
    {{"Y  Edit global","Y  전체 설정 편집","Y  编辑全局","Y  編輯全域"},
     {"All games: edit global","전체 설정에서 편집","在全局设置中编辑","在全域設定中編輯"}},
    {{"Press Y then X to clear","Y로 전환 후 X로 해제","先按 Y 再按 X 恢复全局","先按 Y 再按 X 恢復全域"},
     {"This game, then Reset, to clear","게임별 설정에서 초기화","在游戏设置中重置","在遊戲設定中重設"}},
    {{"A opens Mii settings.","좌우로 선택하고 A로 Mii 설정을 여세요.","左右选择，按 A 打开 Mii 设置。","左右選擇，按 A 開啟 Mii 設定。"},
     {"Tap it again for Mii settings.","한 번 더 누르면 Mii 설정이 열립니다.","再点一次打开 Mii 设置。","再點一次開啟 Mii 設定。"}},
    {{"Press X to enter a cheat or import a file here","X로 직접 입력하거나 아래에 파일을 넣으세요","按 X 输入或导入文件","按 X 輸入或匯入檔案"},
     {"Enter a cheat or import a file here","직접 입력하거나 아래에 파일을 넣으세요","输入或导入文件","輸入或匯入檔案"}},
    {{"Press Y again to disable all","Y를 한 번 더 누르면 모두 해제합니다","再按 Y 全部关闭","再按 Y 全部關閉"},
     {"Tap again to disable all","한 번 더 누르면 모두 해제합니다","再点一次全部关闭","再點一次全部關閉"}},
    {{"Press A to enable","A로 활성화","按 A 启用","按 A 啟用"},{"Tap it to enable","눌러서 활성화","点一下启用","點一下啟用"}},
    {{"Press A again to turn on","A를 한 번 더 누르면 켭니다","再按 A 开启","再按 A 開啟"},
     {"Tap again to turn on","한 번 더 누르면 켭니다","再点一次开启","再點一次開啟"}},
    {{"Press START on the next screen to save.","다음 화면에서 START를 눌러야 저장됩니다.","在下个画面按 START 保存。","在下個畫面按 START 儲存。"},
     {"Then tap Apply to save.","다음 화면에서 적용을 눌러야 저장됩니다.","请在下个画面点应用保存。","請在下個畫面點套用儲存。"}},
    {{"Choose an input with A.","A로 입력을 고르세요.","按 A 选择输入，","按 A 選擇輸入，"},
     {"Tap an input to change it.","바꿀 입력을 누르세요.","点选要修改的输入，","點選要修改的輸入，"}},
    {{"D-pad to move   A to type","방향키로 이동   A로 입력","方向键移动   A 输入","方向鍵移動   A 輸入"},
     {"Tap the letters","글자를 눌러 입력하세요","点按字母输入","點按字母輸入"}},
    {{"Y  Language    B  Delete    START  Save","Y  언어    B  지우기    START  저장","Y  语言    B  删除    START  保存","Y  語言    B  刪除    START  儲存"},
     {"","","",""}},
    {{"cancel with B, then press Y.","B로 취소한 뒤 Y를 누르세요.","先按 B 取消，再按 Y ","先按 B 取消，再按 Y "},
     {"cancel, then tap This game.","취소하고 게임별 설정에서 켜세요.","先取消，再在游戏设置中","先取消，再在遊戲設定中"}},
    {{"L / R   Switch tab","L / R   탭 이동","L / R   切换页面","L / R   切換頁面"},{"","","",""}}, // the tabs are above
    {{"L / R   Switch tab","L / R   탭 이동","L / R   切换","L / R   切換"},{"","","",""}},
    {{"B returns to ","B로 ","按 B 返回 ","按 B 返回 "},{"Back returns to ","뒤로: ","返回: ","返回: "}},
};
// "X   Reset" becomes "Reset": a key name in front of two or more spaces.
inline string withoutKeys(string text,Language lang) {
    for(const auto& t:touchTexts) {
        const string key=t.key.get(lang);
        const auto at=text.find(key);
        if(at!=string::npos) return text.replace(at,key.size(),t.touch.get(lang));
    }
    for(const string key:{"L / R","START","SELECT","D-pad","A","B","X","Y","L","R","F"}) {
        const auto n=key.size();
        if(text.compare(0,n,key) || text.compare(n,2,"  ")) continue;
        const auto at=text.find_first_not_of(' ',n);
        return at==string::npos?text:text.substr(at);
    }
    return text;
}
} // namespace peel
