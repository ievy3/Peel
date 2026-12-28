// SPDX-License-Identifier: GPL-3.0-or-later
// Exercise only the shipped .3dsx through the same ABI without a DRM device.
#include <dlfcn.h>
#include <limits.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <libretro.h>

static unsigned frames, visible, width, height;
static char scratch[PATH_MAX];
static char keys[128][96],values[128][160];
static unsigned nopts;
static void load_settings(const char *path) {
    FILE *file=fopen(path,"r");
    if(!file){perror(path);exit(1);}
    char line[320];
    while(nopts<128 && fgets(line,sizeof line,file))
        if(sscanf(line,"%95s = \"%159[^\"]\"",keys[nopts],values[nopts])==2)++nopts;
    fclose(file);
}
#ifdef PROBE_VULKAN
#include "probe-vk.h"
#elif defined(PROBE_GLES)
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES3/gl31.h>
#include "peel_api.h"
#include <assert.h>
static struct retro_hw_render_callback hw;
static GLuint fbo;
static uint32_t buffer[400*480];
static uintptr_t frame_buffer(void){return fbo;}
static retro_proc_address_t get_proc(const char *key){return (retro_proc_address_t)eglGetProcAddress(key);}
static void init_gles(void) {
    EGLDisplay display=eglGetPlatformDisplay(EGL_PLATFORM_SURFACELESS_MESA,NULL,NULL);
    assert(eglInitialize(display,NULL,NULL));
    EGLint opts[]={EGL_CONTEXT_MAJOR_VERSION,3,EGL_CONTEXT_MINOR_VERSION,1,EGL_NONE};
    EGLContext ctx=eglCreateContext(display,EGL_NO_CONFIG_KHR,EGL_NO_CONTEXT,opts);
    assert(ctx && eglMakeCurrent(display,0,0,ctx));
    fprintf(stderr,"GLES probe: %s %s\n",glGetString(GL_RENDERER),glGetString(GL_VERSION));
    GLuint tex,depth;
    glGenTextures(1,&tex);glBindTexture(GL_TEXTURE_2D,tex);
    glTexStorage2D(GL_TEXTURE_2D,1,GL_RGBA8,400,480);
    glGenFramebuffers(1,&fbo);glBindFramebuffer(GL_FRAMEBUFFER,fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,tex,0);
    glGenRenderbuffers(1,&depth);glBindRenderbuffer(GL_RENDERBUFFER,depth);
    glRenderbufferStorage(GL_RENDERBUFFER,GL_DEPTH24_STENCIL8,400,480);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER,GL_DEPTH_STENCIL_ATTACHMENT,GL_RENDERBUFFER,depth);
    assert(glCheckFramebufferStatus(GL_FRAMEBUFFER)==GL_FRAMEBUFFER_COMPLETE);
    glViewport(0,0,400,480);
    glBindFramebuffer(GL_FRAMEBUFFER,0);
}
#endif
static void video(const void *img,unsigned w,unsigned h,size_t stride) {
#ifdef PROBE_VULKAN
    if(img!=RETRO_HW_FRAME_BUFFER_VALID || w!=400 || h!=480)return;
    img=read_vk();stride=4*w;
#elif defined(PROBE_GLES)
    if(img!=RETRO_HW_FRAME_BUFFER_VALID || w!=400 || h!=480)return;
    GLint previous,pack;
    glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING,&previous);
    glGetIntegerv(GL_PIXEL_PACK_BUFFER_BINDING,&pack);
    glBindBuffer(GL_PIXEL_PACK_BUFFER,0);
    glBindFramebuffer(GL_READ_FRAMEBUFFER,fbo);
    glReadBuffer(GL_COLOR_ATTACHMENT0);
    glReadPixels(0,0,w,h,GL_RGBA,GL_UNSIGNED_BYTE,buffer);
    if(frames==0 || frames==10 || frames==60)
        fprintf(stderr,"frame %u first=%08x middle=%08x error=%#x fbo=%#x\n",frames,
            buffer[0],buffer[120*400+200],glGetError(),glCheckFramebufferStatus(GL_READ_FRAMEBUFFER));
    glBindFramebuffer(GL_READ_FRAMEBUFFER,previous);
    glBindBuffer(GL_PIXEL_PACK_BUFFER,pack);
    img=buffer;stride=4*w;
