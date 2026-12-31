// SPDX-License-Identifier: GPL-3.0-or-later
#include <cassert>
#include <cstdio>
#include "video_core/rasterizer_cache/peel_bottom.h"
#include "video_core/peel_vert.h"

using namespace PeelGL;
struct Screen {
    u32 address_left1{},address_left2{},address_right1{},address_right2{},width{},height{};
};
struct Image {
    u32 addr{},width{},height{},stride{},pixel_format{};
    bool is_tiled{},reduced_scale{},half_scale_x{},half_scale_y{};
    Common::ResolutionScale res_scale{};
    u32 BytesInPixels(u32 pixels) const { return pixels * 2; }
};

static void targets() {
    BottomTargets b;
    Screen top{1,2,3,4,240,400},bottom{5,6,0,0,240,320};
    assert(b.SetScreens(top,bottom));
    assert(!b.SetScreens(top,bottom));
    Image lo{20,240,320,240,1,true},hi{21,240,400,240,1,true};
    Image dst{5,240,320,240,1},upper{1,240,400,240,1};
    bool changed=false;
    assert(!b.Matches(lo) && !b.Upper3D(hi,true));
    assert(b.Transfer(lo,dst,changed) && changed && b.Matches(lo));
    assert(!b.Transfer(hi,upper,changed));
    assert(!b.Matches(hi) && !b.Upper3D(hi,false) && b.Upper3D(hi,true));
    assert(b.Upper3D(hi,false)); // later UI pass into same 3D surface
    assert(!b.Transfer(lo,upper,changed));
    assert(!b.Matches(lo) && !b.Upper3D(lo,true)); // shared, bottom to top
    assert(b.Transfer(hi,dst,changed));
    assert(!b.Matches(hi) && !b.Upper3D(hi,true)); // shared, top to bottom
    Image doubled{22,480,400,480,1,true};
    {
        BottomTargets cropped;
        cropped.SetScreens(top,bottom,true);
        Image window{23,480,400,512,1,true}, fb{23,512,400,512,1,true};
        Image parent{23,512,512,512,1,true};
        cropped.VertCrop(window,parent,dst,changed);
        assert(!cropped.Upper3D(fb,true));
        for (int frame=0;frame<180;++frame) {
            cropped.Tick();
            cropped.VertCrop(window,frame%60<10 ? fb : parent,upper,changed);
            assert(cropped.Upper3D(fb,true) && !cropped.Matches(parent,true));
        }
        for (int i=0;i<5;++i) cropped.Tick();
        assert(!cropped.Upper3D(fb,true));
        ++window.addr;
        cropped.VertCrop(window,parent,upper,changed);
        assert(!cropped.Upper3D(fb,true));
    }
    assert(!b.Upper3D(doubled,true) && !b.Matches(doubled,true));
    assert(!b.Transfer(doubled,upper,changed));
    assert(b.Upper3D(doubled,true) && b.Matches(doubled,true));
    assert(b.Transfer(doubled,dst,changed));
    assert(!b.Upper3D(doubled,true) && !b.Matches(doubled,true));
    for (int i=0;i<5;i++) b.Tick();
    assert(b.Transfer(lo,dst,changed) && b.Matches(lo));
    bottom.address_left1=1;
    assert(b.SetScreens(top,bottom));
    assert(!b.IsOutput(1) && !b.Matches(lo));
    assert(!b.Transfer(lo,upper,changed) && !b.Upper3D(lo,true));
    hi.half_scale_x=true;
    ApplyUpperScale(hi,1.75f);
    assert(hi.res_scale.Steps()==7 && !hi.reduced_scale && hi.half_scale_x && !hi.half_scale_y);
    hi.half_scale_y=true;
    ApplyUpperScale(hi,0.75f);
    assert(hi.res_scale.IsNative() && hi.reduced_scale && hi.half_scale_x && hi.half_scale_y);
    lo.half_scale_x=lo.half_scale_y=true;
    ApplyBottomScale(lo,0.75f);
    assert(lo.reduced_scale && !lo.half_scale_x && !lo.half_scale_y);
    ApplyBottomScale(lo,1.f);
    assert(!lo.reduced_scale);
    puts("PASS separate targets, depth persistence, both sharing orders, expiry and alias guard");
}

