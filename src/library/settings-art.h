// SPDX-License-Identifier: GPL-3.0-or-later
// Included inside View. One layout for every row of the settings: what it is
// for, its name and value on the left, a small picture on the right, help below.
template<class F> void infoCard(const string& head,const char* goal,const string& name,const string& value,uint32_t color,const string& help,F picture) {
    rowText(0,"Peel",PEEL_EDGE,12,44,PEEL_HEADING,gold,160);
    rowText(0,head,184,12,44,PEEL_BODY,muted,434,2);
    box(0,PEEL_EDGE,67,PEEL_INNER,303,18,0x202126);
    textAt(0,goal,47,95,19,muted,350);
    textAt(0,name,46,134,PEEL_HEADING,paper,351);
    // File names and names of Mii can be long. Smaller letters come before an ellipsis.
    int size=31;
    while(size>21 && rnds::layoutLine(rnds::utf8to32(value),{font,float(px(size))}).width>px(353))size-=2;
    textAt(0,value,46,177+(31-size)/2,size,color,353);
    {
        Nudge right(*this,side());
        picture();
    }
    box(0,46,245,548,2,1,0x393a44);
    rnds::TextStyle style{font,float(px(18))};
    char lines[3][HELP_BYTES];
    const int count=help_wrap(help.c_str(),px(514),lines,3,[](const char* text,void* data){
        auto& st=*static_cast<rnds::TextStyle*>(data);
        return int(std::ceil(rnds::layoutLine(rnds::utf8to32(text),st).width));
    },&style);
    for(int i=0,y=264;i<count;i++,y+=31) {
        auto line=rnds::layoutLine(rnds::utf8to32(bare(lines[i])),style);
        auto text=rnds::renderLine(line,style,1,font->ascent(style.size));
        draw(0,text.bmp,px(46-side())-text.padX,px(y)-text.padY,paper);
    }
}
void infoFoot(const string& tip,const char* hint) {
    box(0,22,380,596,40,10,0x523522);
    mark(0,39,389,21,MARK_ADVICE,gold);
    rowText(0,tip,73,380,40,18,gold,525);
    rowText(0,hint,22,427,38,17,muted,596,1);
}
enum { ART_SCALE, ART_ADVICE, ART_MORE, ART_VOLUME, ART_ORDER, ART_ANIMATIONS, ART_INDICATOR, ART_SCREEN_OFF, ART_ACHIEVEMENTS, ART_DIAGNOSTICS, ART_MII, ART_FONT, ART_END };
static const char* appGoal(int art,peel::Language lang) {
    static constexpr peel::Text goals[]={
        {"Detail that follows the speed","속도에 맞춰 선명도 조절","根据速度调整清晰度","依速度調整清晰度"},
        {"Settings from your last play","지난 플레이로 설정 찾기","根据上次游玩推荐","依上次遊玩推薦"},
        {"More picture and speed options","화면과 속도 세부 설정","更多画面与速度选项","更多畫面與速度選項"},
        {"Loudness of menu sounds","메뉴 효과음 크기","菜单音效的音量","選單音效的音量"},
        {"Which game comes first","먼저 보여 줄 게임","排在前面的游戏","排在前面的遊戲"},
        {"Movement in the menus","메뉴가 움직이는 효과","菜单的动画效果","選單的動畫效果"},
        {"Show the volume on screen","화면에 음량 표시하기","在屏幕上显示音量","在螢幕上顯示音量"},
        {"Save power when idle","쉬는 동안 화면 끄기","闲置时关闭屏幕","閒置時關閉螢幕"},
        {"Goals to reach in games","게임마다 이룰 목표","游戏中的目标","遊戲中的目標"},
        {"Find out why it is slow","느려지는 원인 찾기","查找变慢的原因","查找變慢的原因"},
        {"Your character in games","게임에 나오는 내 캐릭터","游戏中的我的角色","遊戲中的我的角色"},
        {"Letters drawn by games","게임이 쓰는 글자 모양","游戏使用的字形","遊戲使用的字形"}};
    static_assert(sizeof(goals)/sizeof(*goals)==ART_END);
    return goals[art].get(lang);
}
void appPicture(int art,int mode) {
    constexpr uint32_t dim=0x555767, accent=0x79dfc2;
    box(0,408,92,183,135,15,ink);
    auto frame=[&](int x,int y,int a,int b,uint32_t col) {
        box(0,x,y,a,b,6,col);
        box(0,x+3,y+3,a-6,b-6,4,ink);
    };
    auto screen=[&](int s,float light){
        const int a=s?76:95;
        paint(500-a/2,s?167:101,a,54,[&](float u,float v,int,int){
            return (s?landscape(1+u*3,.9f+v*1.8f):landscape(u*5,v*3))*light;
        });
    };
    if(art==ART_SCALE) {
        // A lit screen changes between two sizes. A dim one keeps its own.
        for(int s=0;s<2;++s) {
            const bool lit=mode==2 || (mode==1 && s);
            const int a=s?76:95,x=500-a/2,y=s?165:101;
            frame(x,y,a,56,lit?gold:dim);
            if(lit) {
                box(0,x+a/2-20,y+15,40,26,4,accent);
                box(0,x+a/2-17,y+18,34,20,3,ink);
            } else box(0,x+a/2-20,y+15,40,26,4,dim);
        }
    } else if(art==ART_ADVICE) {
        constexpr int bars[]={38,62,30,74,52};
        for(int i=0;i<5;++i)box(0,426+i*19,212-bars[i],13,bars[i],3,i==3?gold:dim);
        mark(0,532,112,44,MARK_ADVICE,gold);
    } else if(art==ART_MORE) {
        constexpr int at[]={88,34,62};
        for(int i=0;i<3;++i) {
            const int y=122+i*36;
            box(0,435,y,130,6,3,dim);box(0,435,y,at[i],6,3,gold);
            box(0,435+at[i]-8,y-7,16,20,6,i==1?accent:gold);
        }
    } else if(art==ART_VOLUME) {
        mark(0,422,139,40,MARK_AUDIO,mode?gold:muted);
        for(int i=0;i<8;++i) {
            const int high=14+i*9;
            box(0,472+i*13,195-high,8,high,3,i*100<mode*8?gold:dim);
        }
    } else if(art==ART_ORDER) {
        constexpr int widths[3][4]={{96,96,96,96},{96,96,96,96},{96,70,44,22}};
        const int icon[]={MARK_FONT,MARK_CLOCK,MARK_TIME};
        mark(0,422,139,38,icon[mode],gold);
        for(int i=0;i<4;++i) {
            box(0,476,109+i*27,widths[mode][i],17,4,i?dim:gold);
            if(mode==0)inkText(string(1,char('A'+i)),478,109+i*27,20,17,15,i?paper:ink);
        }
    } else if(art==ART_ANIMATIONS) {
        for(int i=0;i<3;++i) {
            if(!mode && i<2)continue;
            const int x=424+i*33;
            box(0,x,123+(2-i)*8,84,64,9,i==2?gold:i?0x8a6130:0x493322);
            if(i==2)box(0,x+3,126+(2-i)*8,78,58,7,ink);
        }
    } else if(art==ART_INDICATOR) {
        paint(425,109,150,100,[&](float u,float v,int,int){return landscape(u*5,v*3)*.8f;});
        if(mode) {
            box(0,447,119,106,27,9,ink);
            mark(0,453,124,17,MARK_VOLUME,gold);
            box(0,476,130,68,6,3,dim);box(0,476,130,44,6,3,gold);
        }
    } else if(art==ART_SCREEN_OFF) {
        for(int s=0;s<2;++s)if(!mode)screen(s,1);else frame(500-(s?38:47),s?167:101,s?76:95,54,dim);
        if(mode)mark(0,486,114,28,MARK_TIME,gold);
    } else if(art==ART_ACHIEVEMENTS) {
        // A game, and on top of it the notice of an unlock.
        paint(425,109,150,100,[&](float u,float v,int,int){return landscape(u*5,v*3)*(mode?.8f:.45f);});
        if(mode) {
            box(0,437,119,126,34,9,ink);
            mark(0,444,125,22,MARK_TROPHY,gold);
            box(0,474,127,78,6,3,gold);box(0,474,139,52,6,3,dim);
        }
    } else if(art==ART_DIAGNOSTICS) {
        frame(424,106,152,107,mode?gold:dim);
        constexpr int beat[]={34,42,38,70,40,36,44};
        for(int i=0;i<7;++i)box(0,438+i*19,199-beat[i],11,beat[i],3,mode?i==3?gold:accent:dim);
    } else if(art==ART_MII) {
        box(0,449,183,102,44,22,gold);box(0,449,207,102,20,0,ink);
        box(0,461,102,78,88,36,0xf2c9a0);
        box(0,459,99,82,31,15,0x5b3a29);
        for(int x:{481,509})box(0,x,143,9,13,4,0x252321);
        box(0,487,168,26,5,2,0xb0563f);
    } else if(art==ART_FONT) {
        frame(425,105,150,109,mode?gold:dim);
        inkText("Aa 가",428,108,144,103,40,mode?gold:paper);
    }
}
bool plainDiagram(int row,int mode) {
    constexpr uint32_t dim=0x555767, accent=0x79dfc2;
    auto frame=[&](int x,int y,int a,int b,uint32_t col) {
        box(0,x,y,a,b,6,col);
        box(0,x+3,y+3,a-6,b-6,4,ink);
    };
    const int sys=row-peel::interfaceRow, in=row-peel::stickRow;
    if(row==peel::modRow) {
        mark(0,430,128,62,MARK_CUBE,mode?paper:muted);
        mark(0,512,131,56,MARK_MODS,mode?gold:dim);
        box(0,497,156,10,4,2,mode?gold:dim);box(0,500,153,4,10,2,mode?gold:dim);
    } else if(row<peel::interfaceRow || row>=peel::graphicsRow)return false;
    else if(in<0 && sys==0) {
        const char* letters[]={"A","가","简","繁"};
        for(int i=0;i<4;++i) {
            const int x=436+i%2*66,y=102+i/2*59;
            const bool lit=mode==i+1;
            box(0,x,y,62,55,9,lit?gold:0x30313a);
            inkText(letters[i],x,y,62,55,27,lit?ink:mode?muted:paper);
        }
    } else if(in<0 && sys==1) {
        // Fixed colors: the two themes as they are, whichever is in use.
        const uint32_t back=mode?0xf8f5ef:0x121216,card=mode?0xe6e0d6:0x2a2b33,text=mode?0x3a3733:0xe8e6e1,lit=mode?0xa54209:0xffa435;
        box(0,426,103,148,113,10,dim);box(0,428,105,144,109,8,back);
        for(int i=0;i<4;++i) {
            box(0,438,115+i*24,124,19,5,i==1?lit:card);
            box(0,446,122+i*24,44+i%2*14,5,2,i==1?back:text);
        }
    } else if(in<0 && sys==2) {
        static const char* hello[]={"Hello","안녕","やあ","Salut","Hallo","Ciao","Hola","Hoi","Olá","Привет","你好","你好"};
        box(0,431,116,138,70,20,gold);
        box(0,457,176,22,22,4,gold);
        inkText(hello[mode],437,116,126,70,31,ink);
    } else if(in<0 && sys==3) {
        static const char* code[]={"","JPN","USA","EUR","AUS","CHN","KOR","TWN"};
        mark(0,mode?428:461,mode?132:118,mode?56:82,MARK_REGION,gold);
        if(mode)inkText(code[mode],490,132,88,56,26,paper);
    } else if(in<0 && sys==4) {
        // An opened console. The later one has a small second stick and two more buttons.
        frame(441,100,118,56,mode?muted:gold);
        box(0,458,109,84,38,3,dim);
        frame(441,162,118,58,mode?muted:gold);
        box(0,474,171,52,37,3,dim);
        box(0,450,174,15,15,7,muted);
        for(int i=0;i<4;++i)box(0,540+(i==0?-6:i==1?6:0),180+(i==2?-6:i==3?6:0),5,5,2,mode?muted:i==0?0x79dfc2:i==1?0xff8270:i==2?0x6fa8ff:0xffc44d);
        if(!mode)box(0,531,169,5,5,2,accent);
    } else if(in<0 && sys==5) {
        mark(0,422,136,44,MARK_CPU,gold);
        for(int i=0;i<5;++i)box(0,480+i*20,194-22-i*14,14,22+i*14,4,i<=mode?i==2?accent:gold:dim);
    } else if(in<0 && sys==6) {
        // Eight blocks of memory: the menu in gray, the rest for the game.
        for(int i=0;i<8;++i) {
            const bool menu=i<(mode?1:3);
            box(0,432+i%4*35,114+i/4*50,30,43,6,menu?dim:mode && i<3?accent:gold);
        }
    } else if(in==0) {
        const bool stick=mode==0 || mode==2, touch=mode<2;
        frame(420,127,72,66,stick?gold:dim);mark(0,437,141,38,MARK_STICK,stick?gold:dim);
        frame(508,127,72,66,touch?gold:dim);mark(0,525,141,38,MARK_STYLUS,touch?gold:dim);
    } else if(in==1) {
        box(0,445,104,111,111,55,dim);box(0,448,107,105,105,52,ink);
        const int r=3+mode*5;
        box(0,500-r,159-r,2*r+1,2*r+1,r,0x6b4a22);
        box(0,496,155,9,9,4,gold);
    } else if(in==2) {
        mark(0,426,130,58,MARK_MIC,mode?gold:muted);
        constexpr int wave[]={20,44,64,36,52};
        for(int i=0;i<5;++i){const int b=mode?wave[i]:6;box(0,499+i*16,159-b/2,8,b,4,mode?accent:dim);}
    } else if(in==3) {
        for(int i=0;i<5;++i)mark(0,418+i*33,142,33,MARK_PLAY,i<=mode?gold:dim);
    } else if(in==4) {
        // The same sound: pressed together, or at its own pace with some left out.
        constexpr int wave[]={18,46,70,40,58,24,50,66,34,20,44,62};
        for(int i=0;i<12;++i) {
            if(mode && i%2)continue;
            box(0,427+i*12+(mode?2:0),159-wave[i]/2,mode?12:7,wave[i],3,mode?accent:gold);
        }
    } else if(in==5) {
        mark(0,mode?428:462,mode?127:121,mode?66:76,MARK_TILT,mode?gold:muted);
        static const char* key[]={"","R2","L2","L3","R3"};
        if(mode){box(0,512,140,60,40,10,gold);inkText(key[mode],512,140,60,40,21,ink);}
    }
    return true;
}
