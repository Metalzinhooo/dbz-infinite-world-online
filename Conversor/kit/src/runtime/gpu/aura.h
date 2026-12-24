/* The small lightning of some auras (skins.h, skins3d.c); the flame itself is the game's own, in their colours (tasks.c).
   One upright square standing where he does, facing the picture, depth tested and leaving no depth, light added.
   p.x is -1 to 1 across, p.y 0 at his feet to 1 at the top, 2.2 times as long; he stands within |p.x| < .2, p.y < .7.
   Included by gs_gles.c. */
static GLuint s_aura_prog;
static GLint s_aura_loc[2];
static int s_aura_bad;
static const char *k_aura_vs =
    "attribute vec4 a_pos;\n"
    "attribute vec2 a_uv;\n"
    "varying highp vec2 v_p;\n"
    "void main() { gl_Position = a_pos; v_p = a_uv; }\n";
static const char *k_aura_fs =
    "precision highp float;\n"
    "varying highp vec2 v_p;\n"
    "uniform vec3 u_t, u_hi;\n"                  /* time, seed, how much; its colour */
    "float h1(vec2 p) { p = fract(p * vec2(123.34, 345.45)); p += dot(p, p + 34.345); return fract(p.x * p.y); }\n"
    "float ns(vec2 p) { vec2 i = floor(p), f = fract(p); f = f * f * (3.0 - 2.0 * f);\n"
    "  return mix(mix(h1(i), h1(i + vec2(1.0, 0.0)), f.x), mix(h1(i + vec2(0.0, 1.0)), h1(i + vec2(1.0, 1.0)), f.x), f.y); }\n"
    /* a short one near his body, for an eighth of a second, and more often none */
    "float bolt(vec2 p, float t, float k) { float q = floor(t * 8.0 + k * 0.37); float r = h1(vec2(q, k * 3.1)); float lo = 0.06 + h1(vec2(k, q)) * 0.46;\n"
    "  float x = (h1(vec2(q + 5.0, k)) - 0.5) * 0.62 + (ns(vec2(p.y * 16.0 + q * 7.0, k)) - 0.5) * 0.26 + (ns(vec2(p.y * 44.0 + q * 3.0, k)) - 0.5) * 0.09;\n"
    "  float d = abs(p.x - x); float e = smoothstep(lo, lo + 0.03, p.y) * smoothstep(lo + 0.17, lo + 0.13, p.y);\n"
    "  return step(0.62, r) * e * (smoothstep(0.010, 0.0, d) * 0.9 + 0.0022 / (d + 0.02)); }\n"
    "void main() { float b = bolt(v_p, u_t.x, 1.0 + u_t.y) + bolt(v_p, u_t.x, 2.0 + u_t.y) + bolt(v_p, u_t.x, 3.0 + u_t.y);\n"
    "  gl_FragColor = vec4(mix(u_hi, vec3(0.62, 0.84, 1.0), 0.7) * b * u_t.z, 0.0); }\n";
static void square_draw(GLuint prog, const float clip[4][4]);
/* (the render thread) one drawn into the target bound, its corners in clip space */
static void aura_draw(const AuraShot *s, const float clip[4][4]) {
    const int k = s->kind;
    if (k <= 0 || k > AURAS || s_aura_bad) return;
    if (!s_aura_prog) {
        static const char *const name[2] = {"u_t", "u_hi"};
        s_aura_prog = program(k_aura_vs, k_aura_fs, 1);
        if (!s_aura_prog) { s_aura_bad = 1; return; }
        for (int i = 0; i < 2; i++) s_aura_loc[i] = glGetUniformLocation(s_aura_prog, name[i]);
    }
    glUseProgram(s_aura_prog);
    glUniform3f(s_aura_loc[0], s->time, s->seed, k_aura[k].bolts);
    glUniform3f(s_aura_loc[1], k_aura[k].heart[0], k_aura[k].heart[1], k_aura[k].heart[2]);
    square_draw(s_aura_prog, clip);
}
/* (its uniforms are set) light added, and what its alpha says covered */
static void square_draw(GLuint prog, const float clip[4][4]) {
    (void)prog;
    float q[4][6];
    for (int i = 0; i < 4; i++) {
        memcpy(q[i], clip[i], 16);
        q[i][4] = i & 1 ? 1.f : -1.f;
        q[i][5] = i & 2 ? 1.f : 0.f;
    }
    glEnable(GL_BLEND);
    glBlendEquation(GL_FUNC_ADD);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_FALSE);
    glDepthMask(GL_FALSE);
    glDisable(GL_CULL_FACE);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    for (int i = 2; i < 5; i++) glDisableVertexAttribArray(i);
    glVertexAttribPointer(0, 4, GL_FLOAT, GL_FALSE, 24, q);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 24, &q[0][4]);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    for (int i = 2; i < 5; i++) glEnableVertexAttribArray(i);
    glDepthMask(GL_TRUE);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
}
