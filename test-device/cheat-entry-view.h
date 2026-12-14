// SPDX-License-Identifier: GPL-3.0-or-later
void cheatEntry(const Labels& words,const LibraryTools& t) {
    const auto& e=t.entry;
    auto tr=[&](peel::Text s)->string{return s.get(words.lang);};
    textAt(0,"Gateway  ·  "+t.id,25,18,17,gold,590);
    textAt(0,e.label(),25,52,24,paper,590);
    int lines=std::max(1,(int(e.code.size())+15)/16);
    int current=std::min(lines-1,e.position/16),start=std::max(0,std::min(current-2,lines-5));
    for(int i=start;i<std::min(lines,start+5);i++) {
        int y=105+54*(i-start);
        bool active=i==current;
        box(0,22,y,596,48,10,active?0x483222:0x22232b);
        textAt(0,std::to_string(i+1),32,y+12,17,muted,54,1);
        auto line=e.line(i);
        for(int j=0;j<16;j++){
            int x=100+j*28+(j>=8?24:0);
            textAt(0,line.substr(j+(j>=8),1),x,y+6,23,active?gold:paper,26,1);
            if(!e.review && !e.naming && !e.discard && e.position==16*i+j)
                box(0,x-2,y+8,2,31,1,0x79dfc2);
        }
        if(!e.review && !e.naming && !e.discard && e.position==int(e.code.size()) && e.position==16*(i+1))
            box(0,570,y+8,2,31,1,0x79dfc2);
    }
    textAt(0,tr({"Line ","줄 ","行 ","行 "})+std::to_string(current+1)+" / "+std::to_string(lines)+"     ·     "+std::to_string(e.code.size())+" / 2048",22,386,17,muted,596,1);
    textAt(0,tr({"Check the game version. New cheats start off.","게임 버전을 확인하세요. 저장한 치트는 기본으로 꺼져 있습니다.","请核对游戏版本。新代码默认关闭。","請核對遊戲版本。新代碼預設關閉。"}),22,427,16,gold,596,1);
    string back=tr({"Back","뒤로","返回","返回"});
    if(e.review || e.discard) {
        textAt(1,e.discard?tr({"Discard this code?","입력한 치트를 버릴까요?","放弃输入？","放棄輸入？"}):
            tr({"Save this cheat?","치트를 저장할까요?","保存金手指？","儲存金手指？"}),22,60,25,paper,596,1);
        textAt(1,e.label(),24,134,23,gold,592,1);
        textAt(1,"L / R    "+tr({"Review lines","코드 확인","查看代码","檢視代碼"}),22,220,18,muted,596,1);
        if(t.busy() || t.notice=="error") {
            string error=t.busy()?tr({"Saving…","저장 중…","保存中…","儲存中…"}):
                t.reason=="duplicate"?tr({"Name already used. Go back and rename it.","이미 있는 이름입니다. 뒤로 가서 이름을 바꾸세요.","名称已存在，请更名。","名稱已存在，請更名。"}):
                t.reason=="changed"?tr({"File changed. Cancel and reopen Cheats.","파일이 바뀌었습니다. 취소한 후 치트를 다시 여세요.","文件已更改，请重新打开。","檔案已變更，請重新開啟。"}):
                tr({"Could not save. Check the file and free space.","저장할 수 없습니다. 파일과 여유 공간을 확인하세요.","无法保存，请检查文件和空间。","無法儲存，請檢查檔案與空間。"});
            textAt(1,error,22,313,17,0xff8270,596,1);
            if(t.busy())return;
        }
        cardButton(22,416,144,56,"B",back);
        cardButton(421,416,197,56,"A",e.discard?tr({"Discard","버리기","放弃","放棄"}):tr({"Save","저장","保存","儲存"}),true);
        return;
    }
    textAt(1,e.naming?tr({"Cheat name","치트 이름","金手指名称","金手指名稱"}):
        tr({"Enter code","치트 코드 입력","输入代码","輸入代碼"}),22,18,23,gold,596,1);
    if(!e.naming)textAt(1,tr({"Spaces and line breaks are automatic.","공백과 줄바꿈은 자동으로 입력됩니다.","自动添加空格和换行。","自動加入空格與換行。"}),22,60,17,muted,596,1);
    string keys=e.keys();
    for(int i=0;i<int(keys.size());i++){
        int pitch=590/e.cols(),w=pitch-5,h=e.height(),x=25+i%e.cols()*pitch,y=e.top()+i/e.cols()*e.pitch();
        bool on=i==e.cursor;
        box(1,x,y,w,h,10,on?gold:0x292b33);
        textAt(1,keys[i]==' '?"SP":keys.substr(i,1),x,y+(h-32)/2,22,on?ink:paper,w,1);
    }
    if(!e.naming) {
        cardButton(22,325,286,50,"L",tr({"Cursor left","커서 왼쪽","左移","左移"}));
        cardButton(332,325,286,50,"R",tr({"Cursor right","커서 오른쪽","右移","右移"}));
    }
    cardButton(22,416,144,56,"B",back);
    cardButton(174,416,116,56,"X",tr({"Del","삭제","删除","刪除"}));
    cardButton(298,416,115,56,"Y",e.naming?tr({"Code","코드","代码","代碼"}):tr({"Name","이름","名称","名稱"}));
    cardButton(421,416,197,56,"START",e.naming?tr({"Done","완료","完成","完成"}):
        e.valid()?tr({"Review","검토","查看","查看"}):std::to_string(e.code.empty()?0:e.code.size()%16)+" / 16",e.naming||e.valid());
}
