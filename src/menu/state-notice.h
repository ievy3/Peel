// SPDX-License-Identifier: GPL-3.0-or-later
// Top-screen notices run on the render thread. Prepare artwork only when a notice changes.
#pragma once
enum { NOTE_W=480, NOTE_H=88 };
static struct {
    int w,h,dirty,volume;
    unsigned texture,read_fb;
    double until;
    uint32_t pixels[NOTE_W*NOTE_H];
    unsigned char rgba[NOTE_W*NOTE_H*4];
} note;

static int notice_language(void) {
    const char *s=envs("PEEL_MENU_LANGUAGE","en");
    return !strcmp(s,"ko")?1:!strcmp(s,"zh-cn")?2:!strcmp(s,"zh-hant")?3:0;
}
// source: 0 a slot of the player, 1 Undo, 2 the auto-save
// A line break in `custom` makes a small colored line above the main one.
static void notice_render(int loading,int source,int busy,int rc,const char *custom) {
    // The scanout copied for a second operation can still contain the last
    // notice. Cover it completely even if the new text is shorter.
    int old_w=busy && note.until ? note.w : 0;
    int old_h=busy && note.until ? note.h : 0;
    note.w=note.h=note.volume=0; note.until=0;
    int lang=notice_language();
    const char *label=rc?state_message(lang,rc+1):
        busy?(loading?pm_pick(lang,"Loading...","불러오는 중","读取中","讀取中"):
                      pm_pick(lang,"Saving...","저장 중","保存中","儲存中")):
        loading?pm_pick(lang,"Loaded","불러오기 완료","读取完成","讀取完成"):
                pm_pick(lang,"Saved","저장 완료","保存完成","儲存完成");
    char text[256], *head=NULL;
    if (custom) snprintf(text,sizeof text,"%s",custom);
    else if (source) snprintf(text,sizeof text,"%s  /  %s",source==2?pm_pick(lang,"Auto-save","자동 저장","自动存档","自動存檔"):
        pm_pick(lang,"Undo","되돌리기","撤销","復原"),label);
    else snprintf(text,sizeof text,"%s %d  /  %s",pm_pick(lang,"Slot","슬롯","位置","位置"),state_slot+1,label);
    if (!custom) say("State notice %s slot=%d rc=%d",busy?(loading?"loading":"saving"):rc?"failed":loading?"loaded":"saved",source?0:state_slot+1,rc);
    char *main_line=strchr(text,'\n');
    if (main_line) { *main_line++=0; head=text; } else main_line=text;
    if (pm_fonts_open(envs("PEEL_MENU_FONTS","/usr/share/banana"))) return;
    int x,y,w,h; screen_rect(0,&x,&y,&w,&h);
    int px=w>=760?23:w>=540?18:w>=375?13:11;
    int maxw=w-12<NOTE_W?w-12:NOTE_W;
    if (maxw<64) { pm_fonts_close(); return; }
    int hp=px*4/5<9?9:px*4/5, hw=head?pm_text_px(0,0,hp,1,0,0,head,0):0;
    int tw=pm_text_px(0,0,px,1,0,0,main_line,0);
    while (tw+px*2>maxw && px>9) tw=pm_text_px(0,0,--px,1,0,0,main_line,0);
    note.w=((hw>tw?hw:tw)+px*2+1)&~1;
    if (note.w<old_w) note.w=old_w;
    if (note.w>maxw) note.w=maxw&~1;
    int hh=head?hp*3/2:0;                                 // what the small line adds
    note.h=px*2+hh<old_h?old_h:px*2+hh;
    pm_px=note.pixels; pm_W=pm_pitch=note.w; pm_H=note.h; pm_oy=0;
    uint32_t accent=rc?0xff7f72:busy?0xffaf45:0x7ce5bc;
    for(int i=0;i<note.w*note.h;i++) note.pixels[i]=(i%note.w<px/4)?accent:0x202128;
    if(head) pm_text_px(hw<note.w?(note.w-hw)/2:0,px/3+(note.h-2*px-hh)/2,hp,1,accent,255,head,1);
    pm_text_px(tw<note.w?(note.w-tw)/2:0,px/3+hh+(note.h-2*px-hh)/2,px,1,0xfffaf0,255,main_line,1);
    pm_px=NULL;
    pm_fonts_close();
    for(int j=0;j<note.h;j++) for(int i=0;i<note.w;i++) {
        uint32_t v=note.pixels[j*note.w+i];
        unsigned char *o=note.rgba+4*((note.h-1-j)*note.w+i);
        o[0]=v>>16; o[1]=v>>8; o[2]=v; o[3]=255;
    }
    if(!busy) { note.dirty=1; note.until=now()+(rc?2.6:1.6); }
}

