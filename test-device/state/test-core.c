// Run in a fresh, disposable directory with the bundled probe.3dsx.
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <unistd.h>
#include <sys/resource.h>
static void memory(const char* phase) {
    struct rusage usage;
    getrusage(RUSAGE_SELF,&usage);
    fprintf(stderr,"%s max RSS %ld KiB\n",phase,usage.ru_maxrss);
    FILE *f = fopen("/proc/self/status","r");
    if (f) {
        char line[128];
        while (fgets(line,sizeof line,f))
            if (!strncmp(line,"VmRSS:",6)) fputs(line,stderr);
        fclose(f);
    }
}
#include "libretro.h"

static unsigned frame;
static int button;
static char work[4096];
static uint64_t hash;
#ifdef PROBE_GLES
// Use only the render node. No KMS, input events, audio device or display ownership.
#include <fcntl.h>
#include <gbm.h>
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES3/gl3.h>
static struct retro_hw_render_callback hw;
static GLuint fb;
static uintptr_t current_fb(void) { return fb; }
static retro_proc_address_t get_proc(const char* name) {
    return (retro_proc_address_t)eglGetProcAddress(name);
}
static void init_gpu(void) {
    int fd=open("/dev/dri/renderD128",O_RDWR|O_CLOEXEC);
    struct gbm_device* gbm=fd<0?NULL:gbm_create_device(fd);
    if (!gbm) exit(11);
    EGLDisplay d=eglGetPlatformDisplay(EGL_PLATFORM_GBM_KHR,gbm,NULL);
    if (!d || !eglInitialize(d,NULL,NULL) || !eglBindAPI(EGL_OPENGL_ES_API)) exit(12);
    const EGLint attr[]={EGL_CONTEXT_MAJOR_VERSION,3,EGL_CONTEXT_MINOR_VERSION,1,EGL_NONE};
    EGLContext ctx=eglCreateContext(d,NULL,NULL,attr);
    if (!ctx || !eglMakeCurrent(d,NULL,NULL,ctx)) exit(13);
    fprintf(stderr,"GPU %s %s\n",glGetString(GL_RENDERER),glGetString(GL_VERSION));
    GLuint tex;
    glGenTextures(1,&tex);
    glBindTexture(GL_TEXTURE_2D,tex);
    glTexStorage2D(GL_TEXTURE_2D,1,GL_RGBA8,400,480);
    glGenFramebuffers(1,&fb);
    glBindFramebuffer(GL_FRAMEBUFFER,fb);
    glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,tex,0);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE) exit(14);
    glBindFramebuffer(GL_FRAMEBUFFER,0);
    glBindTexture(GL_TEXTURE_2D,0);
}
#define GRAPHICS "OpenGL"
#else
#define GRAPHICS "Software"
#endif
static bool env(unsigned cmd, void *data) {
    switch(cmd) {
    case RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY:
    case RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY:
        *(const char**)data = work;
        return true;
    case RETRO_ENVIRONMENT_SET_PIXEL_FORMAT:
    case RETRO_ENVIRONMENT_SET_VARIABLES:
    case RETRO_ENVIRONMENT_SET_SUPPORT_NO_GAME:
        return true;
    case RETRO_ENVIRONMENT_GET_VARIABLE: {
        struct retro_variable *v = data;
        if (strstr(v->key,"graphics_api")) v->value=GRAPHICS;
        else if (strstr(v->key,"use_cpu_jit")) v->value="enabled";
        else if (strstr(v->key,"resolution_factor")) v->value="1";
#ifdef PROBE_GLES
        else if (strstr(v->key,"use_hw_shader")) v->value="enabled";
#else
        else if (strstr(v->key,"use_hw_shader")) v->value="disabled";
#endif
        else if (strstr(v->key,"audio_emulation")) v->value="hle";
        else if (strstr(v->key,"is_new_3ds")) v->value="New 3DS";
        else return false;
        return true;
    }
#ifdef PROBE_GLES
    case RETRO_ENVIRONMENT_GET_PREFERRED_HW_RENDER:
        *(unsigned*)data=RETRO_HW_CONTEXT_OPENGLES3;
        return true;
    case RETRO_ENVIRONMENT_SET_HW_RENDER: {
        struct retro_hw_render_callback* cb=data;
        cb->get_current_framebuffer=current_fb;
        cb->get_proc_address=get_proc;
        hw=*cb;
        return true;
    }
#else
    case RETRO_ENVIRONMENT_SET_HW_RENDER: fprintf(stderr,"unexpected HW request\n");return false;
#endif
    case RETRO_ENVIRONMENT_SHUTDOWN: fprintf(stderr,"core shutdown\n");exit(8);
    default: return false;
    }
}
static int16_t input(unsigned p,unsigned device,unsigned index,unsigned id) {
    return !p && !index && device==RETRO_DEVICE_JOYPAD && id==RETRO_DEVICE_ID_JOYPAD_A && button;
}
static void poll(void) {}
static void audio(int16_t l,int16_t r) {}
static size_t batch(const int16_t *data,size_t n) {return n;}
static void video(const void *data,unsigned w,unsigned h,size_t pitch) {
#ifdef PROBE_GLES
    static uint32_t pixels[400*480];
    if (data==RETRO_HW_FRAME_BUFFER_VALID) {
        GLint old;
        glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING,&old);
        glBindFramebuffer(GL_READ_FRAMEBUFFER,fb);
        glReadPixels(0,0,400,480,GL_RGBA,GL_UNSIGNED_BYTE,pixels);
        glBindFramebuffer(GL_READ_FRAMEBUFFER,old);
        data=pixels; w=400; h=480; pitch=w*4;
    }
