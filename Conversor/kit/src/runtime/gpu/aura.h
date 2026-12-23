/* Auras of ours around a fighter (skins.h, skins3d.c): one upright square standing where he does, facing the picture, depth
   tested and leaving no depth, all of it worked out by its fragment program: light added, and for the dark ones what is
   behind hidden a little. p.x is -1 to 1 across, p.y 0 at his feet to 1 at the top, 2.2 times as long; he stands within |p.x| < .2, p.y < .7.
   Included by gs_gles.c. */
static GLuint s_aura_prog;
static GLint s_aura_loc[7];
static int s_aura_bad;
static const char *k_aura_vs =
    "attribute vec4 a_pos;\n"
    "attribute vec2 a_uv;\n"
    "varying highp vec2 v_p;\n"
    "void main() { gl_Position = a_pos; v_p = a_uv; }\n";
/* All of them are the game's own kind of ki, a soft flame of licks that run up his sides and meet in a spire, with streaks of
   light in it; what sets one apart is its colours and how much goes on in it (k_aura, skins.h). */
static const char *k_aura_fs =
    "precision highp float;\n"
    "varying highp vec2 v_p;\n"
    "uniform vec3 u_t, u_lo, u_mid, u_hi;\n"      /* time, seed, power; the edge's colour, the flame's, the light's */
    "uniform vec4 u_k;\n"                         /* lightning, a second flame, motes, how much of what is behind it hides */
    "uniform vec3 u_in;\n"                        /* the colour deep inside */
    "uniform vec4 u_fx;\n"                        /* all the colours, ribbons around him, how the motes go, lightning of its own colour */
    "float h1(vec2 p) { p = fract(p * vec2(123.34, 345.45)); p += dot(p, p + 34.345); return fract(p.x * p.y); }\n"
    "float ns(vec2 p) { vec2 i = floor(p), f = fract(p); f = f * f * (3.0 - 2.0 * f);\n"
    "  return mix(mix(h1(i), h1(i + vec2(1.0, 0.0)), f.x), mix(h1(i + vec2(0.0, 1.0)), h1(i + vec2(1.0, 1.0)), f.x), f.y); }\n"
    /* the licks of one side: each broad where it leaves him and a point where it ends */
    "float lick(vec2 p, float t, float n, float v, float s) { float d = step(0.0, p.x) * 3.7 + s;\n"
    "  float q = p.y * n - t * v + d + ns(vec2(p.y * 3.0 - t * 1.7, d)) * 0.7; float f = fract(q);\n"
    "  return (1.0 - f) * smoothstep(0.0, 0.45, f) * 1.25 * (0.35 + 1.1 * h1(vec2(floor(q), d))); }\n"
    /* how far inside the flame a place is */
    "float flame(vec2 p, float t, float s, float big) { float a = abs(p.x) / big; float up = p.y / (0.45 + 0.55 * big);\n"
    "  float w = 0.46 * smoothstep(-0.14, 0.13, up) * (1.0 - smoothstep(0.16, 0.98, up)) + 0.02;\n"
    "  w += (lick(p, t, 3.1, 2.3, s) * 0.20 + lick(p, t, 6.3, 3.7, s + 2.0) * 0.085) * (0.35 + 0.65 * up) * smoothstep(1.0, 0.62, up) * smoothstep(0.0, 0.10, up);\n"
    "  float top = 0.97 - a * 1.05 + (ns(vec2(p.x * 8.0 + s, t * 4.5)) - 0.55) * 0.42 * smoothstep(0.02, 0.22, a) + 0.05 * sin(t * 7.0 + s);\n"
    "  return min(w - a, (top - up) * 0.42); }\n"
    "float bolt(vec2 p, float t, float k) { float q = floor(t * 8.0 + k * 0.37); float r = h1(vec2(q, k * 3.1)); float lo = h1(vec2(k, q)) * 0.55;\n"
    "  float x = (h1(vec2(q + 5.0, k)) * 1.3 - 0.65) + (ns(vec2(p.y * 11.0 + q * 7.0, k)) - 0.5) * 0.42 + (ns(vec2(p.y * 34.0 + q * 3.0, k)) - 0.5) * 0.12;\n"
    "  float d = abs(p.x - x); return step(0.45, r) * step(lo, p.y) * step(p.y, lo + 0.34) * (smoothstep(0.018, 0.0, d) * 1.5 + 0.0045 / (d + 0.02)); }\n"
    "float mote(vec2 p, float t, float n, float v) { vec2 q = vec2(p.x * n, p.y * n * 2.2 - t * v); vec2 i = floor(q), f = fract(q) - 0.5; float r = h1(i + u_t.y);\n"
    "  vec2 at = (vec2(h1(i + 1.7), h1(i + 5.3)) - 0.5) * 0.6; vec2 d = abs(f - at); return step(0.66, r) * smoothstep(0.20, 0.0, d.x * 1.6 + d.y * 0.8); }\n"
    "void main() { vec2 p = v_p; float t = u_t.x; float s = u_t.y; float d = flame(p, t, s, 1.0); vec3 c = vec3(0.0); float a = 0.0;\n"
    "  float line = ns(vec2(p.x * 13.0 + sin(p.y * 3.0 - t) * 0.5, p.y * 1.6 - t * 5.0)); float fine = ns(vec2(p.x * 30.0, p.y * 2.2 - t * 7.5));\n"
    "  float thin = 1.0 - 0.62 * smoothstep(0.35, 0.98, p.y);\n"                                          /* it goes out on its way up */
    "  if (u_k.y > 0.0) { float o = flame(p, t * 0.8, s + 4.0, 1.34) + (line - 0.5) * 0.12; float e = smoothstep(-0.06, 0.26, o); c += u_lo * e * e * 0.50 * thin * u_k.y; a = e * e * 0.40 * thin * min(u_k.y, 1.0); }\n"
    /* no edge anywhere: thin light that gathers towards him, its streaks eating into where it ends */
    "  float q = d + (line - 0.5) * 0.13 + (fine - 0.5) * 0.05; float e = smoothstep(-0.05, 0.15, q); e *= 0.35 + 0.65 * e;\n"
    "  vec3 f = mix(u_lo, u_mid, smoothstep(0.02, 0.17, q)); f = mix(f, u_hi, 0.55 * smoothstep(0.11, 0.21, q) * smoothstep(0.36, 0.20, q));\n"
    "  float deep = smoothstep(0.14, 0.38, d); f = mix(f, u_in, deep * 0.8); float k = 1.0 - 0.62 * deep;\n"
    "  f *= 0.60 + 0.60 * line; f += u_hi * (pow(line, 5.0) * 0.45 + pow(fine, 7.0) * 0.25) * (1.0 - 0.6 * deep);\n"
    "  c = c * (1.0 - 0.6 * e) + f * k * e * thin * 0.95; a = max(a, e * k * thin * min(u_k.w * 1.35, 0.9));\n"
    "  c += u_mid * exp(-abs(min(d, 0.0)) * 9.0) * (1.0 - e) * 0.13 * thin;\n"
    "  vec2 g = vec2(p.x, (p.y - 0.055) * 6.0); float r = length(g); float turn = atan(g.y, g.x);\n"         /* the ground under him */
    "  c += u_mid * smoothstep(0.34, 0.0, abs(r - 0.60 - 0.10 * ns(vec2(turn * 4.0, t * 6.0)))) * 0.22;\n"
    "  if (u_k.z > 0.0) c += mix(u_mid, u_hi, 0.6) * (mote(p, t * (1.0 + u_fx.z), 7.0, 2.6) + mote(p + 3.1, t * (1.0 + u_fx.z), 12.0, 4.2) * 0.8) * u_k.z;\n"
    "  for (int i = 0; i < 2; i++) { if (u_fx.y <= 0.0) break; float w = p.y * 8.5 - t * 4.2 + float(i) * 3.14159; float x = (0.50 - 0.30 * p.y) * sin(w); float b = abs(p.x - x);\n"
    "    c += mix(u_mid, u_hi, 0.7) * (smoothstep(0.028, 0.0, b) + 0.010 / (b + 0.03)) * (0.55 + 0.45 * cos(w)) * (0.35 + 0.65 * line) * smoothstep(0.03, 0.12, p.y) * u_fx.y; }\n"
    "  if (u_k.x > 0.0) c += mix(u_hi, vec3(0.55, 0.80, 1.0), 0.6 * (1.0 - u_fx.w)) * (bolt(p, t, 1.0) + bolt(p, t, 2.0) + bolt(p, t, 3.0) + bolt(p, t, 4.0)) * u_k.x;\n"
    "  if (u_fx.x > 0.0) { vec3 r = 0.5 + 0.5 * cos(6.28318 * (p.y * 0.95 + p.x * 0.35 - t * 0.45 + vec3(0.0, 0.67, 0.33))); float l = dot(c, vec3(0.34, 0.33, 0.33));\n"
    "    c = mix(c, r * r * l * 1.7 + vec3(max(l - 0.85, 0.0) * 0.8), u_fx.x); }\n"
    "  float fade = smoothstep(1.0, 0.62, abs(p.x)) * smoothstep(0.0, 0.07, p.y) * smoothstep(1.0, 0.80, p.y);\n"
    "  gl_FragColor = vec4(c * fade * u_t.z * 0.92, a * fade); }\n";
