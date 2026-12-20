// SPDX-License-Identifier: GPL-3.0-or-later
// Host smoke test with a constant gray texture and a 6x2 offscreen framebuffer.
#include <EGL/egl.h>
#include <GLES3/gl31.h>
#include <array>
#include <cassert>
#include <cstdio>
#include <fstream>
#include <iterator>
#include "peel_lcd.h"

static GLuint compile(GLenum type, const std::string& source) {
    GLuint shader = glCreateShader(type);
    auto text = source.c_str();
    glShaderSource(shader, 1, &text, nullptr);
    glCompileShader(shader);
    GLint ok;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[2048];
        glGetShaderInfoLog(shader, sizeof log, nullptr, log);
        std::fprintf(stderr, "%s\n", log);
        std::abort();
    }
    return shader;
}

int main(int argc, char** argv) {
    assert(argc == 2);
    std::ifstream file(argv[1]);
    assert(file);
    std::string source{std::istreambuf_iterator<char>(file), {}};
    EGLDisplay display = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    assert(eglInitialize(display, nullptr, nullptr));
    EGLConfig config;
    EGLint count;
    const EGLint attrs[] = {EGL_SURFACE_TYPE, EGL_PBUFFER_BIT, EGL_RENDERABLE_TYPE,
                            EGL_OPENGL_ES3_BIT, EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8,
                            EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 8, EGL_NONE};
    assert(eglChooseConfig(display, attrs, &config, 1, &count) && count);
    const EGLint size[] = {EGL_WIDTH, 6, EGL_HEIGHT, 2, EGL_NONE};
    auto surface = eglCreatePbufferSurface(display, config, size);
    const EGLint version[] = {EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE};
    auto context = eglCreateContext(display, config, EGL_NO_CONTEXT, version);
    assert(eglMakeCurrent(display, surface, surface, context));
    std::puts(reinterpret_cast<const char*>(glGetString(GL_RENDERER)));
    auto vertex = compile(GL_VERTEX_SHADER, R"(#version 310 es
layout(location=0) out highp vec2 frag_tex_coord;
void main() {
    frag_tex_coord = vec2(0.5);
    gl_Position = vec4(gl_VertexID == 1 ? 3.0 : -1.0, gl_VertexID == 2 ? 3.0 : -1.0, 0.0, 1.0);
})");
    GLuint tex;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    const unsigned char gray[] = {128,128,128,200};
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, gray);
    glDisable(GL_DITHER);
    auto draw = [&](const char* mode, const char* strength, const char* screen, bool bottom,
                    const char* color = "off") {
        setenv("PEEL_SCREEN_FILTER", mode, 1);
        setenv("PEEL_FILTER_STRENGTH", strength, 1);
        setenv("PEEL_FILTER_SCREEN", screen, 1);
        setenv("PEEL_COLOR_CORRECTION", color, 1);
        using namespace VideoCore::LCD;
        auto frag = compile(GL_FRAGMENT_SHADER, "#version 310 es\nprecision highp float;\n" +
                            Present(source, Backend::OpenGL, "color"));
        GLuint program = glCreateProgram();
        glAttachShader(program, vertex);
        glAttachShader(program, frag);
        glLinkProgram(program);
        glUseProgram(program);
        glUniform1i(glGetUniformLocation(program, "peel_bottom"), bottom);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        std::array<unsigned char, 48> pixels{};
        glReadPixels(0, 0, 6, 2, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
        assert(glGetError() == GL_NO_ERROR);
        for (int i = 3; i < 48; i += 4) assert(pixels[i] == 200);
        glDeleteShader(frag);
        glDeleteProgram(program);
        return pixels;
    };
    auto off = draw("off", "100", "both", false);
    assert(off[0] == 128 && off[28] == 128);
    assert(draw("invalid", "100", "both", false) == off);
    auto soft = draw("soft", "100", "top", false);
    assert(soft[0] == soft[4] && soft[0] > soft[24]);
    assert(draw("soft", "100", "top", true) == off);
    auto grid = draw("classic", "100", "bottom", true);
    assert(grid[0] > grid[4] && grid[4] > grid[28]);
    assert(draw("classic", "25", "both", false)[28] > grid[28]);
    assert(draw("classic", "100", "bottom", false) == off);
    auto rgb = draw("rgb", "100", "both", false);
    assert(rgb[0] > rgb[1] && rgb[5] > rgb[4] && rgb[10] > rgb[8]);
    assert(draw("rgb", "100", "both", true) == rgb);
    auto warm = draw("off", "50", "both", true, "on");
    assert(warm[0] > warm[1] && warm[1] > warm[2]);
    assert(draw("rgb", "100", "top", true, "on") == off);
    std::puts("PASS LCD pixels, color, intensity, screen routing and alpha");
}
