// SPDX-License-Identifier: GPL-3.0-or-later
// Included in View. The grid of games on the upper screen: where the tiles are, and on a display
// that can be touched there, pages that follow the finger.
struct Shelf { int columns,rows,tile,pitch,step,left,top; };
int topUnits() const {return int(topH/scale);}
// A phone held upright has room for more than the 480 units of a panel. Use it for larger tiles.
bool tall() const {return topUnits()>=560;}
int gridRows() const {return tall()?std::max(1,(topUnits()-175)/200):2;}
Shelf shelf(int columns,int n) const {
    const bool large=tall();
    Shelf g{columns,gridRows(),large?160:110,large?200:columns==4?150:136,large?200:146,0,139};
    g.left=320-((columns-1)*g.pitch+g.tile)/2+(n<columns?(columns-n)*g.pitch/2:0);
    g.top+=large?(g.rows-std::min(g.rows,(n+columns-1)/columns))*g.step/2:n<=columns?72:0;
    return g;
}
void paintShelf(const Catalog& m,int start,bool selected) {
    const int n=int(m.visible.size());
    const auto g=shelf(m.columns,n);
    const int size=tall()?18:15,nameW=g.pitch-12;
    for(int i=start;i<std::min(start+m.page(),n);i++) {
        int id=m.visible[i];
        auto& game=m.games[id];
        int x=g.left+g.pitch*((i-start)%g.columns), y=g.top+g.step*((i-start)/g.columns);
        const int nameX=x+g.tile/2-nameW/2;
        bool sel=selected && i==m.cursor;
        if(sel) {
            box(0,x-6,y-6,g.tile+12,g.tile+12,24,gold);
            box(0,x-3,y-3,g.tile+6,g.tile+6,21,ink);
        }
        if(game.builtIn) picture(0,logo,x,y,g.tile,18);
        else picture(0,artwork.get(id,game,m.keys[id]),x,y,g.tile,18);
        if(m.star(id)) {
            box(0,x+g.tile-31,y+5,26,26,13,0x191a20);
            star(0,x+g.tile-26,y+10,16,0xffc44d);
        }
        if(sel && !m.searching) title(0,game.title,nameX,y+g.tile+6,size,nameW,gold,ink);
        else textAt(0,game.title,nameX,y+g.tile+6,size,sel?gold:paper,nameW,1);
    }
}
// Position in the list of the game at a place in 640-unit coordinates, or -1.
int shelfHit(const Catalog& m,int x,int y) const {
    const int n=int(m.visible.size());
    if(!n) return -1;
    const auto g=shelf(m.columns,n);
    const int dx=x-g.left+(g.pitch-g.tile)/2, dy=y-g.top+6;
    if(dx<0 || dy<0 || dx>=g.pitch*g.columns || dy>=g.step*g.rows) return -1;
    const int i=m.cursor/m.page()*m.page()+dy/g.step*g.columns+dx/g.pitch;
    return i<n?i:-1;
}
static bool onShelf(const Catalog& m) {
    const int s=sceneFor(m);
    return s<Catalog::installs || s==20;
}

// The page under the finger (here) and the one that comes into view (there).
struct Pull {
    bool on=false,loose=false,turned=false;
    int at=0,from=0,side=0;
    int64_t since=0;
    vector<uint32_t> here,there;
} pull;
int pullTop() const {return px(128);}
int pullEnd() const {return topH-px(40);}
void grab(vector<uint32_t>& v) const {
    v.assign(panels[0].begin()+size_t(pullTop())*topW,panels[0].begin()+size_t(pullEnd())*topW);
}
bool hasPage(const Catalog& m,int side) const {
    const int next=(m.cursor/m.page()+side)*m.page();
    return next>=0 && next<int(m.visible.size());
}
// at: how far the page is from its place, in panel pixels.
void pullTo(const Catalog& m,int at) {
    if(!pull.on) {
        pull=Pull{};
        pull.on=true;
        grab(pull.here);
    }
    const int side=at<0?1:at>0?-1:0;
    const bool more=side && hasPage(m,side);
    if(side && side!=pull.side) {
        pull.side=side;
        std::fill(panels[0].begin()+size_t(pullTop())*topW,panels[0].begin()+size_t(pullEnd())*topW,ui(ink));
        if(more) paintShelf(m,(m.cursor/m.page()+side)*m.page(),false);
        grab(pull.there);
    }
    pull.at=more?std::clamp(at,-topW,topW):at/4;
    nextTick=ticks();
}
void letPull(bool turned) {
    pull.loose=true;
    pull.turned=turned;
    pull.from=pull.at;
    pull.since=ticks();
}
void paintPull() {
    if(pull.there.empty()) return;
    const int at=pull.at;
    for(int y=pullTop();y<pullEnd();++y) {
        const size_t row=size_t(y-pullTop())*topW;
        auto dst=panels[0].begin()+size_t(y)*topW;
        const auto a=pull.here.begin()+row,b=pull.there.begin()+row;
        if(at<=0) {
            std::copy(a-at,a+topW,dst);
            std::copy(b,b-at,dst+topW+at);
        } else {
            std::copy(b+topW-at,b+topW,dst);
            std::copy(a,a+topW-at,dst+at);
        }
    }
}
// After the whole screen was drawn: the page that stays has a new look, for example its selection.
void keepPull(const Catalog& m) {
    if(!pull.on) return;
    if(!onShelf(m)) {pull=Pull{};return;}
    grab(pull.turned?pull.there:pull.here);
    paintPull();
    nextTick=ticks();
}
void movePull(int64_t now,banana::Damage& damage) {
    if(!pull.on) return;
    if(pull.loose) {
        const double t=std::min(1.0,(now-pull.since)/180.0),rest=(1-t)*(1-t)*(1-t);
        const int goal=pull.turned?-pull.side*topW:0;
        pull.at=goal+int((pull.from-goal)*rest);
        if(t<1) nextTick=now+8;
    }
    paintPull();
    damage.add(banana::Damage{0,pullTop(),topW,pullEnd()});
    if(pull.loose && now-pull.since>=180) {
        pull=Pull{};
        nextTick=now; // a long title goes on
    }
}
