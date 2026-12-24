// SPDX-License-Identifier: GPL-3.0-or-later
void miiView(const Labels& words,const Catalog& c){
    using M=Catalog::MiiMenu;
    using namespace peel::mii;
    const auto& m=c.mi;
    auto tr=[&](peel::Text t){return t.get(words.lang);};
    const auto& p=c.prefs;
    const auto pick=tr({"Choose Mii","Mii 선택","选择 Mii","選擇 Mii"});
    const auto country=tr({"Country","국가","国家","國家"});
    const auto area=tr({"Subregion ID","지역 번호","地区编号","地區編號"});
    const auto setup=tr({"Country and region","국가 및 지역","国家和地区","國家和地區"});
    const auto importText=tr({"Import system files","시스템 파일 가져오기","导入系统文件","匯入系統檔案"});
    const auto scope=p.local?tr({"This game","이 게임","此游戏","此遊戲"}):tr({"All games","모든 게임","所有游戏","所有遊戲"});
    auto location=[](int i){return string(countries[i].iso)+"   "+countries[i].name;};
    auto label=[&](int i)->string {
        if(m.page==M::Country)return location(i);
        if(m.page==M::List)return p.miiOption(m.ids[i],words.lang);
        if(m.page==M::Location)return i==0?country:i==1?area:tr({"Save location","위치 저장","保存位置","儲存位置"});
        if(m.page==M::Import)return importText;
        switch(m.actions[i]){
        case M::Pick:return pick;
        case M::Rename:return tr({"Rename built-in Mii","기본 Mii 이름 변경","重命名内置 Mii","重新命名內建 Mii"});
        case M::Maker:return "Mii Maker";
        case M::Resources:return importText;
        case M::Place:return setup;
        }
        return {};
    };
    auto value=[&](int i)->string{
        if(m.page==M::Main && m.actions[i]==M::Pick)return p.miiLabel(words.lang);
        if(m.page==M::Location && i<2)return i?std::to_string(m.region):location(m.country);
        if(m.page==M::List && m.ids[i]==(p.miiValue().empty()?"auto":p.miiValue()))return tr({"Selected","선택됨","已选择","已選擇"});
        if(m.page==M::Country)return std::to_string(countries[i].id);
        return {};
    };
    const bool importing=m.page==M::Import,loc=m.page==M::Location || m.page==M::Country;
    const int n=m.size(),start=m.row/6*6;
    const char* heading=loc?setup:importing?importText:m.page==M::List?pick:"Mii";
    rowText(0,heading,24,16,48,24,gold,420);
    rowText(0,scope,454,16,48,18,muted,162,2);
    mark(0,281,85,78,loc?MARK_REGION:MARK_CONSOLE,gold);
    titleBlock(label(m.row),213,576,30);
    string detail=value(m.row),hint;
    if(importing || (m.page==M::Main && m.actions[m.row]==M::Resources)){
        detail="SD2 / peel / mii / system.zip";
        hint=tr({"Use your own archives. Existing files stay intact.","본인 덤프만 사용하세요. 기존 파일은 유지됩니다.","请使用自己的转储。保留已有文件。","請使用自己的傾印。保留已有檔案。"});
    }else if(loc || (m.page==M::Main && m.actions[m.row]==M::Place)){
        hint=tr({"All games. Use 0 for no subregion.","모든 게임에 적용됩니다. 지역 미지정은 0입니다.","应用于所有游戏。0 表示无地区。","套用於所有遊戲。0 表示無地區。"});
    }else if(m.page==M::List || m.actions[m.row]==M::Pick){
        hint=tr({"Auto uses the first Mii saved in Mii Maker.","자동은 Mii Maker에서 처음 저장한 Mii를 사용합니다.","自动使用 Mii Maker 中保存的首个 Mii。","自動使用 Mii Maker 中儲存的第一個 Mii。"});
        if(m.page==M::List && m.row>=3)detail="ID  "+m.ids[m.row];
    }else if(m.actions[m.row]==M::Maker)hint=tr({"Open Mii Maker from your library.","라이브러리에 있는 Mii Maker를 실행합니다.","从游戏库启动 Mii Maker。","從遊戲庫啟動 Mii Maker。"});
    else hint=tr({"Only changes the built-in Mii.","기본 Mii의 이름만 바꿉니다.","只更改内置 Mii。","只變更內建 Mii。"});
    rowText(0,detail,24,262,48,21,gold,592,1);
    rowText(0,hint,24,318,42,17,paper,592,1);
    string status;
    if(c.tools.busy())status=tr({"Checking files…","파일 검사 중…","正在检查文件…","正在檢查檔案…"});
    else if(m.status=="saved")status=tr({"Saved","저장됨","已保存","已儲存"});
    else if(m.status=="imported")status=tr({"System files ready","시스템 파일 준비 완료","系统文件已就绪","系統檔案已就緒"});
    else if(m.status=="conflict")status=tr({"Different files already installed","다른 파일이 이미 설치되어 있습니다","已安装不同文件","已安裝不同檔案"});
    else if(m.status=="invalid")status=tr({"Check system.zip and free space","system.zip과 저장 공간을 확인하세요","检查 system.zip 和可用空间","檢查 system.zip 和可用空間"});
    else if(m.status=="start")status=tr({"Start a game once to create settings.","먼저 게임을 한 번 실행하세요.","请先启动一次游戏。","請先啟動一次遊戲。"});
    else if(m.status=="range")status=tr({"Use a number from 0 to 255.","0~255 사이로 입력하세요.","请输入 0 至 255。","請輸入 0 至 255。"});
    else if(!m.status.empty())status=tr({"Could not apply change","변경 실패","更改失败","變更失敗"});
    rowText(0,status,22,384,56,19,gold,596,1);
    rowText(1,n>6?"<     "+std::to_string(start/6+1)+" / "+std::to_string((n+5)/6)+"     >":string(heading),22,9,50,22,gold,596,1);
    for(int i=start;i<std::min(n,start+6);i++){
        int y=68+(i-start)*56;
        bool active=i==m.row;
        auto val=value(i);
        box(1,22,y,596,50,12,active?gold:0x24252d);
        rowText(1,label(i),43,y,50,19,active?ink:paper,val.empty()?550:283);
        rowText(1,val,334,y,50,17,active?ink:gold,261,2);
    }
    cardButton(22,416,178,56,"B",tr({"Back","뒤로","返回","返回"}));
    cardButton(360,416,258,56,importing?"X":"A",importing?tr({"Import","가져오기","导入","匯入"}):tr({"Select","선택","选择","選擇"}),true);
}
