// SPDX-License-Identifier: GPL-3.0-or-later
// Part of Catalog. Mii selection follows scope. NAND and location are shared.
struct MiiMenu {
    enum Page {Closed, Main, List, Location, Country, Import};
    Page page=Closed;
    enum Action {Pick, Rename, Maker, Resources, Place};
    vector<Action> actions;
    vector<string> ids;
    int maker=-1,row=0,focus=0,country=0,region=0,oldCountry=0,oldRegion=0;
    string status,face;
    int size() const {
        if(page==List)return int(ids.size());
        if(page==Country)return peel::mii::countryCount;
        if(page==Main)return int(actions.size());
        return page==Import?2:3;
    }
    void home() {page=Main;row=focus;}
} mi;

static bool isMaker(const fs::path& file) {
    if(strcasecmp(file.extension().c_str(),".cxi"))return false;
    std::error_code ec;
    if(!fs::is_regular_file(fs::symlink_status(file,ec)))return false;
    uint64_t title=0;
    auto product=banana::readProductCode(file,&title);
    return (title>>32)==0x00040010 && product.rfind("CTR-N-HED",0)==0;
}
void openMiis() {
    using M=MiiMenu;
    prefs.miis=peel::mii::profiles();
    mi=M{};
    mi.page=M::Main;
    mi.actions={M::Pick,M::Rename};
    mi.ids=prefs.miiChoices();
    if(!prefs.local) {
        for(int i=0;i<int(games.size());i++)if(isMaker(games[i].file)){
            mi.maker=i;mi.actions.push_back(M::Maker);break;
        }
        if(LibraryTools::helper)mi.actions.push_back(M::Resources);
        mi.actions.push_back(M::Place);
    }
}
void miiKey(Key k) {
    using M=MiiMenu;
    using namespace peel::mii;
    if(tools.busy())return;
    mi.status.clear();
    if(k==Key::B || k==Key::MENU){
        if(mi.page==M::Main)mi.page=M::Closed;
        else if(mi.page==M::Country){mi.page=M::Location;mi.row=0;}
        else mi.home();
        return;
    }
    int n=mi.size();
    if(k==Key::UP || k==Key::DOWN) {
        mi.row=(mi.row+(k==Key::UP?n-1:1))%n;
        return;
    }
    if(k==Key::LEFT || k==Key::RIGHT || k==Key::L || k==Key::R){
        int step=(k==Key::LEFT || k==Key::L)?-1:1;
        if(mi.page==M::Location && mi.row==1)mi.region=(mi.region+step+256)%256;
        else if(n>6)mi.row=std::clamp(mi.row+step*6,0,n-1);
        return;
    }
    if(mi.page==M::Import) {
        if(k==Key::X){
            tools=LibraryTools{};
            tools.slot=mi.row==0?1:0; // Direct face archive, or the original ZIP importer.
            tools.run("mii-import");
            if(!tools.busy())mi.status="error";
        }
        return;
    }
    if(k!=Key::A)return;
    if(mi.page==M::List) {
        prefs.saveMii("peel_mii",mi.ids[mi.row]);
        if(!prefs.failed)mi.home();
        mi.status=prefs.failed?"error":"saved";
    }else if(mi.page==M::Country) {
        if(mi.country!=mi.row)mi.region=countries[mi.row].area;
        mi.country=mi.row;mi.page=M::Location;mi.row=0;
    }else if(mi.page==M::Location) {
        if(!mi.row){mi.page=M::Country;mi.row=mi.country;}
        else if(mi.row==1){
            typing=4;renaming=true;
            keyboard_text_start(language(prefs.interfaceLanguage()).lang,3,1);
        }else if(peel::ConsoleInfo::setLocation(countries[mi.country].id,mi.region,mi.oldCountry,mi.oldRegion)){
            mi.home();mi.status="saved";
        }else mi.status="error";
    }else if(mi.page==M::Main) {
        mi.focus=mi.row;
        switch(mi.actions[mi.row]){
        case M::Pick:{
            auto id=prefs.miiValue();
            auto it=find(mi.ids.begin(),mi.ids.end(),id);
            mi.row=it==mi.ids.end()?0:int(it-mi.ids.begin());
            mi.page=M::List;
            break;
        }
        case M::Rename:
            typing=3;renaming=true;
            keyboard_text_start(language(prefs.interfaceLanguage()).lang,10,0);
            break;
        case M::Maker:{
            if(mi.maker<0 || !isMaker(games[mi.maker].file)){mi.status="error";break;}
            query.clear();filter(0);
            auto it=find(visible.begin(),visible.end(),mi.maker);
            if(it==visible.end()){mi.status="error";break;}
            select(int(it-visible.begin()));
            mi.page=M::Closed;editing=false;appRow=0;
            session=SessionTools{};launch=true;
            break;
        }
        case M::Resources:
            mi.page=M::Import;mi.row=0;
            tools=LibraryTools{};
            tools.run("mii-status");
            if(!tools.busy())mi.face="error";
            break;
        case M::Place:
            if(!peel::ConsoleInfo::getLocation(mi.oldCountry,mi.oldRegion)){mi.status="start";break;}
            for(int i=0;i<countryCount;i++)if(countries[i].id==mi.oldCountry)mi.country=i;
            mi.region=mi.oldRegion;mi.page=M::Location;mi.row=0;
            break;
        }
    }
}
void miiTap(int x,int y) {
    if(tools.busy() || x<22 || x>=618)return;
    if(y>=416 && y<472) {
        if(x<200)miiKey(Key::B);
        else if(x>=360)miiKey(mi.page==MiiMenu::Import?Key::X:Key::A);
    }else if(y>=12 && y<62 && mi.size()>6)miiKey(x<320?Key::LEFT:Key::RIGHT);
    else if(y>=68 && y<404 && (y-68)%56<50){
        int next=(mi.row/6)*6+(y-68)/56;
        if(next<mi.size()){mi.row=next;miiKey(Key::A);}
    }
}