static void rotatingScreens() {
    BottomTargets b;
    auto& c=dynamicScale;
    c.begin(2,0,true);
    Screen top{1,2,0,0,240,400},bottom{5,6,0,0,240,320};
    Image map{20,240,320,240,1,true}, scene{20,256,416,256,1,true};
    Image dst{5,240,320,240,1},upper{1,240,400,240,1};
    bool changed=false;
    b.SetScreens(top,bottom);
    {
        BottomTargets padded;
        Image out{0x10000,256,416,256,1};
        Screen lcd{0x12000,0,0,0,240,400};
        padded.SetScreens(lcd,bottom,true);
        auto wrong = out;
        wrong.addr += 2;
        padded.VertTransfer(scene,wrong,changed);
        assert(!padded.Upper3D(scene,true));
        padded.VertTransfer(map,out,changed);
        assert(!padded.Upper3D(map,true));
        padded.VertTransfer(scene,out,changed);
        bool inset = false;
        assert(padded.Upper3D(scene,true,&inset) && inset);
        for(int i=0;i<5;i++) padded.Tick();
        assert(!padded.Upper3D(scene,true));
        Screen shared{0x12000,6,0,0,240,320};
        padded.SetScreens(lcd,shared,true);
        padded.VertTransfer(scene,out,changed);
        assert(!padded.Upper3D(scene,true));
    }
    assert(!b.Upper3D(scene,true)); // size alone is not enough
    assert(b.Transfer(map,dst,changed));
    assert(!b.Upper3D(scene,false) && b.Upper3D(scene,true));
    assert(b.Upper3D(scene,false) && b.Matches(map) && !b.Matches(scene));
    assert(!b.Upper3D(map,true));
    top.address_left1=3;
    bottom.address_left1=7;
    b.SetScreens(top,bottom);
    assert(b.LowerOutput(dst) && b.UpperOutput(upper));
    dst.is_tiled=true;
    assert(!b.LowerOutput(dst));
    dst.is_tiled=false;
    bottom.address_left1=1;
    b.SetScreens(top,bottom);
    assert(!b.UpperOutput(upper) && !b.IsOutput(1));
    for(int i=0;i<6;i++) b.Tick();
    assert(!b.LowerOutput(dst) && !b.Matches(map) && !b.Upper3D(scene,true));
    c={};
    BottomTargets fixed;
    top.address_left1=1;
    bottom.address_left1=5;
    assert(fixed.SetScreens(top,bottom,true));
    assert(fixed.Transfer(map,dst,changed));
    assert(!fixed.Transfer(scene,upper,changed));
    top.address_left1=3;
    bottom.address_left1=7;
    assert(fixed.SetScreens(top,bottom,true));
    assert(fixed.Matches(map) && !fixed.Matches(scene) && fixed.IsOutput(dst.addr));
    ApplyBottomScale(dst,0.75f);
    assert(fixed.AtLowerScale(dst,0.75f) && !fixed.AtLowerScale(dst,1.f));
    assert(!fixed.AtLowerScale(upper,1.f) && !fixed.AtLowerScale(map,1.f));
    Image scaled=map;
    ApplyBottomScale(scaled,1.f);
    assert(fixed.WholeSource(scaled,map) && fixed.ExactLower(map,scaled,1.f));
    assert(!fixed.ExactLower(map,scaled,1.5f));
    scaled.height+=8;
    assert(!fixed.WholeSource(scaled,map) && !fixed.ExactLower(map,scaled,1.f));
    scaled=map;
    scaled.addr+=8;
    assert(!fixed.ExactLower(map,scaled,1.f));
    dst.half_scale_x=true;
    assert(!fixed.AtLowerScale(dst,0.75f));
    puts("PASS rotated LCD outputs, padded upper depth and distinct map at one address");
}

