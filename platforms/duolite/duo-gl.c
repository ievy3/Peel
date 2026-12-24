// SPDX-License-Identifier: GPL-3.0-or-later
// Sample the emulated image into two independently sized GBM buffers. Drawing
// straight into scanout memory avoids needing MSM plane rotation or reflection.
#include <GLES3/gl31.h>
#include <stdio.h>
#include <stdlib.h>
#include "duo-layout.h"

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
static GLuint make_program(void) {
    GLuint vs=shader(GL_VERTEX_SHADER,
        "#version 310 es\nout highp vec2 uv; uniform vec4 source; uniform int rot;\n"
        "void main(){ vec2 t=vec2((gl_VertexID<<1)&2,gl_VertexID&2);"
        "gl_Position=vec4(t*2.-1.,0.,1.);"
        "if(rot!=0)t=vec2(1.-t.y,t.x);"
        "uv=source.xy+t*source.zw; uv.y=1.-uv.y; }");
    GLuint fs=shader(GL_FRAGMENT_SHADER,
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

void duo_draw(unsigned texture,unsigned frame,int width,int height,int rotated,
              struct duo_rect from,struct duo_rect to,int fw,int fh,uint32_t bg) {
    static GLuint program;
    static GLint source,rot;
    if(!program) {
        program=make_program();
        source=glGetUniformLocation(program,"source");
        rot=glGetUniformLocation(program,"rot");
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
    glUseProgram(program);
    glBindSampler(0,0);
    glBindTexture(GL_TEXTURE_2D,texture);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER,frame);
    if(to.w!=width || to.h!=height) {
        GLfloat clear[]={((bg>>16)&255)/255.f,((bg>>8)&255)/255.f,(bg&255)/255.f,1.f};
        glClearBufferfv(GL_COLOR,0,clear);
    }
    struct duo_rect vp=duo_native(to,width,rotated);
    glViewport(vp.x,vp.y,vp.w,vp.h);
    glUniform4f(source,(float)from.x/fw,(float)from.y/fh,(float)from.w/fw,(float)from.h/fh);
    glUniform1i(rot,rotated);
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
