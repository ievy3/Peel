// SPDX-License-Identifier: GPL-3.0-or-later
// Included inside View. The small diagrams describe controls, not benchmark results.
PeelMotion tabSlide{};
void paintTabSlide(int64_t now,banana::Damage* dirty=nullptr) {
    if(!tabSlide.initialized)return;
    auto& s=tabSlide;
    if(dirty) {
        if(s.fromX==s.toX)return;
        int x0=px(s.toX), x1=px(s.toX)+px(44);
        int y=px(58),end=y+px(3);
        for(int i=y;i<end;++i)
            std::fill_n(panels[1].data()+i*w+x0,x1-x0,ui(ink));
        dirty->add(banana::Damage{x0,y,x1,end});
    }
    // The selection is already final on the first frame, even on a wrap or reversal.
    int inset=s.fromX==s.toX?0:peel_position(14,0,now-s.start);
    box(1,s.toX+inset,58,44-2*inset,3,1,gold);
    if(peel_moving(&s,now))nextTick=now+17;
    else s.fromX=s.toX;
}

#include "settings-picture.h"
#include "settings-art.h"

void graphicDiagram(int row,int mode) {
    constexpr uint32_t dim=0x555767, accent=0x79dfc2;
    box(0,408,92,183,135,15,ink);
    auto frame=[&](int x,int y,int a,int b,uint32_t col) {
        box(0,x,y,a,b,6,col);
        box(0,x+3,y+3,a-6,b-6,4,ink);
    };
    auto grid=[&](int x,int y,int unit,int cols,int rows,uint32_t col){
        for(int j=0;j<rows;j++)for(int i=0;i<cols;i++)
            box(0,x+i*unit,y+j*unit,unit-2,unit-2,std::min(2,(unit-2)/2),(i+j)%3==0?col:dim);
    };
    if(pictureDiagram(row,mode) || plainDiagram(row,mode))return;
    if(row==1) {
        // 5:3 content on a 4:3 top screen. Side posts disappear as more is cropped.
        frame(425,103,148,112,dim);
        int bar=mode==0?10:mode==4?8:mode==3?5:0;
        box(0,430,108+bar,138,102-2*bar,3,0x493322);
        int size=mode==2?60:mode==3?54:48;
        int height=mode==1?60:mode==4?50:size;
        // One shape keeps its proportions in crop modes and stretches in stretch mode.
        box(0,499-size/2,159-height/2,size,height,7,gold);
        box(0,503-size/2,163-height/2,size-8,height-8,4,0x493322);
        mark(0,483,143,32,MARK_CUBE,paper);
        if(mode!=2) for(int x:{435,558})box(0,x,114+bar,mode==3?4:7,90-2*bar,2,accent);
    } else if(row==2) {
        frame(424,138,40,39,muted);
        mark(0,475,145,27,MARK_PLAY,gold);
        frame(513,124,64,70,mode?gold:muted);
        mark(0,526,140,38,mode==2?MARK_SPARK:MARK_CUBE,mode?accent:muted);
    } else if(row==5) {
        for(int i=0;i<4;i++) {
            int height=26+i*16;
            box(0,441+32*i,199-height,21,height,5,i<=mode?gold:dim);
        }
    } else if(row==6) {
        if(!mode)mark(0,465,124,70,MARK_CUBE,muted);
        else for(int i=0;i<6;i++)for(int j=0;j<5;j++) {
            int d=i+j;
            auto color=d<5?accent:mode==2 && d==5?muted:dim;
            box(0,440+20*i,110+20*j,19,19,2,color);
        }
    } else if(row==0 || row==peel::halfRow) {
        int step=row==0?18-mode*2:mode?20:10;
        int cols=126/step,rows=88/step;
        grid(500-cols*step/2,160-rows*step/2,step,cols,rows,gold);
    } else if(row==peel::graphicsRow+2 || row==peel::graphicsRow+3) {
        frame(448,106,103,47,dim);
        frame(455,161,89,50,gold);
        if(row==peel::graphicsRow+2) {
            int step=mode==0?10:14-mode*2;
            grid(500-33/step*step,186-18/step*step,step,2*(33/step),2*(18/step),accent);
        } else mark(0,483,169,33,mode?MARK_REUSE:MARK_BOTTOM,mode?accent:muted);
    } else if(row==peel::graphicsRow) {
        for(int i=0;i<3;++i) {
            int y=111+35*i;
            mark(0,432,y,27,MARK_CUBE,muted);
            box(0,469,y+12,32,3,1,dim);
            if(!mode || i==1)mark(0,531,y,27,MARK_CHIP,gold);
        }
        if(mode)box(0,499,124,3,73,1,gold);
        box(0,502,158,20,3,1,gold);
    } else if(row==peel::graphicsRow+1) {
        for(int i=0;i<3;i++) {
            int x=439+i*26,y=109+i*19;
            box(0,x,y,70,60,7,i==2?gold:i?dim:accent);
            box(0,x+3,y+3,64,54,5,ink);
        }
        if(mode)for(int x:{491,557})for(int y:{147,203})box(0,x-3,y-2,8,8,4,gold);
        else grid(504,158,10,4,4,gold);
    } else if(row==peel::gpuRow) {
        frame(437,108,125,98,mode?gold:dim);
        inkText(mode?"GPU":"CPU",437,111,125,35,19,mode?gold:paper);
        for(int i=0;i<4;i++)for(int j=0;j<3;j++)
            box(0,455+i*24,146+j*17,15,12,3,mode || !i?accent:dim);
    } else if(row==10) {
        for(int i=0;i<3;i++) {
            frame(444,111+i*34,111,29,i<=mode?gold:dim);
            box(0,535,122+i*34,7,7,3,i<=mode?accent:dim);
        }
    } else if(row==4) {
        frame(432,113,135,92,dim);
        if(mode)textAt(0,mode==3?"FPS  °C  MB":mode==2?"FPS   °C":"FPS",445,127,17,gold,110);
    } else if(row==3 || row==7 || row==8) {
        for(int i=0;i<5;i++) {
            bool skip=(row==7?mode==2:mode!=0) && i%2;
            frame(431+i*28,132,23,52,skip?dim:gold);
            if(!skip)box(0,438+i*28,150,9,16,2,row==7 && mode==1 && i%2?gold:accent);
        }
    } else {
        mark(0,462,122,75,peel_setting_marks[row],mode?gold:muted);
    }
}
const char* graphicsGoal(int row,peel::Language lang) {
    static constexpr peel::Text names[]={
        {"Image detail","화면 선명도","画面细节","畫面細節"},
        {"Top screen framing","화면 비율과 여백","上屏比例","上螢幕比例"},
        {"Enlarge the final image","완성된 화면 확대","放大画面","放大畫面"},
        {"Keep up with gameplay","느려질 때 속도 유지","保持游戏速度","保持遊戲速度"},
        {"Show performance","실시간 성능 확인","显示性能","顯示效能"},
        {"Edge definition","윤곽 선명도","边缘锐度","邊緣銳度"},
        {"Pixel edges","픽셀 경계 표현","像素边缘","像素邊緣"},
        {"Frame spacing","프레임 표시 간격","帧间隔","畫格間隔"},
        {"First visit stutter","첫 방문 끊김","首次卡顿","首次卡頓"},
        {"Fix visual glitches","그래픽 깨짐 보정","改善画面异常","改善畫面異常"},
        {"SD card usage","SD 카드 사용량","存储空间","儲存空間"},
        {"Reuse matching shaders","중복 컴파일 줄이기","减少重复编译","減少重複編譯"},
        {"Object overlap","물체의 앞뒤 계산","物体遮挡计算","物體遮擋計算"},
        {"Bottom screen detail","하단 화면 선명도","下屏清晰度","下螢幕清晰度"},
        {"Skip identical images","같은 화면 다시 쓰기","复用静止画面","重用靜止畫面"},
        {"Investigate stutter","끊김 원인 조사","排查卡顿","排查卡頓"},
        {"Reduce GPU work","그래픽 부하 줄이기","减轻 GPU 负载","減輕 GPU 負載"},
        {"Sprites and particles","스프라이트와 입자 효과","精灵和粒子效果","精靈和粒子效果"},
        {"Change how a game plays","게임에 변경 사항 넣기","为游戏加入改动","為遊戲加入改動"},
        {"How the GPU is driven","GPU를 쓰는 방식","GPU 的使用方式","GPU 的使用方式"},
        {"LCD screen look","LCD 화면 느낌","LCD 屏幕质感","LCD 螢幕質感"},
        {"Pattern depth","무늬의 진하기","纹理浓度","紋理濃度"},
        {"Where it applies","적용할 화면 고르기","选择应用的屏幕","選擇套用的螢幕"},
        {"Color tone","화면 색조","画面色调","畫面色調"},
        {"See more above and below","위아래로 더 넓게 보기","看到更多上下画面","看到更多上下畫面"},
        {"Start compiling sooner","셰이더를 먼저 준비","更早开始编译","更早開始編譯"},
        {"Pixel edges on screen","화면의 픽셀 경계","屏幕像素边缘","螢幕像素邊緣"},
        {"Shorter sound delay","소리 지연 줄이기","缩短声音延迟","縮短聲音延遲"},
        {"Who talks to the GPU","GPU를 움직이는 드라이버","驱动 GPU 的程序","驅動 GPU 的程式"},
        {"Report 3D as slightly on","3D를 살짝 켠 것으로 알림","让游戏认为 3D 微开","讓遊戲認為 3D 微開"},
        {"Even frame timing","프레임 간격 고르게","均匀的帧间隔","均勻的畫格間隔"},
#ifdef PEEL_IDLE_HEADER
        {"Rest the bottom screen","하단 화면 쉬게 하기","让下屏休息","讓下螢幕休息"},
#endif
        };
    static_assert(sizeof(names)/sizeof(*names)==11+DISPLAY_END-peel::graphicsRow);
    static constexpr peel::Text other[]={
        {"Words in the menus","메뉴에 쓰는 언어","菜单使用的语言","選單使用的語言"},
        {"Menu colors","메뉴 색상","菜单配色","選單配色"},
        {"Words in the games","게임에 쓰는 언어","游戏使用的语言","遊戲使用的語言"},
        {"Where the console is from","본체를 구입한 지역","主机所属地区","主機所屬地區"},
        {"Which console to act as","따라 할 본체 종류","模拟的主机种类","模擬的主機種類"},
        {"Speed of the virtual CPU","가상 CPU의 속도","虚拟 CPU 的速度","虛擬 CPU 的速度"},
        {"More memory for games","게임에 쓸 메모리 늘리기","为游戏腾出内存","為遊戲騰出記憶體"},
        {"What the right stick does","오른쪽 스틱의 역할","右摇杆的作用","右搖桿的作用"},
        {"Ignore small movements","작은 쏠림 무시하기","忽略细微移动","忽略細微移動"},
        {"Blow into the microphone","마이크에 바람 불기","向麦克风吹气","向麥克風吹氣"},
        {"How fast it can go","최대로 빨라지는 정도","最高加速倍率","最高加速倍率"},
        {"Sound while speeding up","빨리 감을 때 나는 소리","快进时的声音","快轉時的聲音"},
        {"Tilt the console","본체 기울이기","倾斜主机","傾斜主機"}};
    static_assert(sizeof(other)/sizeof(*other)==peel::graphicsRow-peel::interfaceRow);
    if(row>=peel::interfaceRow && row<peel::graphicsRow)return other[row-peel::interfaceRow].get(lang);
    return names[row<peel::interfaceRow?row:11+row-peel::graphicsRow].get(lang);
}

