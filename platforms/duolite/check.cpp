// SPDX-License-Identifier: GPL-3.0-or-later
// Built against Peel's actual View, key_bit and the Duo Lite BananaOS KMS backend.
#include "view-base.h"
#include <linux/input.h>
#include <fcntl.h>
#include <sys/ioctl.h>
#include <chrono>
#include <cassert>
#include <array>
#include "key-map.h"
#include "src/scanout.h"
#include "src/touch_geometry.h"

using Clock = std::chrono::steady_clock;
std::string gpu_check(bool vk);
constexpr const char *padName="Retroid Pocket Duo Lite Gamepad";
constexpr const char *buttons[]={"B","Y","SELECT","START","UP","DOWN","LEFT","RIGHT",
    "A","X","L1","R1","L2","R2","L3","R3","F","BACK"};
static int button(int code) {
    return code==BTN_MODE?16:code==BTN_BACK?17:key_bit(code);
}
struct Finger {
    input_absinfo x{},y{};
    int slot=0;
    bool down=false;
    banana::TouchPoint point(int s,int w,int h) const {
        return banana::touchPoint(float(x.value-x.minimum)/(x.maximum-x.minimum),
            float(y.value-y.minimum)/(y.maximum-y.minimum),s?0:270,w,h);
    }
    void update(input_event e) {
        if (e.type!=EV_ABS) return;
        if (e.code==ABS_MT_SLOT) slot=e.value;
        if (slot!=0) return;
        if (e.code==ABS_MT_TRACKING_ID) down=e.value>=0;
        if (e.code==ABS_MT_POSITION_X) x.value=e.value;
        if (e.code==ABS_MT_POSITION_Y) y.value=e.value;
    }
};
struct Device {
    int fd=-1;
    Finger finger;
    ~Device() {if(fd>=0) close(fd);}
};
struct Check {
    Device dev[3]; // top, bottom, built-in pad
    uint32_t held=0,seen=0;
    int axis[4]={};
    string gl,vk;
    void scan() {
        std::error_code ec;
        for(auto& entry:fs::directory_iterator("/dev/input",ec)) {
            auto base=entry.path().filename().string();
            if(base.rfind("event",0)!=0)continue;
            auto sys=fs::canonical(fs::path("/sys/class/input")/base/"device",ec).string();
            int fd=open(entry.path().c_str(),O_RDONLY|O_NONBLOCK|O_CLOEXEC);
            if(fd<0)continue;
            char name[128]={};
            ioctl(fd,EVIOCGNAME(sizeof name-1),name);
            int s=!strcmp(name,padName)?2:sys.find("4c80000.i2c")!=string::npos?1:
                sys.find("4a88000.i2c")!=string::npos?0:-1;
            if(s<0 || dev[s].fd>=0){close(fd);continue;}
            if(s<2) {
                auto& f=dev[s].finger;
                if(ioctl(fd,EVIOCGABS(ABS_MT_POSITION_X),&f.x)<0 ||
                   ioctl(fd,EVIOCGABS(ABS_MT_POSITION_Y),&f.y)<0 ||
                   f.x.maximum<=f.x.minimum || f.y.maximum<=f.y.minimum) {close(fd);continue;}
            }
            dev[s].fd=fd;
            fprintf(stderr,"Input %s connected\n",s==2?"gamepad":s?"bottom":"top");
        }
    }
    void event(int s,input_event e) {
        if(s<2){dev[s].finger.update(e);return;}
        if(e.type==EV_KEY){
            int b=button(e.code);
            if(b<0)return;
            if(e.value)held|=1u<<b;else held&=~(1u<<b);
            seen|=held;
        }
        if(e.type==EV_ABS) {
            const int codes[]={ABS_X,ABS_Y,ABS_RX,ABS_RY};
            for(int i=0;i<4;i++)if(e.code==codes[i])axis[i]=e.value;
        }
    }
    bool exitChord() const { return (held&12)==12; }
    void render(View& v,vector<uint32_t>& top,int tw) {
        for(auto& frame:v.panels)std::fill(frame.begin(),frame.end(),ink);
        auto line=[&](int s,const string& t,int y,int size,uint32_t color) {
            v.rowText(s,t,16,y,36,size,color,608,1);
        };
        v.picture(0,v.logo,274,24,92,18);
        line(0,"Peel   /   Duo Lite",121,30,paper);
        line(0,"기기 점검    01",160,16,gold);
        v.box(0,28,215,584,135,20,0x202126);
        v.rowText(0,"GLES 3",48,230,42,18,muted,110);
        v.rowText(0,gl,158,230,42,20,paper,430);
        v.rowText(0,"Vulkan",48,290,42,18,muted,110);
        v.rowText(0,vk,158,290,42,20,paper,430);
        line(0,"위아래 화면을 터치하고 버튼을 눌러 보세요",365,19,paper);
        line(0,"SELECT + START    종료",416,18,gold);
        line(1,dev[2].fd<0?"게임패드 연결 대기 중":"버튼 및 스틱 테스트",18,23,paper);
        for(int b=0;b<18;b++) {
            int x=23+(b%6)*100,y=80+(b/6)*58;
            bool on=held&(1u<<b),done=seen&(1u<<b);
            v.box(1,x,y,93,48,12,on?gold:done?0x163831:0x272831);
            v.rowText(1,buttons[b],x,y,48,16,on?ink:done?0x79dfc2:paper,93,1);
        }
        for(int j=0;j<2;j++){
            int x=23+j*300;
            v.box(1,x,268,293,74,15,0x202126);
            v.rowText(1,string(j?"R    ":"L    ")+std::to_string(axis[2*j])+"  /  "+
                std::to_string(axis[2*j+1]),x,268,74,20,paper,293,1);
        }
        line(1,"주황색   누르는 중      초록색   입력 확인",353,17,muted);
        line(1,string("터치     위  ")+(dev[0].fd>=0?"연결":"대기")+"      아래  "+
             (dev[1].fd>=0?"연결":"대기"),409,19,gold);
        // The picker has two equal 4:3 canvases. Centre it in the wider logical
        // top frame BEFORE BananaOS rotates that frame to the native scanout.
        top.assign(size_t(tw)*v.h,0x1b1b22);
        for(int y=0;y<v.h;y++)std::copy_n(v.panels[0].data()+y*v.w,v.w,
                                          top.data()+y*tw+(tw-v.w)/2);
        for(int s=0;s<2;s++)if(dev[s].finger.down) {
            int w=s?v.w:tw;
            auto p=dev[s].finger.point(s,w,v.h);
            auto& out=s?v.panels[1]:top;
            for(int y=std::max(0,int(p.y)-23);y<=std::min(v.h-1,int(p.y)+23);y++)
                for(int x=std::max(0,int(p.x)-23);x<=std::min(w-1,int(p.x)+23);x++)
                    if(abs(x-int(p.x))<3 || abs(y-int(p.y))<3)out[y*w+x]=gold;
        }
    }
};

