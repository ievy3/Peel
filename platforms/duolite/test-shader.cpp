// SPDX-License-Identifier: GPL-3.0-or-later
// Link the core's real block definitions in a tiny VS + fixed GS program.
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES3/gl32.h>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <string_view>
namespace PeelGL { static int mode; static int VertMode() {return mode;} }
#include "block.inc"

static void attach(GLuint program, GLenum stage, const std::string& source) {
    const char* text=source.c_str();
    GLuint shader=glCreateShader(stage);
    glShaderSource(shader,1,&text,nullptr);
    glCompileShader(shader);
    GLint ok=0;
    glGetShaderiv(shader,GL_COMPILE_STATUS,&ok);
    if (!ok) {
        char log[2048]={};
        glGetShaderInfoLog(shader,sizeof log,nullptr,log);
        std::fprintf(stderr,"compile failed %s\n",log);
        std::exit(2);
    }
    glAttachShader(program,shader);
    glDeleteShader(shader);
}
int main() {
    auto d=eglGetPlatformDisplay(EGL_PLATFORM_SURFACELESS_MESA,nullptr,nullptr);
    if (!eglInitialize(d,nullptr,nullptr)) return 2;
    EGLint attrs[]={EGL_CONTEXT_MAJOR_VERSION,3,EGL_CONTEXT_MINOR_VERSION,2,EGL_NONE};
    auto c=eglCreateContext(d,EGL_NO_CONFIG_KHR,EGL_NO_CONTEXT,attrs);
    if (!c || !eglMakeCurrent(d,EGL_NO_SURFACE,EGL_NO_SURFACE,c)) return 2;
    const std::string pre="#version 320 es\nprecision highp float;\n";
    for(int mode=0;mode<3;mode++) {
        PeelGL::mode=mode==2;
        GLuint p=glCreateProgram();
        attach(p,GL_VERTEX_SHADER,pre+VSUniformBlockDef(mode!=0)+
               "void main(){gl_Position=vec4(clip_coef.xyz,peel_depth_scale);}");
        attach(p,GL_GEOMETRY_SHADER,pre+VSUniformBlockDef(true)+
               "layout(points) in; layout(points,max_vertices=1) out;\n"
               "void main(){gl_Position=ApplyWide(gl_in[0].gl_Position);EmitVertex();EndPrimitive();}");
        attach(p,GL_FRAGMENT_SHADER,pre+"out vec4 result;void main(){result=vec4(1.0);}");
        glLinkProgram(p);
        GLint linked=0,size=0;
        glGetProgramiv(p,GL_LINK_STATUS,&linked);
        if(!linked){
            char log[2048]={};
            glGetProgramInfoLog(p,sizeof log,nullptr,log);
            std::fprintf(stderr,"link mode %d failed %s\n",mode,log);
            return 1;
        }
        GLuint block=glGetUniformBlockIndex(p,"vs_data");
        if(block==GL_INVALID_INDEX)return 3;
        glGetActiveUniformBlockiv(p,block,GL_UNIFORM_BLOCK_DATA_SIZE,&size);
        if(size!=48 || glGetError()!=GL_NO_ERROR)return 4;
        glDeleteProgram(p);
    }
    std::puts("PASS GLES 3.2 VS + fixed GS link with a 48-byte vs_data block, standard, wide and Vert+");
}