static void verticalExpansion() {
    assert(TopViewport(240,400,0,0,240,400));
    assert(TopViewport(480,400,0,0,480,400));
    assert(TopViewport(512,400,0,0,480,400));
    assert(!TopViewport(512,512,0,0,480,400));
    assert(!TopViewport(512,400,0,0,480,320));
    assert(!TopViewport(512,400,0,0,512,400));
    assert(!TopViewport(480,400,0,0,240,400));
    assert(!TopViewport(480,400,1,0,481,400));
    assert(!TopViewport(480,320,0,0,480,320));
    assert(TopViewport(256,416,8,8,248,408));
    assert(TopViewport(256,512,0,0,240,400));
    assert(!TopViewport(240,400,0,0,240,320));
    assert(!TopViewport(240,320,0,0,240,320));
    assert(!TopViewport(256,256,0,0,256,256));
    assert(SplitProjection(10.f/3.f,-1.f,0.f));
    assert(SplitProjection(10.f/3.f,1.f,0.f));
    assert(!SplitProjection(5.f/3.f,1.f,0.f));
    assert(!SplitProjection(10.f/3.f,0.f,0.f));
    assert(!SplitProjection(10.f/3.f,1.f,0.5f));
    VertScene preview;
    for(int frame=0;frame<18;frame++) {
        for(int draw=0;draw<30;draw++) preview.observe(1024,VertLayout::Doubled);
        for(int draw=0;draw<96;draw++) preview.observe(1024,VertLayout::Inset);
        preview.tick(1);
        assert(!preview.active);
    }
    for(int frame=0;frame<6;frame++) {
        for(int draw=0;draw<40;draw++) preview.observe(12,VertLayout::Doubled);
        preview.tick(1);
    }
    assert(preview.active);
    // A sparse doubled world and held frames can follow a dense pass.
    for (int frame=0;frame<240;frame++) {
        if (!(frame%2)) {
            for (int draw=0;draw<21;draw++) preview.observe(12,VertLayout::Doubled);
            preview.flat=true;
        }
        preview.tick(1);
        assert(preview.active);
    }
    for (int frame=0;frame<110;frame++) {
        preview.tick(1);
        assert(preview.active);
    }
    // Sustained flat menus still exit. A short result animation must
    // not immediately expand the panel again.
    for (int frame=0;frame<48;frame++) {
        for (int draw=0;draw<15;draw++) preview.observe(100,VertLayout::Doubled);
        preview.flat=true;
        preview.tick(1);
    }
    assert(!preview.active);
    for (int frame=0;frame<140;frame++) {
        for (int draw=0;draw<52;draw++) preview.observe(12,VertLayout::Doubled);
        preview.tick(1);
        assert(!preview.active);
    }
    for (int frame=0;frame<18;frame++) {
        preview.flat=true;
        preview.tick(1);
        assert(!preview.active);
    }
    for (int frame=0;frame<186;frame++) {
        for (int draw=0;draw<40;draw++) preview.observe(12,VertLayout::Doubled);
        preview.tick(1);
        assert(preview.active==(frame==185));
    }
    for (int frame=0;frame<120;frame++) {
        for (int draw=0;draw<15;draw++) preview.observe(100,VertLayout::Doubled);
        preview.flat=true;
        preview.tick(1);
        assert(preview.active==(frame<47));
    }
    for (int frame=0;frame<30;frame++) {
        for (int draw=0;draw<40;draw++) preview.observe(12,VertLayout::Doubled);
        preview.tick(1);
        assert(preview.active==(frame==29));
    }
    // Only an established mixed scene gets an extended grace period.
    for (int frame=0;frame<240;frame++) {
        for (int draw=0;draw<40;draw++) preview.observe(12,VertLayout::Doubled);
        preview.flat=true;
        preview.tick(1);
    }
    for (int frame=0;frame<480;frame++) {
        preview.flat=true;
        preview.tick(1);
        assert(preview.active==(frame<479));
    }
    preview.tick(0);
    assert(!preview.active);
    preview.tick(2);
    assert(preview.active);
    VertScene inset;
    for(int frame=0;frame<120;frame++) {
        const int draws = frame < 6 ? 160 : 3;
        for(int draw=0;draw<draws;draw++) inset.observe(12,VertLayout::Inset);
        inset.tick(1);
        if(frame>=5) assert(inset.active);
    }
    VertScene scene;
    for (int i=0;i<300;++i) { scene.tick(1); assert(!scene.active); }
    scene.observe(100);
    for (int i=0;i<10;++i) { scene.tick(1); assert(!scene.active); }
    for (int i=0;i<6;++i) {
        scene.observe(12);
        scene.observe(12);
        scene.tick(1);
        assert(scene.active==(i==5));
        if (i<5) scene.tick(1);
    }
    for (int i=0;i<89;++i) { scene.tick(1); assert(scene.active); }
    scene.tick(1);
    assert(!scene.active);
    scene.tick(2);
    assert(scene.active);
    scene.tick(0);
    assert(!scene.active);

    struct Vertex { struct { float x,y,z,w; } position; };
    std::array<Vertex,12> glyphs{};
    for (auto& v : glyphs) v.position={0.4f,0.7f,0,1};
    glyphs[0].position={0.2f,0.4f,0,1};
    assert(FlatOverlay(glyphs));
    glyphs[7].position.w=0.8f;
    assert(!FlatOverlay(glyphs));
    glyphs[7].position.w=1;
    glyphs[0].position.y=-1.1f;
    assert(!FlatOverlay(glyphs));
    assert(!OverlayBounds(-1.f,1.f,-0.3f,0.3f));
    assert(!OverlayBounds(0.f,0.3f,-1.f,1.f));
    assert(CoversPanel(-1.f,1.f,-1.f,1.f) && !CoversPanel(-1.f,1.f,-0.5f,1.f));
    {
        // The bloom of a frame: a shadow map, the world, the picture copied out, small quads
        // and copies of them, one quad over the panel, then the icons and the display.
        VertCompose bloom;
        for (int frame=0;frame<3;++frame) {
            bloom.target(0x18000000,0x68000);
            bloom.copied(0x18028000,true);bloom.scene();assert(!bloom.keeps());
            bloom.copied(0x18000000,true);assert(bloom.keeps());
            bloom.copied(0x18060000,true);assert(bloom.keeps());
            bloom.finish(true);assert(!bloom.keeps());
            bloom.copied(0x18004000,false);
        }
        // A copy kept for the next frame changes nothing. Neither does one of another buffer.
        bloom.copied(0x18000000,true);bloom.copied(0x18004000,false);
        bloom.copied(0x18068000,true);assert(!bloom.keeps());
        bloom.copied(0x18000000,true);assert(bloom.keeps());
        // Icons over a copied picture: kept in the first frame only.
        bloom.copied(0x18004000,false);
        bloom.copied(0x18000000,true);assert(!bloom.keeps());
        bloom.finish(true);
        bloom.copied(0x18000000,true);assert(bloom.keeps());
    }
    {
        FlatMix mix;
        mix.longer=16;mix.shorter=5;mix.tick();assert(mix.fixed);
        mix.tick();assert(mix.fixed); // No flat draws: a held 30 Hz frame
        mix.longer=9;mix.shorter=5;mix.tick();assert(!mix.fixed);
        mix.longer=7;mix.tick();assert(!mix.fixed);
    }
    for (int i=0;i<60;++i) {
        if (!(i%4)) scene.observe(100);
        scene.tick(1);
        assert(!scene.active);
    }
    for (int i=0;i<12;++i) {
        if (!(i%2)) scene.observe(30);
        scene.tick(1);
    }
    assert(scene.active);
    for (int i=0;i<17;++i) { scene.flat=true; scene.tick(1); assert(scene.active); }
    scene.observe(60);
    scene.flat=true;
    scene.tick(1);
    for (int i=0;i<17;++i) { scene.flat=true; scene.tick(1); assert(scene.active); }
    scene.flat=true;
    scene.tick(1);
    assert(!scene.active);
    for (int i=0;i<6;++i) { scene.observe(48); scene.tick(1); }
    assert(scene.active);
    // A live 3D scene under a full-screen, tiled pause layer. A compact
    // counter strip must not produce the same evidence.
    for (int i=0;i<25;++i) {
        scene.observe(256);
        scene.flat=true;
        for (int n=0;n<48;++n) scene.layer.add(-.2f,.2f,-1.f,1.f);
        scene.tick(1);
        assert(scene.active && !scene.layered);
    }
    for (int i=0;i<18;++i) {
        scene.observe(256);
        scene.flat=true;
        scene.layer.add(-1,1,-1,1);
        for (int n=0;n<11;++n) scene.layer.add(-.2f,.2f,-.5f,.5f);
        scene.tick(1);
        assert(scene.layered && scene.active==(i<17));
        scene.observe(60); // background updates at twice the panel rate
        scene.tick(1);
        assert(scene.layered && scene.active==(i<17));
    }
    for (int i=0;i<7;++i) { scene.observe(60); scene.tick(1); }
    assert(scene.active && !scene.layered);
    puts("PASS flat batches, perspective rejection, dense scene votes, layered pause and re-entry");

    // Rotation history for Vert+ must work even with both scales fixed.
    assert(!dynamicScale.mode);
    BottomTargets upper;
    Screen top{1,2,0,0,240,400}, bottom{3,4,0,0,240,320};
    upper.SetScreens(top,bottom,true);
    upper.SetScreens(Screen{5,6,0,0,240,400},bottom,true);
    Image color{11,240,400,240,1,true}, dst{1,240,400,240,1};
    bool changed=false;
    assert(upper.UpperOutput(dst));
    upper.Transfer(color,dst,changed);
    assert(changed && upper.Upper3D(color,true));
    upper.Transfer(color,Image{3,240,320,240,1},changed);
    assert(!upper.Upper3D(color,true) && !upper.Matches(color,true));
    puts("PASS Vert+ rotated LCDs, shared targets, menu fallback, hysteresis and overrides");
}

