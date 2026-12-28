// SPDX-License-Identifier: GPL-3.0-or-later
// Sample the emulated image into two independently sized GBM buffers. Drawing
// straight into scanout memory avoids needing MSM plane rotation or reflection.
#include <GLES3/gl31.h>
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "duo-layout.h"

static int has_extension(const char *list,const char *name) {
    if(!list)return 0;
    size_t n=strlen(name);
    for(const char *p=list;(p=strstr(p,name));p+=n)
        if((p==list || p[-1]==' ') && (!p[n] || p[n]==' '))return 1;
    return 0;
}

static PFNEGLCREATESYNCKHRPROC make_sync;
static PFNEGLDESTROYSYNCKHRPROC free_sync;
static PFNEGLDUPNATIVEFENCEFDANDROIDPROC dup_fence;
static PFNEGLWAITSYNCKHRPROC wait_sync;

int duo_sync_setup(void *display,void *(*lookup)(const char *)) {
    PFNEGLQUERYSTRINGPROC query=(PFNEGLQUERYSTRINGPROC)lookup("eglQueryString");
    const char *extensions=query?query(display,EGL_EXTENSIONS):NULL;
    if(!has_extension(extensions,"EGL_ANDROID_native_fence_sync"))return 0;
    make_sync=(PFNEGLCREATESYNCKHRPROC)lookup("eglCreateSyncKHR");
    free_sync=(PFNEGLDESTROYSYNCKHRPROC)lookup("eglDestroySyncKHR");
    dup_fence=(PFNEGLDUPNATIVEFENCEFDANDROIDPROC)lookup("eglDupNativeFenceFDANDROID");
    if(has_extension(extensions,"EGL_KHR_wait_sync"))
        wait_sync=(PFNEGLWAITSYNCKHRPROC)lookup("eglWaitSyncKHR");
    return make_sync && free_sync && dup_fence;
}

int duo_draw_fence(void *display) {
    EGLSyncKHR sync=make_sync(display,EGL_SYNC_NATIVE_FENCE_ANDROID,NULL);
    if(sync==EGL_NO_SYNC_KHR)return -1;
    glFlush();
    int fd=dup_fence(display,sync);
    free_sync(display,sync);
    return fd;
}

// Later GL commands wait on the GPU for this fence. Takes the descriptor over on success.
int duo_wait_fence(void *display,int fd) {
    if(!wait_sync)return 0;
    const EGLint attrs[]={EGL_SYNC_NATIVE_FENCE_FD_ANDROID,fd,EGL_NONE};
    EGLSyncKHR sync=make_sync(display,EGL_SYNC_NATIVE_FENCE_ANDROID,attrs);
    if(sync==EGL_NO_SYNC_KHR)return 0;
    EGLint ok=wait_sync(display,sync,0);
    free_sync(display,sync);
    // The descriptor is gone either way. Report a failed wait to the caller.
    return ok==EGL_TRUE?1:-1;
}

// Import the linear RGBA image once per decoder slot. GLES samples it
// after the producer fence signals. No GBM ownership of the input FD.
void *duo_import(void *(*create)(void*,void*,unsigned,void*,const int*),
                 void (*bind)(unsigned,void*),void *display,int fd,int w,int h,int stride,unsigned *tex) {
    const int attrs[]={
        EGL_WIDTH,w,EGL_HEIGHT,h,EGL_LINUX_DRM_FOURCC_EXT,0x34324241, // DRM_FORMAT_ABGR8888
        EGL_DMA_BUF_PLANE0_FD_EXT,fd,EGL_DMA_BUF_PLANE0_OFFSET_EXT,0,
        EGL_DMA_BUF_PLANE0_PITCH_EXT,stride,EGL_NONE
    };
    void *image=create(display,NULL,EGL_LINUX_DMA_BUF_EXT,NULL,attrs);
    if(!image)return NULL;
    glGenTextures(1,tex);
    glBindTexture(GL_TEXTURE_2D,*tex);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
    bind(GL_TEXTURE_2D,image);
    glBindTexture(GL_TEXTURE_2D,0);
    if(glGetError()!=GL_NO_ERROR) {
        glDeleteTextures(1,tex);
        *tex=0;
    }
    return image;
}