void profileList(const Labels& words,const Catalog& m) {
    using List=Catalog::ModList;
    const auto& list=m.mods;
    auto tr=[&](peel::Text t){return t.get(words.lang);};
    auto title=[&](const string& s)->string {
        if(s==".off")return peel::off.title.get(words.lang);
        if(s==".default")return tr({"Legacy","기존 모드","旧版模组","舊版模組"});
        return s;
    };
    auto& key=list.names[list.cursor];
    bool disabled=key==".off", legacy=key==".default", current=key==list.initial;
    auto heading=list.plugin?"3GX":tr({"Game mods","게임별 모드","游戏模组","遊戲模組"});
    textAt(0,heading,26,21,22,gold,220);
    textAt(0,m.games[m.index()].title,249,24,17,muted,362,2);
    box(0,22,74,596,289,18,0x202126);
    mark(0,46,101,34,disabled?MARK_PAUSE:MARK_FOLDER,gold);
    textAt(0,title(key),95,101,25,paper,340);
    textAt(0,current?tr({"Selected","적용 중","已选择","已選擇"}):tr({"Preview","미리보기","预览","預覽"}),445,106,17,current?0x79dfc2:muted,146,2);
    if(list.plugin) {
        textAt(0,list.names.size()==1?tr({"No .3gx files found","3GX 파일 없음","未找到 3GX 文件","找不到 3GX 檔案"}):
            tr({"Only use trusted plugins.","신뢰하는 플러그인만 사용하세요.","仅使用可信插件。","僅使用可信外掛。"}),36,170,19,paper,568,1);
        textAt(0,tr({"Start normally after changing plugins.","변경 후에는 이어하기 대신 일반 실행을 선택하세요.","更换插件后请正常启动。","更換外掛後請正常啟動。"}),36,225,17,gold,568,1);
        textAt(0,tr({"States may restore a previous plugin.","스테이트를 불러오면 이전 플러그인도 복원될 수 있습니다.","即时存档可能恢复旧插件。","即時存檔可能還原舊外掛。"}),36,274,16,muted,568,1);
    } else {
    if(!disabled) {
        const char* parts[]={"Code","RomFS","exheader.bin"};
        bool found[]={list.code,list.rom,list.header};
        for(int i=0;i<3;i++) {
            const int more=2*side()/3, x=44-side()+(184+more)*i;
            box(0,x,162,178+more,39,9,found[i]?0x163831:0x30313a);
            if(found[i])mark(0,x+10,173,17,MARK_CHECK,0x79dfc2);
            lineText(0,parts[i],found[i]?x+22:x+8,162,39,16,found[i]?0x79dfc2:muted,(found[i]?143:162)+more,1);
        }
    }
    auto message=disabled?tr({"Launch without mods. Your files stay on the card.","모드를 끄고 실행합니다. 파일은 그대로 유지됩니다.","关闭模组启动，保留文件。","關閉模組啟動，保留檔案。"}):
        list.header && !legacy?tr({"Peel checks exheader.bin at launch.","실행할 때 exheader.bin을 검사합니다.","启动时检查 exheader.bin。","啟動時檢查 exheader.bin。"}):
        !list.code && !list.rom && !list.header?tr({"No matching files in this folder","폴더에 인식된 파일이 없습니다","未找到匹配文件","找不到相符檔案"}):
        legacy?tr({"Load from the title folder","타이틀 폴더에서 불러옵니다","从游戏目录加载","從遊戲目錄載入"}):
            tr({"Load this profile only","이 프로필만 불러옵니다","仅加载此配置","僅載入此設定"});
    textAt(0,message,38,disabled?188:235,19,paper,564,1);
    if(!disabled)textAt(0,
        tr({"Use a patch that matches your game version.","게임 버전에 맞는 패치를 사용하세요.","请使用与游戏版本匹配的补丁。","請使用與遊戲版本相符的修補檔。"}),34,282,17,muted,572,1);
    }
    textAt(0,list.root,22,384,17,gold,596,1);
    textAt(0,list.failed?tr({"Files changed or save failed. Reopen the list.","파일 변경 또는 저장 실패. 목록을 다시 여세요.","文件变动或保存失败。请重新打开。","檔案變動或儲存失敗。請重新開啟。"}):
        list.plugin?"3GX · "+list.initial:
        disabled||legacy?tr({"Legacy folder","기존 모드 폴더","旧版目录","舊版目錄"}):"peel/"+key+"/",20,423,17,list.failed?0xff7268:muted,600,1);
    int pages=(int(list.names.size())+List::rows-1)/List::rows;
    rowText(1,heading,108,14,56,23,paper,424,1);
    if(pages>1) {
        pageBoxes();
    }
    for(int i=list.first();i<std::min(list.first()+List::rows,int(list.names.size()));i++) {
        bool focus=i==list.cursor;
        int y=List::top+(i-list.first())*List::step;
        box(1,22,y,596,List::step-6,12,focus?gold:0x24252d);
        mark(1,41,y+16,24,list.names[i]==".off"?MARK_PAUSE:MARK_FOLDER,focus?ink:gold);
        lineText(1,title(list.names[i]),83,y,List::step-6,20,focus?ink:paper,466);
        if(list.names[i]==list.initial)mark(1,567,y+15,26,MARK_CHECK,focus?ink:0x79dfc2);
    }
    if(!list.plugin && list.names.size()==2) {
        textAt(1,tr({"Add profiles to this title’s peel/ folder.","타이틀 폴더 안의 peel/에 프로필을 추가하세요.","请在游戏目录的 peel/ 中添加配置。","請在遊戲目錄的 peel/ 中新增設定。"}),22,274,18,muted,596,1);
        textAt(1,"peel/   →   "+string(tr({"Profile","프로필","配置","設定"}))+"   →   code.bps / romfs",22,314,16,gold,596,1);
    }
    cardButton(22,424,190,46,"B",tr({"Back","뒤로","返回","返回"}));
    cardButton(218,424,204,46,"X",list.plugin?tr({"Mods","모드","模组","模組"}):"3GX");
    cardButton(428,424,190,46,"A",tr({"Apply","적용","应用","套用"}),true);
}