#endif
    if(!img || img==RETRO_HW_FRAME_BUFFER_VALID || !w || !h || stride<4*w)return;
    ++frames; width=w; height=h;
    for(unsigned y=0;y<h;y++) {
        const uint32_t *row=(const uint32_t*)((const char*)img+y*stride);
        for(unsigned x=0;x<w;x++)if((row[x]^*(const uint32_t*)img)&0xffffff){
            ++visible;return;
        }
    }
}
static int16_t input(unsigned port,unsigned dev,unsigned i,unsigned id) {
    (void)port;(void)dev;(void)i;(void)id; return 0;
}
static void poll_pad(void){}
static void sample(int16_t a,int16_t b){(void)a;(void)b;}
static size_t audio(const int16_t *data,size_t n){(void)data;return n;}
static void log_line(enum retro_log_level l,const char *fmt,...) {
    if(l<RETRO_LOG_WARN || strstr(fmt,"Fetching variable"))return;
    va_list args;va_start(args,fmt);vfprintf(stderr,fmt,args);va_end(args);
}
static bool env(unsigned cmd,void *data) {
    switch(cmd){
    case RETRO_ENVIRONMENT_SET_GEOMETRY:
    case RETRO_ENVIRONMENT_SET_SYSTEM_AV_INFO: return true;
#ifdef PROBE_VULKAN
    case RETRO_ENVIRONMENT_SET_HW_RENDER:
        hw=*(struct retro_hw_render_callback*)data;
        return hw.context_type==RETRO_HW_CONTEXT_VULKAN;
    case RETRO_ENVIRONMENT_SET_HW_RENDER_CONTEXT_NEGOTIATION_INTERFACE:
        negotiation=data;return true;
    case RETRO_ENVIRONMENT_GET_HW_RENDER_INTERFACE:
        *(void**)data=&api;return true;
#elif defined(PROBE_GLES)
    case RETRO_ENVIRONMENT_SET_HW_RENDER: {
        struct retro_hw_render_callback *h=data;
        if(h->context_type!=RETRO_HW_CONTEXT_OPENGLES3 && h->context_type!=RETRO_HW_CONTEXT_OPENGLES_VERSION)return false;
        h->get_current_framebuffer=frame_buffer;h->get_proc_address=get_proc;hw=*h;
        return true;
    }
#endif
    case RETRO_ENVIRONMENT_GET_LOG_INTERFACE:
        ((struct retro_log_callback*)data)->log=log_line;return true;
    case RETRO_ENVIRONMENT_GET_VARIABLE: {
        struct retro_variable *v=data;
#ifdef PROBE_VULKAN
        if(strstr(v->key,"graphics_api"))v->value="Vulkan";
#elif defined(PROBE_GLES)
        if(strstr(v->key,"graphics_api"))v->value="OpenGL";
#else
        if(strstr(v->key,"graphics_api"))v->value="Software";
#endif
        else if(strstr(v->key,"use_cpu_jit") && getenv("PROBE_INTERPRETER"))v->value="disabled";
        else if(strstr(v->key,"use_disk_shader_cache"))v->value="disabled";
        else {
            for(unsigned i=0;i<nopts;i++)
                if(!strcmp(keys[i],v->key)){v->value=values[i];return true;}
            return false;
        }
        return true;
    }
    case RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY:
    case RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY: *(const char**)data=scratch;return true;
    case RETRO_ENVIRONMENT_SET_PIXEL_FORMAT: return *(enum retro_pixel_format*)data==RETRO_PIXEL_FORMAT_XRGB8888;
    case RETRO_ENVIRONMENT_SET_MESSAGE: fprintf(stderr,"%s\n",((struct retro_message*)data)->msg);return true;
    case RETRO_ENVIRONMENT_GET_CAN_DUPE: *(bool*)data=true;return true;
    case RETRO_ENVIRONMENT_GET_LANGUAGE: *(unsigned*)data=RETRO_LANGUAGE_ENGLISH;return true;
    case RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE: *(bool*)data=false;return true;
    default: return false;
    }
}
int main(int argc,char **argv) {
    if((argc!=3 && argc!=4) || !getcwd(scratch,sizeof scratch))return 2;
    if(argc==4)load_settings(argv[3]);
    setenv("HOME",scratch,1);
#ifdef PROBE_GLES
    init_gles();
#endif
    void *core=dlopen(argv[1],RTLD_NOW|RTLD_LOCAL);
    if(!core){fprintf(stderr,"%s\n",dlerror());return 1;}
#define LOAD(fn) __typeof__(&fn) f_##fn=dlsym(core,#fn); if(!f_##fn)return 1
    LOAD(retro_set_environment); LOAD(retro_init); LOAD(retro_deinit);
    LOAD(retro_set_video_refresh); LOAD(retro_set_input_poll); LOAD(retro_set_input_state);
    LOAD(retro_set_audio_sample); LOAD(retro_set_audio_sample_batch);
    LOAD(retro_load_game); LOAD(retro_run); LOAD(retro_unload_game);
    LOAD(retro_get_system_av_info);
    f_retro_set_environment(env);
    f_retro_init();
    f_retro_set_audio_sample(sample);
    f_retro_set_audio_sample_batch(audio);
    f_retro_set_video_refresh(video);
    f_retro_set_input_poll(poll_pad);
    f_retro_set_input_state(input);
    struct retro_game_info g={.path=argv[2]};
    if(!f_retro_load_game(&g)){fprintf(stderr,"probe load failed\n");return 1;}
    struct retro_system_av_info av={0};
    f_retro_get_system_av_info(&av);
    if(av.geometry.base_width!=400 || av.geometry.base_height!=480)return 1;
    if(av.geometry.max_width<2160 || av.geometry.max_height<1440)return 1;
#ifdef PROBE_VULKAN
    init_vk();
    if(!hw.context_reset)return 1;
    hw.context_reset();
    fprintf(stderr,"Loaded bundled probe.3dsx with Vulkan renderer\n");
#elif defined(PROBE_GLES)
    if(!hw.context_reset)return 1;
    hw.context_reset();
    fprintf(stderr,"Loaded bundled probe.3dsx with GLES renderer\n");
#else
    fprintf(stderr,"Loaded bundled probe.3dsx with software renderer\n");
#endif
    for(int i=0;i<180 && visible<2;i++)f_retro_run();
    fprintf(stderr,"%u frames, %u non-uniform at %ux%u\n",frames,visible,width,height);
#if defined(PROBE_GLES) || defined(PROBE_VULKAN)
#ifdef PROBE_GLES
    struct peel_metrics stats={.size=sizeof(stats)};
    int (*read_stats)(struct peel_metrics*)=dlsym(core,"peel_metrics_v1");
    if(!read_stats || read_stats(&stats) || !stats.renderers || !stats.system_frames)return 4;
    const char *expected=getenv("DUO_EXPECT_ASYNC");
    fprintf(stderr,"GLES actual async=%u programs=%lu ahead=%lu\n",stats.async_mode,
            (unsigned long)stats.programs_made,(unsigned long)stats.shader_ahead_queued);
    if(expected && stats.async_mode!=(unsigned)atoi(expected))return 5;
#endif
    if(hw.context_destroy)hw.context_destroy();
#endif
    f_retro_unload_game();
    f_retro_deinit();
#ifdef PROBE_VULKAN
    finish_vk();
#endif
    dlclose(core);
    if(visible<2)return 1;
    puts("PASS homebrew video, unload and shutdown");
    return 0;
}