// Wait for the display commit. A rejected fit can fall back to Keep aspect.
// Multiple hotkey presses before the next frame only need one label.
static void notice_fit(void) {
    pthread_mutex_lock(&mx);
    int shown=fit_shown, ready=shown==fit_mode;
    pthread_mutex_unlock(&mx);
    if (!ready) return;
    fit_notice_pending=0;
    const char *label=vert_status ? (shown==FIT_STRETCH ? "Vert+ 4:3" : "Vert+ 5:3")
                                  : card_live_value(1,shown,notice_language());
    notice_render(0,0,0,0,label);
}

#include <sys/stat.h>
// BananaOS publishes the final mixer percentage, including headset changes.
// Ignore the existing record at launch. Only read a new, complete volume event.
struct volume_watch {
    const char *path;
    struct timespec stamp;
    double next;
    int value;
    double expires;
};
static int volume_change(struct volume_watch *v,int prime) {
    struct stat st;
    if(!v->path || stat(v->path,&st) || !S_ISREG(st.st_mode))return -1;
    if(st.st_mtim.tv_sec==v->stamp.tv_sec && st.st_mtim.tv_nsec==v->stamp.tv_nsec)return -1;
    if(prime) { v->stamp=st.st_mtim; return -1; }
    FILE *f=fopen(v->path,"r");
    if(!f)return -1;
    char buf[48],tail;
    int pct=-1;
    if(fgets(buf,sizeof buf,f) && strchr(buf,'\n') &&
       sscanf(buf,"volume %3d %c",&pct,&tail)==1 && pct>=0 && pct<=100) {
        v->stamp=st.st_mtim;
        fclose(f);
        return pct;
    }
    fclose(f);
    return -1;
}
static void volume_tick(struct volume_watch *v,double t) {
    if(!v->path || t<v->next)return;
    v->next=t+0.08;
    int value=volume_change(v,0);
    if(value>=0) { v->value=value; v->expires=t+1.8; }
    // A pending change waits for a longer notice instead of being dropped behind it.
    if(v->expires>t && note.until>t && !note.volume && v->expires<note.until+0.3) v->expires=note.until+0.3;
    if(t>=v->expires || fit_notice_pending || (note.until>t && !note.volume))return;
    char label[72];
    snprintf(label,sizeof label,"%s  %d%%",pm_pick(notice_language(),"Volume","음량","音量","音量"),v->value);
    notice_render(0,0,0,0,label);
    note.volume=1;
    v->expires=0;
}

static void notice_prepare(int loading,int source,int busy,int rc) {
    notice_render(loading,source,busy,rc,NULL);
}