static GLuint shader(GLenum type,const char* source) {
    GLuint sh=glCreateShader(type);
    glShaderSource(sh,1,&source,NULL);
    glCompileShader(sh);
    GLint ok=0;
    glGetShaderiv(sh,GL_COMPILE_STATUS,&ok);
    if(!ok) {
        char log[1024]={0};
        glGetShaderInfoLog(sh,sizeof log,NULL,log);
        fprintf(stderr,"Duo compositor shader: %s\n",log);
        exit(1);
    }
    return sh;
}
static GLuint make_program(int dma) {
    GLuint vs=shader(GL_VERTEX_SHADER,
        dma==2?
        "#version 310 es\nout highp vec2 at; uniform vec4 source; uniform vec2 nudge; uniform int rot;\n"
        "void main(){ vec2 t=vec2((gl_VertexID<<1)&2,gl_VertexID&2);"
        "gl_Position=vec4(t*2.-1.,0.,1.);"
        "if(rot!=0)t=vec2(1.-t.y,t.x);"
        "at=source.xy+t*source.zw+nudge; }":

        "#version 310 es\nout highp vec2 uv; uniform vec4 source; uniform int rot;\n"
        "void main(){ vec2 t=vec2((gl_VertexID<<1)&2,gl_VertexID&2);"
        "gl_Position=vec4(t*2.-1.,0.,1.);"
        "if(rot!=0)t=vec2(1.-t.y,t.x);"
        "uv=source.xy+t*source.zw; uv.y=1.-uv.y; }");
    // DMA rows start at the top. Integer texel centres match duo_copy
    // even at exact half-way boundaries on the rotated panel.
    GLuint fs=shader(GL_FRAGMENT_SHADER,dma==2?
        "#version 310 es\nprecision highp float; in vec2 at; out vec4 color;"
        "layout(binding=0) uniform highp sampler2D image0;"
        "void main(){ color=texelFetch(image0,ivec2(at),0); }":
        dma?
        "#version 310 es\nprecision highp float; precision highp int; out vec4 color;"
        "layout(binding=0) uniform highp sampler2D image0;"
        "uniform ivec4 region; uniform ivec4 target; uniform int rot;"
        "void main(){ ivec2 p=ivec2(gl_FragCoord.xy)-target.xy;"
        "if(rot!=0)p=ivec2(target.z-1-p.y,p.x);"
        "ivec2 t=region.xy+(2*p+1)*region.zw/(2*target.zw);"
        "color=texelFetch(image0,t,0); }":

        "#version 310 es\nprecision highp float; in vec2 uv; out vec4 color;"
        "layout(binding=0) uniform sampler2D image0;\n"
        "void main(){color=texture(image0,uv);}");
    GLuint p=glCreateProgram();
    glAttachShader(p,vs);glAttachShader(p,fs);glLinkProgram(p);
    glDeleteShader(vs);glDeleteShader(fs);
    GLint ok=0;
    glGetProgramiv(p,GL_LINK_STATUS,&ok);
    if(!ok){fprintf(stderr,"Duo compositor link failed\n");exit(1);}
    return p;
}

// Source positions are multiples of gcd/(2*to). Half of one step keeps exact
// texel boundaries on the same side as the integer division in duo_copy.
static float half_step(int from,int to) {
    int a=from,b=2*to;
    while(b){int r=a%b;a=b;b=r;}
    return a/(4.f*to);
}
// The game image never touches the margins, so one clear per buffer is enough
// until the layout or the colour changes.
static struct margin { unsigned frame; struct duo_rect to; uint32_t bg; } margins[32];
void duo_margins_reset(void) { memset(margins,0,sizeof margins); }
static int margins_stale(unsigned frame,struct duo_rect to,uint32_t bg) {
    struct margin *m=&margins[frame%32];
    if(m->frame==frame && m->bg==bg && !memcmp(&m->to,&to,sizeof to))return 0;
    *m=(struct margin){frame,to,bg};
    return 1;
}

