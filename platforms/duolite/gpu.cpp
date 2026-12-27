// SPDX-License-Identifier: GPL-3.0-or-later
// Probe the system loaders in child processes, without changing any kernel modules.
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES3/gl3.h>
#include <vulkan/vulkan.h>
#include <dlfcn.h>
#include <sys/wait.h>
#include <unistd.h>
#include <signal.h>
#include <chrono>
#include <cstdio>
#include <string>

#define LOAD(handle,fn) auto fn = reinterpret_cast<decltype(&::fn)>(dlsym(handle,#fn)); if (!fn) return #fn " unavailable"
static std::string gles() {
    auto egl = dlopen("libEGL.so.1",RTLD_NOW);
    auto gl = dlopen("libGLESv2.so.2",RTLD_NOW);
    if (!egl || !gl) return "No system EGL / GLES";
    LOAD(egl,eglGetPlatformDisplay);
    LOAD(egl,eglInitialize);
    LOAD(egl,eglChooseConfig);
    LOAD(egl,eglCreateContext);
    LOAD(egl,eglMakeCurrent);
    LOAD(egl,eglCreatePbufferSurface);
    LOAD(gl,glGetString);
    LOAD(gl,glClearColor);
    LOAD(gl,glClear);
    LOAD(gl,glReadPixels);
    EGLDisplay d=eglGetPlatformDisplay(EGL_PLATFORM_SURFACELESS_MESA,nullptr,nullptr);
    if (!d || !eglInitialize(d,nullptr,nullptr)) return "Surfaceless EGL unavailable";
    EGLint cfg[]={EGL_SURFACE_TYPE,EGL_PBUFFER_BIT,EGL_RENDERABLE_TYPE,EGL_OPENGL_ES3_BIT,
                  EGL_RED_SIZE,8,EGL_GREEN_SIZE,8,EGL_BLUE_SIZE,8,EGL_NONE};
    EGLConfig c{}; EGLint n=0;
    if (!eglChooseConfig(d,cfg,&c,1,&n) || n!=1) return "No ES 3 pbuffer config";
    EGLint attrs[]={EGL_CONTEXT_CLIENT_VERSION,3,EGL_NONE};
    EGLint dims[]={EGL_WIDTH,4,EGL_HEIGHT,4,EGL_NONE};
    auto ctx=eglCreateContext(d,c,EGL_NO_CONTEXT,attrs);
    auto surface=eglCreatePbufferSurface(d,c,dims);
    if (!ctx || !surface || !eglMakeCurrent(d,surface,surface,ctx)) return "ES 3 context failed";
    glClearColor(0,1,0,1); glClear(GL_COLOR_BUFFER_BIT);
    unsigned char pixel[4]={};
    glReadPixels(1,1,1,1,GL_RGBA,GL_UNSIGNED_BYTE,pixel);
    if (pixel[0] || pixel[1]!=255 || pixel[2]) return "Readback failed";
    auto renderer=reinterpret_cast<const char*>(glGetString(GL_RENDERER));
    return renderer?renderer:"No renderer name";
}

static std::string vulkan() {
    auto vk=dlopen("libvulkan.so.1",RTLD_NOW);
    if (!vk) return "No system Vulkan loader";
    LOAD(vk,vkCreateInstance);
    LOAD(vk,vkEnumeratePhysicalDevices);
    LOAD(vk,vkGetPhysicalDeviceProperties);
    VkInstanceCreateInfo ci{}; ci.sType=VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
    VkInstance instance{};
    if (vkCreateInstance(&ci,nullptr,&instance)!=VK_SUCCESS) return "Instance failed";
    VkPhysicalDevice dev[8]; uint32_t n=8;
    if (vkEnumeratePhysicalDevices(instance,&n,dev)<0 || !n) return "No device";
    VkPhysicalDeviceProperties p{};
    for (uint32_t i=0;i<n;i++) {
        vkGetPhysicalDeviceProperties(dev[i],&p);
        if (p.deviceType!=VK_PHYSICAL_DEVICE_TYPE_CPU) break;
    }
    return p.deviceName;
}

// A faulty or missing GPU driver must leave the KMS and button checks usable.
std::string gpu_check(bool vk) {
    int fds[2];
    if (pipe(fds)) return "Pipe failed";
    pid_t child=fork();
    if (!child) {
        close(fds[0]);
        auto name=vk?vulkan():gles();
        auto written=write(fds[1],name.data(),name.size()>255?255:name.size());
        _exit(written>0?0:1);
    }
    close(fds[1]);
    if (child<0) { close(fds[0]); return "Fork failed"; }
    int status=0;
    using namespace std::chrono;
    auto end=steady_clock::now()+seconds(5);
    std::string result="Probe failed";
    for (;;) {
        auto rc=waitpid(child,&status,WNOHANG);
        if (rc==child) {
            char buf[256]={};
            if (WIFEXITED(status) && WEXITSTATUS(status)==0 && read(fds[0],buf,255)>0) result=buf;
            break;
        }
        if (rc<0 && errno!=EINTR) break;
        if (steady_clock::now()>=end) {
            kill(child,SIGKILL); waitpid(child,&status,0);
            result="Timeout"; break;
        }
        usleep(20000);
    }
    close(fds[0]);
    return result;
}