// Wait for both panels, copy the displayed frame, then present the progress chip
// before the synchronous state call. Never write into a live scanout buffer.
static int notice_top(int h) {
    int k=FW/200>2 ? FW/200 : 2;
    return fps_on && h/36<9*k ? 9*k : h/36;
}
static int notice_begin(int load,int source,int quick,int resume) {
    struct timespec ts; clock_gettime(CLOCK_REALTIME,&ts); ts.tv_sec++;
    pthread_mutex_lock(&mx);
    while (b_ready>=0 || pending>0) if (pthread_cond_timedwait(&cv,&mx,&ts)) break;
    int src=(pending>0 || b_ready>=0)?-1:b_front;
    meter_break(&meter);
    pthread_mutex_unlock(&mx);
    if (quick) have_picture=0;
    if (src<0) return -1;
    if(resume) notice_render(1,0,1,0,pm_pick(notice_language(),"Resuming...",
        "빠른 이어하기 중","正在快速继续","正在快速繼續"));
    else notice_prepare(load,source,1,0);
    if (!note.w || m_make()) {m_free();return -1;}
    unsigned char *bg=malloc((size_t)FW*FH*4);
    if (!bg) {m_free();return -1;}
    read_frame(src,bg);
    int x,y,w,h; screen_rect(0,&x,&y,&w,&h);
    if (quick && !load) {
        pm_thumb_make(saved_picture.pixels,SLOT_W,SLOT_H,bg,FW,FH,x,y,w,h);
        saved_picture.mode=meter.scale_mode; have_picture=1;
    }
    for(int j=0;j<FH;j++) for(int i=0;i<FW;i++) {
        unsigned char *b=bg+4*((size_t)j*FW+i);
        m_px[m_row(FH-1-j)*m_pitch+i]=(b[0]<<16)|(b[1]<<8)|b[2];
    }
    x+=(w-note.w)/2; y+=notice_top(h);
    if (x>=0 && x+note.w<=FW && y>=0 && y+note.h<=FH) {
        for(int j=0;j<note.h;j++)
            memcpy(m_px+m_row(y+j)*m_pitch+x,note.pixels+j*note.w,note.w*4);
        const char *dump=getenv("PEEL_NOTICE_DUMP");
        if(dump) {
            for(int j=0;j<note.h;j++)
                memcpy(bg+4*((FH-y-note.h+j)*FW+x),note.rgba+4*j*note.w,note.w*4);
            png_write(dump,bg,FW,FH);
        }
    }
    free(bg);
    commit_fb(m_fb);
    return src;
}
static void notice_end(int src) {
    if (src>=0) {commit_game(src);m_free();}
}
static void notice_draw(void) {
    if (!note.until) return;
    if (now()>=note.until) {note.until=0;return;}
    int x,y,w,h; screen_rect(0,&x,&y,&w,&h);
    x+=(w-note.w)/2; y=FH-y-notice_top(h)-note.h;
    if (x<0 || y<0 || x+note.w>FW || y+note.h>FH) return;
    if (vk_direct) {
        if (note.dirty && ov_open(1,x,FH-y-note.h,note.w,note.h)) {
            for (int i=0;i<note.w*note.h;i++) {
                uint32_t v=note.pixels[i];
                ov_layer[1].px[i]=0xff000000u|(v&0xff)<<16|(v&0xff00)|(v>>16&0xff);
            }
            ov_close();
        }
        note.dirty=0;
        return;
    }
    // Imported XRGB scanout textures cannot reliably take RGBA subimage uploads.
    // Upload once to a private RGBA8 texture, then blit only the notice rectangle.
    int reader,writer;
    glGetIntegerv(0x8CAA,&reader); glGetIntegerv(0x8CA6,&writer);
    if (!note.read_fb) glGenFramebuffers(1,&note.read_fb);
    glBindFramebuffer(0x8CA8,note.read_fb);
    if (note.dirty) {
        int tex,pbo,row,skipx,skipy,align;
        glGetIntegerv(0x8069,&tex); glGetIntegerv(0x88EF,&pbo);
        glGetIntegerv(0x0CF2,&row); glGetIntegerv(0x0CF4,&skipx);
        glGetIntegerv(0x0CF3,&skipy); glGetIntegerv(0x0CF5,&align);
        glBindBuffer(0x88EC,0);
        glPixelStorei(0x0CF2,0); glPixelStorei(0x0CF4,0); glPixelStorei(0x0CF3,0); glPixelStorei(0x0CF5,4);
        if (!note.texture) glGenTextures(1,&note.texture);
        glBindTexture(0x0DE1,note.texture);
        glTexParameteri(0x0DE1,0x2801,0x2600);
        glTexImage2D(0x0DE1,0,0x8058,note.w,note.h,0,0x1908,0x1401,note.rgba);
        glFramebufferTexture2D(0x8CA8,0x8CE0,0x0DE1,note.texture,0);
        glBindTexture(0x0DE1,tex);
        glBindBuffer(0x88EC,pbo);
        glPixelStorei(0x0CF2,row); glPixelStorei(0x0CF4,skipx);
        glPixelStorei(0x0CF3,skipy); glPixelStorei(0x0CF5,align);
        note.dirty=0;
        if (glCheckFramebufferStatus(0x8CA8)!=0x8CD5) {
            say("State notice framebuffer unavailable");
            note.until=0;
            glBindFramebuffer(0x8CA8,reader);
            return;
        }
    }
    int scissor=glIsEnabled(0x0C11);
    if(scissor) glDisable(0x0C11);
    glBindFramebuffer(0x8CA9,bufs[cur].fbo);
    glBlitFramebuffer(0,0,note.w,note.h,x,y,x+note.w,y+note.h,0x4000,0x2600);
    glBindFramebuffer(0x8CA8,reader);
    glBindFramebuffer(0x8CA9,writer);
    if(scissor) glEnable(0x0C11);
}