/* (the render thread) one drawn into the target bound, its corners in clip space */
static void aura_draw(const AuraShot *s, const float clip[4][4]) {
    const int k = s->kind;
    if (k <= 0 || k > AURAS || s_aura_bad) return;
    if (!s_aura_prog) {
        static const char *const name[7] = {"u_t", "u_lo", "u_mid", "u_hi", "u_in", "u_k", "u_fx"};
        s_aura_prog = program(k_aura_vs, k_aura_fs, 1);
        if (!s_aura_prog) { s_aura_bad = 1; return; }
        for (int i = 0; i < 7; i++) s_aura_loc[i] = glGetUniformLocation(s_aura_prog, name[i]);
    }
    float q[4][6];
    for (int i = 0; i < 4; i++) {
        memcpy(q[i], clip[i], 16);
        q[i][4] = i & 1 ? 1.f : -1.f;
        q[i][5] = i & 2 ? 1.f : 0.f;
    }
    glUseProgram(s_aura_prog);
    glUniform3f(s_aura_loc[0], s->time, s->seed, s->power);
    for (int i = 0; i < 4; i++) glUniform3f(s_aura_loc[1 + i], k_aura[k].c[i][0], k_aura[k].c[i][1], k_aura[k].c[i][2]);
    glUniform4f(s_aura_loc[5], k_aura[k].bolts, k_aura[k].second, k_aura[k].motes, k_aura[k].hide);
    glUniform4f(s_aura_loc[6], k_aura[k].hue, k_aura[k].rings, k_aura[k].drift, k_aura[k].own);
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