#endif
    if (!data || data==RETRO_HW_FRAME_BUFFER_VALID) return;
    hash=1;
    for (size_t y=0;y<h;y++) for(size_t x=0;x<w;x++)
        hash=hash*131+((const uint32_t*)((const char*)data+y*pitch))[x];
}
static void advance(unsigned count,void (*run)(void)) {
    while(count--) {run(); ++frame;}
    fprintf(stderr,"frame %u pixels %llx\n",frame,(long long)hash);
}
int main(int argc,char**argv) {
    if (argc!=3 || !getcwd(work,sizeof work)) return 2;
#ifdef PROBE_GLES
    init_gpu();
#endif
    void *lib=dlopen(argv[1],RTLD_NOW);
    if (!lib) {fprintf(stderr,"%s\n",dlerror());return 3;}
#define API(name) __typeof__(&name) name##_fn=dlsym(lib,#name); if(!name##_fn) return 4
    API(retro_unload_game); API(retro_deinit); API(retro_set_environment); API(retro_init); API(retro_load_game);
    API(retro_set_video_refresh); API(retro_set_audio_sample); API(retro_set_audio_sample_batch);
    API(retro_set_input_poll); API(retro_set_input_state); API(retro_run);
    int (*state)(const char*,const char*,int)=dlsym(lib,"peel_state_v1");
    if(!state) return 5;
    retro_set_environment_fn(env);retro_init_fn();
    retro_set_video_refresh_fn(video);retro_set_audio_sample_fn(audio);retro_set_audio_sample_batch_fn(batch);
    retro_set_input_poll_fn(poll);retro_set_input_state_fn(input);
    const struct retro_game_info game={.path=argv[2]};
    if (!retro_load_game_fn(&game)) return 6;
#ifdef PROBE_GLES
    if (!hw.context_reset) return 15;
    hw.context_reset();
#endif
    advance(40,retro_run_fn);
    uint64_t before=hash;
    memory("before save");
    int result=getenv("LOAD_ONLY") ? 0 : state("states",game.path,0);
    fprintf(stderr,"save result %d\n",result);
    if (result) return 7;
    memory("after save");
    for(int pass=0;pass<(getenv("REPEAT") ? 3 : 1);pass++) {
        button=1;advance(6,retro_run_fn);button=0;advance(10,retro_run_fn);
        const uint64_t after=hash;
        fprintf(stderr,"loading\n");
        result=state("states",game.path,1);
        fprintf(stderr,"load result %d\n",result);
        if (result) return 9;
        memory("after load");
        advance(16,retro_run_fn);
        if(!before || before==after || hash!=before) return 10;
        fprintf(stderr,"PASS restored the probe's original display\n");
        memory("after resume");
    }
#ifdef PROBE_GLES
    if (hw.context_destroy) hw.context_destroy();
#endif
    retro_unload_game_fn();
    retro_deinit_fn();
    fprintf(stderr,"PASS shutdown\n");
    return 0;
}