static void draw(int dma,unsigned texture,unsigned frame,int width,int height,int rotated,
              struct duo_rect from,struct duo_rect to,int fw,int fh,uint32_t bg) {
    static struct program_state { GLuint id; GLint source,rot,target,nudge; } programs[3];
    static int cheap=-1;
    if(cheap<0) {
        const char *v=getenv("PEEL_DUO_CHEAP");
        cheap=v?atoi(v):3;
    }
    if(dma && (cheap&1))dma=2;
    struct program_state *state=&programs[dma];
    if(!state->id) {
        state->id=make_program(dma);
        state->source=glGetUniformLocation(state->id,dma==1?"region":"source");
        state->rot=glGetUniformLocation(state->id,"rot");
        if(dma==1)state->target=glGetUniformLocation(state->id,"target");
        if(dma==2)state->nudge=glGetUniformLocation(state->id,"nudge");
    }
    const GLenum caps[]={GL_BLEND,GL_CULL_FACE,GL_SCISSOR_TEST,GL_DEPTH_TEST,
                         GL_STENCIL_TEST,GL_RASTERIZER_DISCARD,GL_SAMPLE_COVERAGE,
                         GL_SAMPLE_ALPHA_TO_COVERAGE};
    GLboolean enabled[sizeof caps/sizeof *caps],mask[4];
    GLint viewport[4],prev,active,tex,sampler,draw,pipeline,vao;
    glGetIntegerv(GL_CURRENT_PROGRAM,&prev);
    glGetIntegerv(GL_PROGRAM_PIPELINE_BINDING,&pipeline);
    glGetIntegerv(GL_VERTEX_ARRAY_BINDING,&vao);
    glGetIntegerv(GL_ACTIVE_TEXTURE,&active);
    glGetIntegerv(GL_VIEWPORT,viewport);
    glGetBooleanv(GL_COLOR_WRITEMASK,mask);
    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING,&draw);
    glActiveTexture(GL_TEXTURE0);
    glGetIntegerv(GL_TEXTURE_BINDING_2D,&tex);
    glGetIntegerv(GL_SAMPLER_BINDING,&sampler);
    for(unsigned i=0;i<sizeof caps/sizeof *caps;i++) {
        enabled[i]=glIsEnabled(caps[i]);
        if(enabled[i])glDisable(caps[i]);
    }
    glColorMask(1,1,1,1);
    glBindVertexArray(0);
    glBindProgramPipeline(0);
    glUseProgram(state->id);
    glBindSampler(0,0);
    glBindTexture(GL_TEXTURE_2D,texture);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER,frame);
    const struct duo_rect vp=duo_native(to,width,rotated);
    if((to.w!=width || to.h!=height) && (!(cheap&2) || margins_stale(frame,vp,bg))) {
        GLfloat clear[]={((bg>>16)&255)/255.f,((bg>>8)&255)/255.f,(bg&255)/255.f,1.f};
        glClearBufferfv(GL_COLOR,0,clear);
    }
    glViewport(vp.x,vp.y,vp.w,vp.h);
    if(dma==2) {
        glUniform4f(state->source,(float)from.x,(float)from.y,(float)from.w,(float)from.h);
        glUniform2f(state->nudge,half_step(from.w,to.w),half_step(from.h,to.h));
    } else if(dma) {
        glUniform4i(state->source,from.x,from.y,from.w,from.h);
        glUniform4i(state->target,vp.x,vp.y,to.w,to.h);
    } else glUniform4f(state->source,(float)from.x/fw,(float)from.y/fh,(float)from.w/fw,(float)from.h/fh);
    glUniform1i(state->rot,rotated);
    glDrawArrays(GL_TRIANGLES,0,3);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER,draw);
    glBindTexture(GL_TEXTURE_2D,tex);
    glBindSampler(0,sampler);
    glActiveTexture(active);
    glUseProgram(prev);
    glBindProgramPipeline(pipeline);
    glBindVertexArray(vao);
    glViewport(viewport[0],viewport[1],viewport[2],viewport[3]);
    glColorMask(mask[0],mask[1],mask[2],mask[3]);
    for(unsigned i=0;i<sizeof caps/sizeof *caps;i++)if(enabled[i])glEnable(caps[i]);
}

void duo_draw(unsigned texture,unsigned frame,int width,int height,int rotated,
              struct duo_rect from,struct duo_rect to,int fw,int fh,uint32_t bg) {
    draw(0,texture,frame,width,height,rotated,from,to,fw,fh,bg);
}

void duo_draw_dma(unsigned texture,unsigned frame,int width,int height,int rotated,
                  struct duo_rect from,struct duo_rect to,uint32_t bg) {
    draw(1,texture,frame,width,height,rotated,from,to,0,0,bg);
}