static int selftest() {
    Check state;
    input_event e{};
    int keys[]={BTN_SOUTH,BTN_WEST,BTN_SELECT,BTN_START,BTN_DPAD_UP,BTN_DPAD_DOWN,
        BTN_DPAD_LEFT,BTN_DPAD_RIGHT,BTN_EAST,BTN_NORTH,BTN_TL,BTN_TR,BTN_TL2,
        BTN_TR2,BTN_THUMBL,BTN_THUMBR,BTN_MODE,BTN_BACK};
    e.type=EV_KEY;
    for(int i=0;i<18;i++){
        e.code=keys[i]; e.value=1; state.event(2,e); assert(state.held==(1u<<i));
        e.value=0; state.event(2,e); assert(!state.held);
    }
    assert(state.seen==0x3ffff);
    for(int key:{BTN_START,BTN_SELECT}) {e.code=key;e.value=1;state.event(2,e);}
    assert(state.exitChord());
    e.type=EV_ABS;e.code=ABS_RX;e.value=-400;state.event(2,e);assert(state.axis[2]==-400);
    View v(1280,960,peel::KO);
    vector<uint32_t> top;
    state.gl="GLES test"; state.vk="Vulkan test";
    state.render(v,top,1707);
    assert(top.size()==1707*960 && top.front()==0x1b1b22 && top[213]==ink);
    assert(std::count(v.panels[1].begin(),v.panels[1].end(),gold)>1000);
    vector<uint32_t> pixels(1920*1080);
    // 1707 is the rounded-up width of 960 * 16/9. The last physical
    // column samples floor(1919 * 960 / 1080), not the padding at 1706.
    constexpr int right=1919*960/1080;
    top.front()=1;top[right]=2;top[959*1707+right]=3;top[959*1707]=4;
    banana::fitScanout(reinterpret_cast<uint8_t*>(pixels.data()),1080*4,1080,1920,270,
                       top.data(),1707,960);
    assert(pixels.front()==2 && pixels[1079]==3 && pixels.back()==4 && pixels[1919*1080]==1);
    auto p=banana::touchPoint(0,1,270,1707,960);
    assert(!p.x && !p.y);
    auto q=banana::touchPoint(1,1,0,1280,960);
    assert(q.x==1279 && q.y==959);
    puts("PASS: Peel View, 18 key codes, exit chord, RX, panel rotation and touch geometry");
    return 0;
}

