// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "button-editor.h"
namespace peel {
inline const char* buttonTitle(Language l) {
    return Text{"Button mapping","버튼 배치","按键映射","按鍵對應"}.get(l);
}
inline void ButtonEditor::draw(map_painter paint,Language lang) const {
    constexpr uint32_t bg=0x121215,panel=0x222328,chip=0x393a44,dim=0xb5b4bd,
        fg=0xf9f5ec,accent=0xffa334,mint=0x79dfc2,warning=0xff8270;
    auto tr=[&](Text t){return t.get(lang);};
    int screen=0;
    auto box=[&](int x,int y,int w,int h,int r,uint32_t c){paint.box(paint.ctx,screen,x,y,w,h,r,c);};
    auto txt=[&](int x,int y,int size,int w,uint32_t c,const string& text,int align=0){
        paint.text(paint.ctx,screen,x,y,size,w,c,text.c_str(),align);
    };
    const char* labels[]={"B","Y","SELECT","START",tr({"Up","위","上","上"}),tr({"Down","아래","下","下"}),
        tr({"Left","왼쪽","左","左"}),tr({"Right","오른쪽","右","右"}),"A","X","L","R","ZL","ZR",tr({"Swap screens","화면 교환","交换屏幕","交換螢幕"}),"R3",
        tr({"Circle Pad","슬라이드 패드","摇杆","搖桿"}),tr({"D-pad","십자키","十字键","十字鍵"}),tr({"Off","해제","禁用","停用"}),tr({"Swap R stick","오른쪽과 교환","互换右摇杆","互換右搖桿"}),"C-Stick","ABXY → C-Stick"};
    const char* inputs[]={tr({"Left stick","왼쪽 스틱","左摇杆","左搖桿"}),labels[17],"A","B","X","Y","L1","R1","L2","R2","START","SELECT","L3","R3"};
    const char* actions[]={tr({"Swap stick / pad","스틱 ↔ 십자키","交换摇杆与十字键","交換搖桿與十字鍵"}),
        tr({"Copy from game","다른 게임 복사","从游戏复制","從遊戲複製"}),tr({"Reset all","전체 초기화","全部重置","全部重設"})};
    auto title=buttonTitle(lang);
    box(0,0,640,480,0,bg);
    txt(24,33,21,215,accent,title);
    string scope=local?tr({"This game","이 게임","当前游戏","目前遊戲"}):tr({"All games","전체 게임","全部游戏","全部遊戲"});
    txt(252,33,18,362,fg,local && !name.empty()?name:scope,2);
    box(20,66,600,267,26,panel);
    const bool dual=dualStick(paint.panel_width);
    const int dpad=page==Choices && row==1?option(cursor):activeTarget(1);
    const bool rightSwap=dual && dpad==MAP_RIGHT;
    const bool rightActive=dual && (abs(rx)>5500 || abs(ry)>5500);
    auto stickCap=[&](int x,int y,int dx,int dy,uint32_t c){
        box(x,y,72,72,36,c);
        box(x+5,y+5,62,62,31,bg);
        box(x+19+dx*13/32768,y+19+dy*13/32768,34,34,17,c);
    };
    auto cap=[&](int i,int x,int y,int w,int h){
        bool hit=i==1?(live&240)!=0:(live&(1<<map_sources[i]))!=0;
        uint32_t c=hit?mint:row==i?accent:chip;
        box(x,y,w,h,h/2,c);
        if(i==1) {
            box(x+4,y+4,w-8,h-8,32,bg);
            box(x+25,y+6,22,60,4,c);box(x+6,y+25,60,22,4,c);
        }else txt(x,y+h/2,15,w,c==chip?fg:bg,inputs[i],1);
    };
    cap(8,46,82,72,33);cap(6,125,82,72,33);
    cap(7,443,82,72,33);cap(9,522,82,72,33);
    // The D-pad sits above the left stick on both handhelds.
    cap(1,76,139,72,72);
    stickCap(76,236,sx,sy,abs(sx)>5500 || abs(sy)>5500?mint:row==0?accent:chip);
    if(dual){
        cap(4,510,122,36,36);cap(2,548,158,36,36);cap(3,510,194,36,36);cap(5,472,158,36,36);
        stickCap(492,236,rx,ry,rightActive?mint:rightSwap && row==1?accent:chip);
    }else{
        cap(4,509,151,41,41);cap(2,550,192,41,41);cap(3,509,233,41,41);cap(5,468,192,41,41);
    }
    cap(11,217,267,98,33);cap(10,325,267,98,33);
    box(206,119,228,131,16,bg);
    int focus=row;
    for(int i=0;i<MAP_ROWS;i++){
        if(i==0?(abs(sx)>5500||abs(sy)>5500):i==1?(live&240):(live&(1<<map_sources[i]))) {focus=i;break;}
    }
    const int tilted=tiltRow();
    if(tilt && (live&(1u<<map_sources[tilted])))focus=tilted;
    const bool showRight=dpad!=MAP_CSTICK && rightActive && !live && abs(sx)<=5500 && abs(sy)<=5500 && page==Grid;
    txt(215,162,17,210,dim,showRight?options[stickRow].name.get(lang):focus<MAP_ROWS?inputs[focus]:title,1);
    int target=focus<MAP_ROWS?activeTarget(focus):0;
    if(page==Choices && focus==row)target=option(cursor);
    txt(215,205,21,210,accent,showRight?(rightSwap?labels[MAP_DPAD]:options[stickRow].choices[rightMode].title.get(lang)):focus==1 && rightSwap?options[stickRow].choices[rightMode].title.get(lang):focus>=MAP_ROWS?actions[focus-MAP_ROWS]:tilt && focus==tilted && page!=Choices?
        tr({"Tilt","기울이기","倾斜","傾斜"}):labels[target],1);
    box(20,350,600,107,16,panel);
    string info=tr({"Choose an input with A. Green shows held controls.","A로 입력을 고르세요. 누른 버튼은 초록색입니다.","按 A 选择输入，绿色表示正在按下。","按 A 選擇輸入，綠色表示正在按下。"});
    if(row<2 || row==Swap)info=tr({"D-pad movement uses full speed in eight directions.","십자키 이동은 8방향 모두 최대 속도입니다.","十字键可模拟八方向全速移动。","十字鍵可模擬八方向全速移動。"});
    if(tilt && (row==tilted || row<2))info=string(tr({"While held, ","","按住 ","按住 "}))+inputs[tilted]+tr({" uses the left stick to tilt."," 버튼을 누르는 동안 왼쪽 스틱으로 기울입니다."," 时，左摇杆用于倾斜。"," 時，左搖桿用於傾斜。"});
    if(tilt && row==tilted && page==Choices)
        info=tr({"Tilt uses this button. Change Tilt button to free it.","기울이기에 쓰는 버튼입니다. 기울이기 버튼을 바꾸면 적용됩니다.","此按键用于倾斜。更改倾斜按键后生效。","此按鍵用於傾斜。更改傾斜按鍵後生效。"});
    if(dual && row==1)info=tr({"Swap D-pad and right stick. Left stick stays independent.","십자키와 오른쪽 스틱을 교환합니다. 왼쪽 스틱은 따로 동작합니다.","互换十字键与右摇杆。左摇杆独立操作。","互換十字鍵與右搖桿。左搖桿獨立操作。"});
    if(dual && row==1 && !rightEnabled())info=tr({"Turn on Right stick to swap it with the D-pad.","오른쪽 스틱을 켜면 십자키와 교환할 수 있습니다.","开启右摇杆后可与十字键互换。","開啟右搖桿後可與十字鍵互換。"});
    if(row==1 && dpad==MAP_CSTICK)info=tr({"D-pad controls the C-Stick. Left stick stays independent.","십자키로 C-Stick을 조작합니다. 왼쪽 스틱은 따로 동작합니다.","十字键控制 C-Stick，左摇杆独立操作。","十字鍵控制 C-Stick，左搖桿獨立操作。"});
    if(cameraRow(row) && (page==Choices?option(cursor):draft.target[row])==MAP_CAMERA && row!=tilted)
        info=string(tr({"Hold ","","按住 ","按住 "}))+inputs[row]+tr({" and use A/B/X/Y as the C-Stick.","를 누른 채 A/B/X/Y로 C-Stick을 조작합니다."," 时，A/B/X/Y 控制 C-Stick。"," 時，A/B/X/Y 控制 C-Stick。"});
    if(noCopies)info=tr({"No other game has a custom layout.","복사할 다른 게임의 배치가 없습니다.","没有其他自定义布局。","沒有其他自訂配置。"});
    if(failed)info=tr({"Save failed. Reopen and try again.","저장 실패. 다시 열고 시도하세요.","保存失败，请重新打开。","儲存失敗，請重新開啟。"});
    txt(38,384,17,564,failed?warning:fg,info,1);
    string missing,dupes;
    bool cameraOnly=false;
    for(int i=0;i<12;i++) {
        auto n=map_sources[i];int uses=0;
        for(int j=0;j<MAP_ROWS;j++)if(j!=tilted)uses+=(j==1?dpad:draft.target[j])==n;
        if(tilt && n==map_sources[tilted] && !uses)continue;
        if(n==MAP_DPAD && dpad==MAP_RIGHT)++uses;
        if(n==MAP_DPAD && dpad==MAP_CSTICK && !uses){cameraOnly=true;continue;}
        if(!uses)missing+=string(" ")+labels[n];
        if(uses>1)dupes+=string(" ")+labels[n];
    }
    string note;
    if(!dupes.empty())note=tr({"Shared","중복","重复","重複"})+dupes+"   ";
    if(!missing.empty())note+=tr({"Unassigned","미할당","未分配","未指定"})+missing;
    const char *hint=cameraOnly?
        tr({"Normal D-pad input is off in game.","게임 중에는 일반 십자키 입력이 꺼집니다.","游戏中不再发送普通十字键输入。","遊戲中不再傳送一般十字鍵輸入。"}):
        tr({"F shortcuts and menu buttons stay unchanged.","F 단축키와 메뉴 조작은 바뀌지 않습니다.","F 快捷键和菜单操作保持不变。","F 快捷鍵和選單操作維持不變。"});
    txt(34,423,16,572,note.empty()?mint:warning,note.empty()?hint:note,1);
    screen=1;box(0,0,640,480,0,bg);
    bool grid=page==Grid;
    txt(22,33,22,395,fg,grid?title:page==Confirm?actions[2]:page==Sources?actions[1]:inputs[row]);
    if(page==Sources || page==Choices)scope=to_string(cursor+1)+" / "+to_string(count());
    txt(420,33,17,196,mint,scope,2);
    auto action=[&](int x,int y,int w,bool active,const string& title){
        box(x,y,w,46,11,active?accent:chip);
        txt(x+6,y+23,16,w-12,active?bg:fg,title,1);
    };
    if(grid){
        for(int i=0;i<MAP_ROWS;i++){
            int x=20+306*(i/7),y=68+39*(i%7);
            bool held=i==0?(abs(sx)>5500 || abs(sy)>5500):i==1?(live&240):(live&(1u<<map_sources[i]));
            box(x,y,294,35,10,row==i?accent:panel);
            if(held)box(x+3,y+5,6,25,3,row==i?bg:mint);
            txt(x+13,y+17,16,99,row==i?bg:fg,inputs[i]);
            bool locked=i==tilted;
            txt(x+119,y+17,16,162,row==i?bg:duplicate(i)?warning:mint,
                string(local && custom[i]?"* ":"")+(locked?tr({"Tilt","기울이기","倾斜","傾斜"}):labels[activeTarget(i)]),2);
        }
        for(int i=0;i<3;i++)action(20+203*i,354,194,row==MAP_ROWS+i,actions[i]);
        if(row<MAP_ROWS)action(194,422,216,false,tr({"X  Reset key","X  항목 초기화","X  重置单项","X  重設單項"}));
    }else if(page==Confirm){
        box(20,130,600,173,20,panel);
        txt(32,181,22,576,fg,local?tr({"Use global controls for this game?","이 게임에 전체 설정을 사용할까요?","此游戏使用全局设置？","此遊戲使用全域設定？"}):
            tr({"Reset all button assignments?","기본 버튼 배치로 되돌릴까요?","重置所有按键？","重設所有按鍵？"}),1);
        txt(32,237,17,576,dim,tr({"Press START on the next screen to save.","다음 화면에서 START를 눌러야 저장됩니다.","在下个画面按 START 保存。","在下個畫面按 START 儲存。"}),1);
    }else for(int j=cursor/6*6;j<count() && j<cursor/6*6+6;j++){
        int y=72+54*(j%6);
        box(20,y,600,48,11,cursor==j?accent:panel);
        int other=page==Choices?sharedWith(row,option(j)):-1;
        txt(38,y+24,18,other<0?560:205,cursor==j?bg:fg,page==Sources?sources[j].label:option(j)==MAP_RIGHT?tr({"Swap with right stick","오른쪽 스틱과 교환","与右摇杆互换","與右搖桿互換"}):
            option(j)==MAP_CAMERA?tr({"Hold: A/B/X/Y → C-Stick","누르는 동안 A/B/X/Y → C-Stick","按住时 A/B/X/Y → C-Stick","按住時 A/B/X/Y → C-Stick"}):labels[option(j)]);
        if(other>=0)txt(247,y+24,16,354,cursor==j?bg:warning,
            string(tr({"Also on ","중복 버튼  ","已分配给 ","已指派給 "}))+inputs[other],2);
    }
#ifdef PEEL_TOP_SIZE
    if(pages()>1)action(194,422,216,false,tr({"Next page","다음 페이지","下一页","下一頁"}));
#endif
    action(20,422,164,false,tr({"B  Cancel","B  취소","B  取消","B  取消"}));
    action(420,422,200,true,grid?tr({"START  Apply","START  적용","START  应用","START  套用"}):
        tr({"A  Choose","A  선택","A  选择","A  選擇"}));
}
} // namespace peel
