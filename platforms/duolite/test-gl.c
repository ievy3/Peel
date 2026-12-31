// SPDX-License-Identifier: GPL-3.0-or-later
#include "duo-layout.h"
#include <GLES3/gl31.h>
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void native_modes(GLuint input,GLuint fbo,int top_down) {
    static uint32_t src[480][400], flipped[480][400];
    for(int y=0;y<480;y++)for(int x=0;x<400;x++) {
        unsigned px=0xff000000u | (y>=240?0x450000:0x250000) |
                    (y%240>=120?0xab00:0x3b00) | (x>=200?0x87:0xf6);
        if(top_down)px=0xff000000u | ((x+400*y)*0x2375u & 0xffffffu);
        flipped[479-y][x]=src[y][x]=px;
    }
    glBindTexture(GL_TEXTURE_2D,input);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,400,480,0,GL_RGBA,GL_UNSIGNED_BYTE,top_down?src:flipped);
    for(int upper=0;upper<=1;upper++) {
        int w=upper?1920:1280,h=upper?1080:960,cols=upper?h:w,rows=upper?w:h;
        GLuint out;
        glGenTextures(1,&out);
        glBindTexture(GL_TEXTURE_2D,out);
        glTexStorage2D(GL_TEXTURE_2D,1,GL_RGBA8,cols,rows);
        glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,out,0);
        assert(glCheckFramebufferStatus(GL_FRAMEBUFFER)==GL_FRAMEBUFFER_COMPLETE);
        duo_margins_reset(); // new storage behind the same framebuffer
        size_t bytes=(size_t)w*h*4;
        uint32_t *seen=malloc(bytes), *want=malloc(bytes);
        assert(seen && want);
        for(int lower=0;lower<=1;lower++) {
            struct duo_rect s={lower?40:0,lower?240:0,lower?320:400,240};
            struct duo_rect t=duo_fit(w,h,s.w,s.h,0,0);
            if(upper)assert(t.y==0 && t.h==1080 && t.x==(lower?240:60));
            else assert(t.x==0 && t.w==1280 && t.y==(lower?0:96));
            // The second draw keeps the margins of the first one.
            for(int again=0;again<2;again++) {
                if(top_down)duo_draw_dma(input,fbo,w,h,upper,s,t,0);
                else duo_draw(input,fbo,w,h,upper,s,t,400,480,0);
            }
            glReadPixels(0,0,cols,rows,GL_RGBA,GL_UNSIGNED_BYTE,seen);
            assert(glGetError()==GL_NO_ERROR);
            duo_copy(want,cols,w,h,upper,&src[0][0],400,s,t,0,0xff000000);
            assert(!memcmp(seen,want,bytes));
        }
        free(seen);free(want);glDeleteTextures(1,&out);
    }
    puts("PASS full panel sizes, both screen orders, native margins");
}

int main(void) {
    EGLDisplay d=eglGetPlatformDisplay(EGL_PLATFORM_SURFACELESS_MESA,NULL,NULL);
    assert(eglInitialize(d,NULL,NULL));
    EGLint a[]={EGL_CONTEXT_MAJOR_VERSION,3,EGL_CONTEXT_MINOR_VERSION,1,EGL_NONE};
    EGLContext c=eglCreateContext(d,EGL_NO_CONFIG_KHR,EGL_NO_CONTEXT,a);
    assert(c && eglMakeCurrent(d,0,0,c));
    GLuint textures[2],fbo;
    glGenTextures(2,textures);
    glBindTexture(GL_TEXTURE_2D,textures[0]);
    // GL row zero holds the bottom row of the lower screen.
    uint32_t data[16],expected[16],seen[16];
    for(int i=0;i<16;i++) data[i]=0xff000000|((i+1)<<16)|(30-i);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,4,4,0,GL_RGBA,GL_UNSIGNED_BYTE,data);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
    glBindTexture(GL_TEXTURE_2D,textures[1]);
    glTexStorage2D(GL_TEXTURE_2D,1,GL_RGBA8,4,4);
    glGenFramebuffers(1,&fbo);
    glBindFramebuffer(GL_FRAMEBUFFER,fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,textures[1],0);
    assert(glCheckFramebufferStatus(GL_FRAMEBUFFER)==GL_FRAMEBUFFER_COMPLETE);
    glViewport(1,1,2,2);glEnable(GL_SCISSOR_TEST);glEnable(GL_CULL_FACE);
    glColorMask(0,0,0,0);
    uint32_t upright[16];
    for(int i=0;i<16;i++)upright[i]=data[(3-i/4)*4+i%4];
    for(int rotate=0;rotate<=1;rotate++)for(int screen=0;screen<=1;screen++) {
        struct duo_rect src={0,screen*2,4,2},dst=duo_fit(4,4,4,2,0,0);
        duo_draw(textures[0],fbo,4,4,rotate,src,dst,4,4,0);
        assert(glGetError()==GL_NO_ERROR);
        glReadPixels(0,0,4,4,GL_RGBA,GL_UNSIGNED_BYTE,seen);
        duo_copy(expected,4,4,4,rotate,upright,4,src,dst,0,0xff000000);
        for(int i=0;i<16;i++)assert(seen[i]==expected[i]);
        if(rotate && !screen) assert(seen[1]==data[15] && seen[14]==data[8]);
        if(!rotate && screen) assert(seen[4]==data[4] && seen[11]==data[3]);
        GLint box[4],tex;glGetIntegerv(GL_VIEWPORT,box);glGetIntegerv(GL_TEXTURE_BINDING_2D,&tex);
        assert(glIsEnabled(GL_SCISSOR_TEST)&&glIsEnabled(GL_CULL_FACE));
        assert(box[0]==1&&box[2]==2&&(GLuint)tex==textures[1]);
    }
    uint32_t padded[20]={0};
    duo_copy(padded,5,4,4,0,upright,4,(struct duo_rect){0,0,4,4},
             (struct duo_rect){0,0,4,4},1,0);
    assert(padded[0]==(18<<16|13) && padded[4]==0 && padded[19]==0);
    native_modes(textures[0],fbo,0);
    native_modes(textures[0],fbo,1);
    printf("PASS %s: GLES vs CPU, 4 layouts, crop rows, 270 rotation, pitch, channel order, GL state\n",glGetString(GL_RENDERER));
    eglTerminate(d);
}