int main(int argc,char** argv) try {
    if(argc==2 && !strcmp(argv[1],"--self-test"))return selftest();
    Check state;
    state.gl=gpu_check(false);
    state.vk=gpu_check(true);
    fprintf(stderr,"GLES pixel check: %s\nVulkan enumeration: %s\n",state.gl.c_str(),state.vk.c_str());
    banana::Display display; string error;
    if(!display.open("DSI-1",error))throw std::runtime_error(error);
    int tw=display.width(0),w=display.width(1),h=display.height();
    fprintf(stderr,"Logical panels %dx%d and %dx%d\n",tw,h,w,h);
    if(tw<w || tw>4096 || w<640 || h<480 || h>2160 || w*3!=h*4)
        throw std::runtime_error("Unexpected panel layout");
    View v(w,h,peel::KO);
    vector<uint32_t> top;
    bool dirty=true;
    auto last=Clock::now(),retry=last;
    while(!state.exitChord() && Clock::now()-last<std::chrono::seconds(120)) {
        if(Clock::now()>=retry){
            if(state.dev[0].fd<0 || state.dev[1].fd<0 || state.dev[2].fd<0){
                state.scan();dirty=true;
            }
            retry=Clock::now()+std::chrono::seconds(2);
        }
        if(dirty && !display.flipPending()) {
            state.render(v,top,tw);
            const uint32_t* frames[]={top.data(),v.panels[1].data()};
            banana::Damage damage[]={{0,0,tw,h},{0,0,w,h}};
            if(!display.present(frames,damage)) throw std::runtime_error("Display update failed");
            dirty=false;
        }
        pollfd fds[4]={{display.pollFd(),POLLIN,0}};
        for(int i=0;i<3;i++)fds[1+i]={state.dev[i].fd,POLLIN,0};
        if(poll(fds,4,100)<0){if(errno==EINTR)continue;throw std::runtime_error("poll failed");}
        if(fds[0].revents&POLLIN)display.handleEvents();
        if(fds[0].revents&(POLLERR|POLLHUP|POLLNVAL))throw std::runtime_error("Display disconnected");
        for(int i=0;i<3;i++) {
            auto& f=fds[i+1];
            if(!f.revents)continue;
            input_event batch[64];
            ssize_t n=read(f.fd,batch,sizeof batch);
            if(n<0 && (errno==EAGAIN || errno==EINTR))continue;
            if(n<=0){
                close(f.fd);state.dev[i].fd=-1;state.dev[i].finger={};
                if(i==2)state.held=0;
            }
            for(int j=0;j<int(n/ssize_t(sizeof batch[0]));j++){
                state.event(i,batch[j]);
                if(batch[j].type==EV_KEY || (i<2 && state.dev[i].finger.down))last=Clock::now();
                if(state.exitChord())return 0;
            }
            dirty=true;
        }
    }
    return 0;
} catch (const std::exception& ex) {
    fprintf(stderr,"Peel Duo Lite: %s\n",ex.what());return 1;
}