int main() {
    verticalExpansion();
    targets();
    rotatingScreens();
    auto& c=dynamicScale;
    uint64_t now=100;
    auto frames=[&](int n,bool pending,unsigned age=17000,bool lower=true,bool upper=true) {
        for (int i=0;i<n;++i) {
            now+=84000;
            if (lower) c.bottom(now);
            c.upperWork=upper;
            c.sample(now,age,pending);
        }
    };
    unsetenv("PEEL_BOTTOM_MIN");
    unsetenv("PEEL_TOP_MIN");
    unsetenv("PEEL_BOTTOM_SCALE");
    c.begin(2,now,true);
    frames(800,true);
    assert(c.topSteps()==4 && c.bottomSteps()==3 && c.changes==1);
    frames(800,false);
    assert(!c.level && c.changes==2);
    setenv("PEEL_BOTTOM_SCALE","0.75",1);
    for (const auto& [value,minimum] : {std::pair{"0.75",3u},{"1",4u},{"1.25",5u},{"1.5",6u},{"bad",4u},{"2",4u}}) {
        setenv("PEEL_TOP_MIN",value,1);
        for (unsigned max=4;max<=8;++max) {
            c.begin(2,now,true,max*0.25f);
            now+=4000000;
            c.upperWork=true;
            assert(c.needsProbe(now)==(max>minimum));
            frames(1200,true,17000,false);
            assert(c.topSteps()==std::min(max,minimum) && c.bottomSteps()==3);
            assert(c.changes==max-c.topSteps() && !c.lowerReduced);
            frames(1200,false,17000,false);
            assert(!c.level && c.topSteps()==max && c.bottomSteps()==3);
        }
    }
    for (int mode:{1,2}) {
        for (const auto& [value,minimum] : {std::pair{"0.75",3u},{"1",4u},{"1.25",5u},{"1.5",6u},{"bad",3u}}) {
            setenv("PEEL_BOTTOM_MIN",value,1);
            for (unsigned max=4;max<=8;++max) {
                setenv("PEEL_BOTTOM_SCALE","0.75",1);
                c.begin(mode,now,true,max*0.25f);
                assert(c.bottomSteps()==std::min(max,minimum));
                frames(1200,true);
                assert(c.bottomSteps()==std::min(max,minimum) && !c.lowerReduced);
                setenv("PEEL_BOTTOM_SCALE","0",1);
                c.begin(mode,now,true,max*0.25f);
                frames(1500,true);
                assert(c.bottomSteps()==std::min(max,minimum));
                frames(1500,false);
                assert(c.bottomSteps()==max && !c.level);
            }
        }
    }
    unsetenv("PEEL_BOTTOM_MIN");
    puts("PASS per-title lower floors, shared cap override, clamp and recovery");
    puts("PASS native default, top floor choices, invalid values, ceiling clamp and recovery");
    setenv("PEEL_TOP_MIN","0.75",1);
    setenv("PEEL_BOTTOM_SCALE","1.5",1);
    c.begin(0,now,true);
    assert(BottomScale()==1.5f && !c.mode && !c.needsProbe(now));
    c.begin(2,now,true);
    c.bottom(now);
    assert(!c.needsProbe(now)); // startup hold
    now+=4000000;
    assert(!c.needsProbe(now)); // stale bottom
    c.bottom(now);
    assert(c.needsProbe(now));
    frames(12,true);
    c.blocked=true;
    assert(!c.needsProbe(now) && !c.samples && !c.blocked);
    now+=1499999;
    c.bottom(now);
    assert(!c.needsProbe(now));
    assert(c.needsProbe(++now));
    frames(24,true);
    assert(c.level==1 && !c.needsProbe(now));
    now+=8000000;
    assert(c.needsProbe(now));
    frames(24,false,17000,false);
    assert(!c.level && !c.failed);
    puts("PASS no GPU probes during holds, no stale votes, recovery without a lower target");
    c.begin(2,now,false);
    assert(c.status()==16 && BottomScale()==1.5f);
    c.begin(2,now,true);
    assert(BottomScale()==1.f);
    frames(40,true);
    assert(!c.level); // launch grace
    frames(200,true,17000,false,false);
    assert(!c.level); // no independent evidence
    frames(200,false,35000);
    assert(!c.level); // CPU late, GPU done
    for (int i=0;i<150;++i) {
        c.blocked=i%10==0;
        frames(1,true);
    }
    assert(!c.level); // shader delays
    frames(150,true,160000);
    assert(!c.level); // oversized gaps
    frames(55,true);
    assert(c.level==1 && BottomScale()==0.75f && c.changes==1);
    frames(40,true);
    assert(c.level==1); // cooldown
    frames(180,true,18000,true,false);
    assert(c.level==1); // no eligible upper 3D
    frames(50,true);
    assert(c.level==2 && (c.status()&12)==12 && c.changes==2);
    frames(127,false);
    assert(c.level==1);
    frames(132,false);
    assert(!c.level && c.changes==4 && (c.status()>>16)==4 && BottomScale()==1.f);
    c.begin(2,now,true);
    now+=4000000;
    for (int i=0;i<24;i++) frames(1,true,17000,i%3==0,false);
    assert(c.level==0); // eight distinct observations, not 24
    frames(24,true);
    assert(c.level==1);
    assert(!c.needsProbe(now));
    now+=8000000;
    frames(24,false,33333,false);
    assert(c.level==1 && c.recoveryWindow);
    frames(1,true,17000,false);
    frames(23,false,33333,false);
    assert(!c.recoveryWindow && c.level==1);
    frames(24,false,33333,false);
    c.blocked=true;
    assert(!c.needsProbe(now) && !c.recoveryWindow);
    now+=1500000;
    assert(c.needsProbe(now));
    frames(48,false,42000,false);
    assert(c.level==1);
    frames(47,false,33333,false);
    assert(c.level==1);
    frames(1,false,33333,false);
    assert(!c.level);
    puts("PASS distinct bottom draws, interrupted recovery and two clean 30 Hz windows");
    c.begin(1,now,true);
    frames(500,true);
    assert(c.level==1 && c.changes==1);
    c.begin(0,now,true);
    assert(BottomScale()==1.5f);
    // A cap below the internal resolution is the starting point, not a recorded drop.
    setenv("PEEL_BOTTOM_SCALE","0.75",1);
    c.begin(1,now,true);
    now+=4000000;
    c.bottom(now);
    assert(BottomScale()==0.75f && !c.needsProbe(now));
    frames(200,true);
    assert(!c.level && !c.changes && !c.lowerReduced && !c.upperReduced);
    c.begin(2,now,true);
    assert(((c.status()>>8)&255)==0x34 && !(c.status()&(4|8|64|128)));
    c.upperWork=true;
    assert(!c.needsProbe(now)); // warmup does not retain this draw
    now+=4000000;
    assert(!c.needsProbe(now));
    c.upperWork=true;
    assert(c.needsProbe(now));
    frames(48,false,85000,false); // a slow CPU with a completed fence
    assert(!c.level && !c.changes);
    frames(11,true,85000,false);
    frames(13,false,17000,false);
    assert(!c.level); // fewer than 12 long waits
    frames(12,true,31999,false);
    frames(12,false,17000,false);
    assert(!c.level); // ordinary pressure still needs 16 votes
    frames(11,true,85000,false);
    assert(!c.needsProbe(now+250000) && c.samples==11);
    now+=250001;
    assert(!c.needsProbe(now) && !c.samples && !c.upperLong);
    // At low FPS the fence is resolved after the next submission deadline.
    // The second needsProbe() in the same tick must not reset the evidence.
    for (int i=0;i<24;i++) {
        c.upperWork=true;
        now+=85000;
        assert(c.needsProbe(now));
        now+=85000;
        c.sample(now,85000,i%2==0);
        assert(!c.needsProbe(now));
    }
    assert(c.topDrop==1 && !c.bottomDrop());
    assert(!c.needsProbe(now)); // real render ticks continue through the hold
    now+=8000000;
    assert(c.needsProbe(now));
    frames(24,false,17000,false);
    assert(!c.level);
    c.begin(2,now,true);
    now+=4000000;
    frames(15,true,17000,false);
    frames(9,true,17000,false,false);
    assert(!c.level); // insufficient upper work during pressure
    frames(16,true,17000,false);
    frames(8,false,17000,false,false);
    assert(c.topScale()==0.75f && BottomScale()==0.75f && c.level==1);
    assert(c.upperReduced && !c.lowerReduced && c.changes==1);
    Image target{};
    assert(!IsAdaptiveScale(target));
    ApplyUpperScale(target,c.topScale());
    assert(IsAdaptiveScale(target));
    assert(!c.needsProbe(now));
    now+=8000000;
    assert(c.needsProbe(now));
    frames(24,false,17000,false,false);
    assert(c.topScale()==1.f && BottomScale()==0.75f && !c.level && c.changes==2);
    assert(!IsAdaptiveScale(target));
    setenv("PEEL_BOTTOM_SCALE","1",1);
    c.begin(2,now,true,1.5f);
    frames(1800,true);
    assert(c.topScale()==0.75f && BottomScale()==0.75f && c.changes==4);
    frames(1800,false);
    assert(c.topScale()==1.5f && BottomScale()==1.f && c.changes==8);
    unsetenv("PEEL_BOTTOM_SCALE");
    c.begin(2,now,true);
    frames(200,true,17000,false);
    assert(c.topScale()==0.75f && BottomScale()==1.f && c.changes==1);
    frames(200,false,17000,false,false);
    assert(c.topScale()==1.f && BottomScale()==1.f && !c.level);
    puts("PASS manual bottom limits, separate upper pressure and bounded recovery");
    for (unsigned maximum=4;maximum<=8;++maximum) {
        for (int mode : {1,2}) {
            c.begin(mode,now,true,maximum*0.25f);
            auto verify=[&](unsigned top,unsigned bottom) {
                assert(c.topScale()==top*0.25f && BottomScale()==bottom*0.25f);
                assert(((c.status()>>8)&15)==top && ((c.status()>>12)&15)==bottom);
                assert(bool(c.status()&4)==(bottom<maximum));
                assert(bool(c.status()&8)==(top<maximum));
            };
            const unsigned limit=(maximum-3)*mode;
            for (unsigned step=0;step<=limit;++step) {
                verify(maximum-(mode==2?step/2:0),maximum-(mode==2?(step+1)/2:step));
                auto previous=c.changes;
                for (int frame=0;frame<200 && previous==c.changes;++frame) frames(1,true);
            }
            assert(c.changes==limit);
            frames(1800,false);
            verify(maximum,maximum);
            assert(c.changes==limit*2 && !c.level);
            frames(1800,true,17000,true,false);
            verify(maximum,3); // With no independent upper 3D target, only reduce the bottom.
            frames(1800,false);
            verify(maximum,maximum);
        }
    }
    setenv("PEEL_BOTTOM_SCALE","1.5",1);
    for (float bad : {0.75f,1.1f,2.25f}) {
        c.begin(2,now,true,bad);
        assert(!c.mode && c.failed && BottomScale()==1.5f);
    }
    puts("PASS 1x to 2x ceilings, independent quarter steps, 0.75x floor, live status and recovery");
    puts("PASS fixed fallback, CPU and shader holds, warmup, 1/1 -> 1/.75 -> .75/.75, recovery and lower-only cap");
}
