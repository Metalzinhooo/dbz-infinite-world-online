/* The port's screen (ui.h) over the picture, for the apps: in a GL context of its own, so that the game's is not upset. */
#include "ui.h"
static GLuint ui_gl_shader(GLuint p, GLenum kind, const char *src) {
    GLuint s = glCreateShader(kind);
    glShaderSource(s, 1, &src, NULL);
    glCompileShader(s);
    glAttachShader(p, s);
    return s;
}
static volatile int s_ui_fresh;
static void ui_gl_draw(int w, int h) {
    static GLuint prog, tex;
    static const float quad[] = {0, 0, 1, 0, 0, 1, 1, 1};
    if (!prog) {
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
    glUseProgram(prog);
    glViewport(0, 0, w, h);
    glEnable(GL_BLEND);
    glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ONE);
    glBindTexture(GL_TEXTURE_2D, tex);
    if (s_ui_fresh) {
        s_ui_fresh = 0;
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, UI_W, UI_H, 0, GL_RGBA, GL_UNSIGNED_BYTE, ui_pixels());
        ui_pixels_done();
    }
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, quad);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
}
