/* The port's screen (ui.h) over the picture, for the apps: in a GL context of its own, so that the game's is not upset. */
#include "ui.h"
#include "config.h"
#include "upscale.h"
static GLuint ui_gl_shader(GLuint p, GLenum kind, const char *src) {
    GLuint s = glCreateShader(kind);
    glShaderSource(s, 1, &src, NULL);
    glCompileShader(s);
    glAttachShader(p, s);
    return s;
}
static volatile int s_ui_fresh;
static void ui_gl_draw(int w, int h) {
    static GLuint prog, fine, tex;
    static const float quad[] = {0, 0, 1, 0, 0, 1, 1, 1};
    if (!prog) {
        GLint ok = 0;                                     /* (on a bigger window: its lines kept, upscale.h) */
        fine = glCreateProgram();
        ui_gl_shader(fine, GL_VERTEX_SHADER, "attribute vec2 p; varying vec2 v_uv; void main() { v_uv = vec2(p.x, 1.0 - p.y); gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0); }");
        ui_gl_shader(fine, GL_FRAGMENT_SHADER, k_upscale_fs);
        glBindAttribLocation(fine, 0, "p");
        glLinkProgram(fine);
        glGetProgramiv(fine, GL_LINK_STATUS, &ok);
        if (!ok) fine = 0;
        else glUseProgram(fine), glUniform2f(glGetUniformLocation(fine, "u_size"), UI_W, UI_H);
        prog = glCreateProgram();
        ui_gl_shader(prog, GL_VERTEX_SHADER, "attribute vec2 p; varying vec2 t; void main() { t = vec2(p.x, 1.0 - p.y); gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0); }");
        ui_gl_shader(prog, GL_FRAGMENT_SHADER, "precision mediump float; varying vec2 t; uniform sampler2D s; void main() { gl_FragColor = texture2D(s, t); }");
        glBindAttribLocation(prog, 0, "p");
        glLinkProgram(prog);
        glGenTextures(1, &tex);
        glBindTexture(GL_TEXTURE_2D, tex);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        s_ui_fresh = 1;
    }
    glUseProgram(fine && w > UI_W && g_cfg[CF_SHARP] ? fine : prog);
    glViewport(0, 0, w, h);
    glEnable(GL_BLEND);
    glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ONE);
    glBindTexture(GL_TEXTURE_2D, tex);
    if (s_ui_fresh) {
        s_ui_fresh = 0;
        static int made;                                  /* (its place is made once) */
        if (!made) made = 1, glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, UI_W, UI_H, 0, GL_RGBA, GL_UNSIGNED_BYTE, ui_pixels());
        else glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, UI_W, UI_H, GL_RGBA, GL_UNSIGNED_BYTE, ui_pixels());
        ui_pixels_done();
    }
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, quad);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
}
#if defined(__ANDROID__) || defined(__SWITCH__)
/* The same in the game's own context, everything it touches put back: a phone's tiled GPU (Mali) loses the picture drawn
   so far when the window goes to another context, and all under the port's screen was black. */
static void ui_gl_over(int w, int h) {
    static const GLenum caps[] = {GL_BLEND, GL_SCISSOR_TEST, GL_DEPTH_TEST, GL_CULL_FACE, GL_STENCIL_TEST};
    enum { CAPS = sizeof caps / sizeof *caps };
    GLboolean on[CAPS], mask[4], norm;
    GLint prog, unit, tex, buf, fbo, view[4], sr, dr, sa, da, eq, ea, align, used, size, type, step, abuf;
    void *at;
    glGetIntegerv(GL_CURRENT_PROGRAM, &prog);
    glGetIntegerv(GL_ACTIVE_TEXTURE, &unit);
    glActiveTexture(GL_TEXTURE0);
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &tex);
    glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &buf);
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &fbo);
    glGetIntegerv(GL_VIEWPORT, view);
    glGetIntegerv(GL_BLEND_SRC_RGB, &sr), glGetIntegerv(GL_BLEND_DST_RGB, &dr);
    glGetIntegerv(GL_BLEND_SRC_ALPHA, &sa), glGetIntegerv(GL_BLEND_DST_ALPHA, &da);
    glGetIntegerv(GL_BLEND_EQUATION_RGB, &eq), glGetIntegerv(GL_BLEND_EQUATION_ALPHA, &ea);
    glGetIntegerv(GL_UNPACK_ALIGNMENT, &align);
    glGetBooleanv(GL_COLOR_WRITEMASK, mask);
    glGetVertexAttribiv(0, GL_VERTEX_ATTRIB_ARRAY_ENABLED, &used);
    glGetVertexAttribiv(0, GL_VERTEX_ATTRIB_ARRAY_SIZE, &size);
    glGetVertexAttribiv(0, GL_VERTEX_ATTRIB_ARRAY_TYPE, &type);
    glGetVertexAttribiv(0, GL_VERTEX_ATTRIB_ARRAY_STRIDE, &step);
    glGetVertexAttribiv(0, GL_VERTEX_ATTRIB_ARRAY_BUFFER_BINDING, &abuf);
    { GLint n; glGetVertexAttribiv(0, GL_VERTEX_ATTRIB_ARRAY_NORMALIZED, &n); norm = (GLboolean)n; }
    glGetVertexAttribPointerv(0, GL_VERTEX_ATTRIB_ARRAY_POINTER, &at);
    for (int i = 0; i < CAPS; i++) if ((on[i] = glIsEnabled(caps[i]))) glDisable(caps[i]);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glBlendEquation(GL_FUNC_ADD);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    ui_gl_draw(w, h);
    glBindBuffer(GL_ARRAY_BUFFER, (GLuint)abuf);
    glVertexAttribPointer(0, size, (GLenum)type, norm, step, at);
    if (!used) glDisableVertexAttribArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, (GLuint)buf);
    glPixelStorei(GL_UNPACK_ALIGNMENT, align);
    glBlendEquationSeparate((GLenum)eq, (GLenum)ea);
    glBlendFuncSeparate((GLenum)sr, (GLenum)dr, (GLenum)sa, (GLenum)da);
    for (int i = 0; i < CAPS; i++) if (on[i]) glEnable(caps[i]); else glDisable(caps[i]);
    glColorMask(mask[0], mask[1], mask[2], mask[3]);
    glViewport(view[0], view[1], view[2], view[3]);
    glBindFramebuffer(GL_FRAMEBUFFER, (GLuint)fbo);
    glBindTexture(GL_TEXTURE_2D, (GLuint)tex);
    glActiveTexture((GLenum)unit);
    glUseProgram((GLuint)prog);
}
#endif
