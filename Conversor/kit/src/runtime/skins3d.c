/* Pieces of ours on the fighters (skins.c): the astronaut's helmet, backpack and the rest, drawn by the game's own programs.
   Two halves:
   - the game's thread (hle_skin.c) leaves here each fighter's pose as its bones are worked out: where every bone is, the
     form he is in, and where his vertices went;
   - the draw thread's VIF words pass through skin_vif. A fighter is a list of meshes, each its material's constants and GIF
     data and then its strips (UNPACK V4-32 to TOPS: a header (1 for a strip, 0 for a list of triangles; the count), then
     position, normal, s t q of each vertex; MSCNT or MSCAL 8), already skinned by the game, and the whole list comes once for
     each pass (the two of the toon shading, the shadow, the silhouettes). Strips put after a mesh's own are drawn with its
     material, outline and shadow, in every pass.
   Whose a mesh is, its place in the world tells: the constants' first matrix stands where the fighter does. Which of his last
   poses it was made with, the vertices do: some of each bone's are known by their very bits. So:
   - the textures are read for the skin and the form of their owner (the register 0x7D of gs_core.c);
   - one cloth mesh of each form (known by the s t of its first strip) lends its material to the pieces, which go after it,
     each fixed to a bone, coloured by a picture of their own;
   - under the closed helmet the hair is gathered at one point, so nothing of it shows; his arms too, in sleeves of their own;
   - the visor's glass goes last, over what is behind it;
   - and where he stands the small lightning of an aura can be put (aura.h).
   Only the picture changes. Nothing here runs when neither wears anything. */
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "rt.h"
#include "skins.h"
#include "roster.h"

AuraShot g_aura_shot[32];
typedef void (*Emit)(const uint32_t *w, uint32_t n);
typedef struct { float x, y, z; } V3;
static V3 add(V3 a, V3 b) { return (V3){a.x + b.x, a.y + b.y, a.z + b.z}; }
static V3 sub(V3 a, V3 b) { return (V3){a.x - b.x, a.y - b.y, a.z - b.z}; }
static V3 mul(V3 a, float k) { return (V3){a.x * k, a.y * k, a.z * k}; }
static float dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static V3 cross(V3 a, V3 b) { return (V3){a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
static V3 unit(V3 a) { float l = sqrtf(dot(a, a)); return l > 0 ? mul(a, 1 / l) : a; }

/* ---- the poses. A bone's space: the head's and the chest's, the belt's: x to his left, y up, z ahead; the shoulder
   plates': x outwards, y up, z ahead; a limb's: y along the bone, to the hand or the foot, z out of the elbow or the knee */
enum { HEAD, CHEST, HIPS, PAD_R, PAD_L, ARM_R, ARM_L, WRIST_R, WRIST_L, THIGH_R, THIGH_L, SHIN_R, SHIN_L, BONES };
typedef struct { V3 o, x, y, z; } Place;
/* and the joints that whole clothes go with (garment.h): the right one's, the left one's SIDE after it. HALF: turned half as
   much as the joint is from the one before. SHIN, CUFF: where the ankle and the wrist are, turned as the shin and the forearm */
enum { J_HIPS, J_SPINE, J_CHEST, J_BLADE, J_SHOULDER, J_ARM, J_ELBOW, J_WRIST, J_THIGH, J_KNEE, J_ANKLE, J_SHOULDER_HALF, J_ELBOW_HALF, J_WRIST_HALF, J_THIGH_HALF, J_KNEE_HALF, J_SHIN, J_CUFF, J_END, SIDE = J_END - J_BLADE, JOINTS = J_END + SIDE };
#define NODES 80
#define POSES 64      /* (a slow picture may be many steps behind the game) */
typedef struct {
    uint32_t seq;                       /* (odd while being written) */
    int side, chr, costume, form, whole, act;      /* (act: the number of the blow under way; 0: none) */
    V3 root, mid;                       /* where he stands; his hips from there */
    Place bone[BONES], joint[JOINTS], skull;
    V3 part[NODES]; int parts;          /* where each bone is: his hands and his face, not of the skin, are drawn from there */
    uint32_t seen[512];                 /* the hashes of some of his vertices' places */
#ifdef IW_PC_DEBUG
    float node[NODES][16]; int up[NODES], nn;
#endif
} Pose;
static Pose s_pose[POSES];
static uint32_t s_posed;
static struct { float m[NODES][16]; int up[NODES], n, nout; uint32_t out[384]; } s_now;   /* the one being made */

static int worn(int side) { return skin_base(skin_worn(side)); }      /* (what a supreme one is made of) */
static int sparks(int side) { return k_aura[aura_worn(side)].bolts > 0; }
static int wants(int side) { return worn(side) || sparks(side); }
static uint32_t rd32(const uint8_t *m, uint32_t a) { uint32_t v; memcpy(&v, m + (a & (IW_RAM_SIZE - 4u)), 4); return v; }
static uint32_t place_hash(const void *p) {
    uint32_t v[3];
    memcpy(v, p, 12);
    return (v[0] * 0x9E3779B1u ^ v[1] * 0x85EBCA77u ^ v[2] * 0xC2B2AE3Du) | 1;
}
int np_look(int side), np_magic(int side);       /* (netplay.c) */
/* the basalt's one has no forms: the less health he has left, the wider he is open (only his looks; the health
   and the bars it can fill as in cheats.c) */
static int basalt_stage(int side, const uint8_t *m) {
    static float full[2];
    static uint32_t bars[2];
    const uint32_t at = 0x5306e0u + 0x20d0u * (uint32_t)side, can = rd32(m, at + 4);
    float health;
    memcpy(&health, m + at, 4);
    if (can != bars[side]) bars[side] = can, full[side] = 0;      /* (a fight with other bars) */
    if (health > full[side]) full[side] = health;
    float left = full[side] > 0 ? health / full[side] : 1;
#ifdef IW_PC_DEBUG
    if (getenv("IW_HURT")) left = 1 - (1 - left) * (float)atof(getenv("IW_HURT"));      /* (to see them all in a short fight) */
#endif
    const int stage = left > .75f ? 0 : left > .50f ? 1 : left > .25f ? 2 : 3;
#ifdef IW_PC_DEBUG
    static int last[2];
    if (stage != last[side]) last[side] = stage, rt_log("basalt: side %d stage %d, health %.0f of %.0f", side, stage, health, full[side]);
#endif
    return stage;
}
int pose_begin(const uint8_t *m, uint32_t gp, uint32_t who) {
    for (int i = 0; i < 2; i++) skin_wear(i, np_look(i) & 255, np_look(i) >> 8), magic_wear(i, np_magic(i));
    const uint32_t b = rd32(m, gp - 0x7380u) + 0x800u;
    if ((who != b && who != b + 0x20d0u) || !wants(who != b)) return 0;
    Pose *p = &s_pose[s_posed % POSES];
    __atomic_store_n(&p->seq, 2 * s_posed + 1, __ATOMIC_RELEASE);
    p->side = who != b;
    p->chr = m[0x5d7f84 + 2 * p->side];
    p->costume = (int)rd32(m, who + 0xb90);
    p->form = (int)rd32(m, who + 0xb94);
    const uint32_t step = rd32(m, who + 0x1830);
    p->act = step >= 0x100000u && step < IW_RAM_SIZE ? (int)(rd32(m, step + 24) & 0xffff) : 0;
    if (worn(p->side) == SKIN_BASALT && p->chr == CHR_SBUU) p->form = basalt_stage(p->side, m);
#ifdef IW_PC_DEBUG
    if (getenv("IW_FORM")) p->form = atoi(getenv("IW_FORM"));      /* (to look at one without the ki for it) */
#endif
    const uint32_t r[3] = {rd32(m, who + 0x30), rd32(m, who + 0x34), rd32(m, who + 0x38)};
    memcpy(&p->root, r, 12);
    s_now.n = s_now.nout = 0;
    return 1;
}
/* the same for the one shown while fighters are chosen; shown: the preview's record, +0xb2 whose side, +0xb4 the model, +0xb6 the costume */
int pose_begin_wheel(const uint8_t *m, uint32_t shown) {
    const uint8_t *r = m + (shown & (IW_RAM_SIZE - 1u));
    if (r + 256 > m + IW_RAM_SIZE) return 0;
    const int side = r[0xb2] & 1;
#ifdef IW_PC_DEBUG
    static uint32_t last;
    const uint32_t now = rd32(m, shown + 0xb4) ^ (uint32_t)side << 31 ^ (uint32_t)np_look(side) << 20;
    if (getenv("IW_WHEEL_LOG") && now != last) last = now, rt_log("wheel: side %d model %d costume %d fighter %d look %d", side, r[0xb4] | r[0xb5] << 8, r[0xb6] | r[0xb7] << 8, m[0x5d7f84 + 2 * side], np_look(side));
#endif
    for (int i = 0; i < 2; i++) skin_wear(i, np_look(i) & 255, np_look(i) >> 8), magic_wear(i, np_magic(i));
    if (!worn(side)) return 0;
    Pose *p = &s_pose[s_posed % POSES];
    __atomic_store_n(&p->seq, 2 * s_posed + 1, __ATOMIC_RELEASE);
    p->side = side, p->chr = m[0x5d7f84 + 2 * side], p->costume = r[0xb6] | r[0xb7] << 8, p->form = 0, p->act = 0;
    float at[4];                           /* (how far it has still to slide in; where it stands, in a world seen from behind) */
    memcpy(at, r + 0xb8, 4), memcpy(at + 1, r + 0xc0, 12);
    p->root = (V3){-(at[1] + (side ? at[0] : -at[0])), at[2], -at[3]};
    s_now.n = s_now.nout = 0;
    return 1;
}
void pose_node(int at, int up, const float M[16]) {
    if (at >= NODES) return;
    memcpy(s_now.m[at], M, 64);
    s_now.up[at] = up;
    s_now.n = at + 1;
}
void pose_probe(uint32_t out) { if (s_now.nout < 384) s_now.out[s_now.nout++] = out; }
static V3 axis(int n, int k) { return (V3){s_now.m[n][4 * k], s_now.m[n][4 * k + 1], s_now.m[n][4 * k + 2]}; }
static Place place(int n, V3 o, V3 x, V3 y, V3 z) {     /* from the node's axes */
    const V3 a = axis(n, 0), b = axis(n, 1), c = axis(n, 2);
#define OF(v) add(add(mul(a, (v).x), mul(b, (v).y)), mul(c, (v).z))
    return (Place){add(axis(n, 3), OF(o)), OF(x), OF(y), OF(z)};
#undef OF
}
/* y along the limb n (its children along its x), z the way the limb before it (up) goes on past the joint */
static Place limb(int n, int up, float along, V3 still) {
    const V3 y = unit(axis(n, 0)), d = unit(axis(up, 0));
    V3 z = sub(d, mul(y, dot(d, y)));
    /* (nearly straight, the joint says little: the node's own axis then, which way measured when bent) */
    V3 s = add(mul(unit(axis(n, 1)), still.y), mul(unit(axis(n, 2)), still.z));
    z = unit(add(z, mul(s, .35f)));
    z = unit(sub(z, mul(y, dot(z, y))));
    return (Place){add(axis(n, 3), mul(y, along)), cross(y, z), y, z};
}
/* how each joint has turned and gone from where it is in the model as made (its arms straight out): o where it is, x y z
   where the model's own axes point now */
static const V3 k_joint[J_SHOULDER_HALF] = {{0, -.972f, 0}, {0, 1.109f, 0}, {0, 2.379f, 0}, {.073f, 4.17f, .668f}, {1.902f, 3.933f, 0}, {1.902f, 3.933f, 0}, {4.3f, 3.933f, 0}, {6.655f, 3.933f, 0}, {1, -.481f, 0}, {1, -4.751f, 0}, {1, -9.309f, 0}};
static Place half(const Place *a, const Place *b) {
    Place p = {b->o, unit(add(a->x, b->x)), add(a->y, b->y), {0, 0, 0}};
    p.y = unit(sub(p.y, mul(p.x, dot(p.x, p.y))));
    p.z = cross(p.x, p.y);
    return p;
}
static void joints_of(Place *j, const int node[2][J_SHOULDER_HALF]) {
    /* the model's x y z, in each joint's own axes (1 its x, 2 its y, 3 its z) */
    static const int8_t own[2][J_SHOULDER_HALF][3] = {
        {{1, 2, 3}, {1, 2, 3}, {1, 2, 3}, {-1, 3, 2}, {1, 2, 3}, {-1, 3, 2}, {-1, 3, 2}, {-1, -2, 3}, {3, -1, -2}, {3, -1, -2}, {3, -2, 1}},
        {{1, 2, 3}, {1, 2, 3}, {1, 2, 3}, {1, -3, 2}, {-1, 2, -3}, {1, -3, 2}, {1, -3, 2}, {1, -2, -3}, {3, -1, -2}, {3, -1, -2}, {3, -2, 1}}};
    for (int s = 0; s < 2; s++) {
        for (int k = s ? J_BLADE : 0; k < J_SHOULDER_HALF; k++) {
            Place *p = &j[k + s * SIDE];
            V3 a[3];
            for (int i = 0; i < 3; i++) { const int w = own[s][k][i]; a[i] = mul(unit(axis(node[s][k], (w < 0 ? -w : w) - 1)), w < 0 ? -1.f : 1.f); }
            *p = (Place){axis(node[s][k], 3), a[0], a[1], a[2]};
        }
        Place *p = &j[s * SIDE];
        p[J_SHOULDER_HALF] = half(&p[J_BLADE], &p[J_SHOULDER]);
        p[J_ELBOW_HALF] = half(&p[J_ARM], &p[J_ELBOW]);
        p[J_WRIST_HALF] = half(&p[J_ELBOW], &p[J_WRIST]);
        p[J_THIGH_HALF] = half(&j[J_HIPS], &p[J_THIGH]);
        p[J_KNEE_HALF] = half(&p[J_THIGH], &p[J_KNEE]);
        p[J_SHIN] = p[J_KNEE], p[J_SHIN].o = p[J_ANKLE].o;
        p[J_CUFF] = p[J_ELBOW], p[J_CUFF].o = p[J_WRIST].o;
    }
}
static void joints(Place *j, int la, int le, int ll) {
    const int node[2][J_SHOULDER_HALF] = {{1, 8, 9, 10, 11, 12, 13, 14, 3, 4, 5}, {1, 8, 9, la, la + 1, la + 2, le, le + 1, ll + 1, ll + 2, ll + 3}};
    joints_of(j, node);
}
/* the same bones in another fighter's model, whose numbers they have not: found by what hangs from what. The hips are 1; the
   spine's child, the chest, has three limbs or more; a hand and a foot are where two bones end, the hand six steps from the
   hips, the foot three. left: 1 his left arm comes first, 2 his left leg. 0: not such a one */
static int skeleton(const int *up, int n, int left, int node[2][J_SHOULDER_HALF], int *head) {
    int spine = -1, chest = -1, na = 0, nl = 0, arm[2][5], kids[NODES] = {0}, ends[NODES] = {0};
    int leg[2][3];
    for (int i = 1; i < n; i++) if (up[i] >= 0) kids[up[i]]++;
    for (int i = 1; i < n; i++) if (up[i] >= 0 && !kids[i]) ends[up[i]]++;
    for (int i = 2; i < n && chest < 0; i++) if (up[i] >= 0 && up[up[i]] == 1 && kids[i] >= 3) chest = i, spine = up[i];
    if (chest < 0) return 0;
    for (int i = 2; i < n; i++) {
        if (ends[i] < 2) continue;
        int row[7] = {i}, l = 1;
        while (l < 7 && row[l - 1] >= 0 && up[row[l - 1]] > 1) row[l] = up[row[l - 1]], l++;
        if (l == 7 && row[5] == chest && na < 2) { for (int k = 0; k < 5; k++) arm[na][k] = row[4 - k]; na++; }
        if (l == 4 && row[3] != spine && up[row[3]] == 1 && nl < 2) { for (int k = 0; k < 3; k++) leg[nl][k] = row[2 - k]; nl++; }
    }
    if (na < 2 || nl < 2) return 0;
    *head = -1;
    for (int i = 2; i < n; i++) if (up[i] >= 0 && up[up[i]] == chest && kids[i] >= 3 && i != arm[0][1] && i != arm[1][1]) *head = i;
    if (*head < 0) return 0;
    for (int s = 0; s < 2; s++) {
        const int *a = arm[s ^ (left & 1)], *l = leg[s ^ (left >> 1 & 1)], row[J_SHOULDER_HALF] = {1, spine, chest, a[0], a[1], a[2], a[3], a[4], l[0], l[1], l[2]};
        memcpy(node[s], row, sizeof row);
    }
    return 1;
}
static int left_first(int chr, int form) { return k_fit[k_fit_of[chr][form < 0 ? 0 : form < 6 ? form : 5]].left; }
/* how large he is next to Goku, in whose measure the clothes are */
static float body_size(int chr) { return chr == CHR_PICCOLO ? 1.125f : chr == CHR_TRUNKS ? .93f : chr == CHR_VEGETA ? .875f : 1; }
/* (Krillin's legs and arms are short for his body: a limb's cloth shrinks more along it than around it) */
static V3 fitted(int chr, int joint, V3 v) {
    if (chr != CHR_KRILLIN) return mul(v, body_size(chr));
    if (joint >= J_THIGH && joint <= J_ANKLE) return (V3){v.x * .82f, v.y * .61f, v.z * .84f};
    if (joint >= J_ARM && joint <= J_WRIST) return (V3){v.x * .73f, v.y * .80f, v.z * .80f};
    return (V3){v.x * .80f, v.y * .79f, v.z * .87f};
}
static V3 scaled(V3 v, V3 k) { return (V3){v.x * k.x, v.y * k.y, v.z * k.z}; }
/* a place on whole clothes, and its normal, now (form: a pack's, cut to each fighter's measure; -1: Goku's and a few others') */
static V3 turn(const Place *w, V3 v);
static V3 demon_size(int who, int form, int bone);
static void sewn(const Place *j, int chr, int form, const uint8_t b[4], const float w[4], V3 p, V3 n, V3 *at, V3 *out) {
    static const uint8_t of[J_END - J_SHOULDER_HALF] = {J_SHOULDER, J_ELBOW, J_WRIST, J_THIGH, J_KNEE};
    *at = *out = (V3){0, 0, 0};
    for (int i = 0; i < 4 && w[i] > .001f; i++) {
        const int left = b[i] >= J_END, one = left ? b[i] - SIDE : b[i];
        const int base = one >= J_SHOULDER_HALF ? of[one - J_SHOULDER_HALF] : one;
        V3 o = k_joint[base];
        if (one >= J_BLADE && !left) o.x = -o.x;
        *at = add(*at, mul(add(j[b[i]].o, turn(&j[b[i]], form < 0 ? fitted(chr, base, sub(p, o)) : scaled(sub(p, o), demon_size(demon_of(chr), form, 200 + base)))), w[i]));
        *out = add(*out, mul(turn(&j[b[i]], n), w[i]));
    }
}
static int child(int up, int after) {
    for (int i = after + 1; i < s_now.n; i++) if (s_now.up[i] == up) return i;
    return -1;
}
void pose_end(const uint8_t *m) {
    Pose *p = &s_pose[s_posed % POSES];
    memset(p->seen, 0, sizeof p->seen);
    for (int i = 0; i < s_now.nout; i++) {
        const uint32_t h = place_hash(m + (s_now.out[i] & (IW_RAM_SIZE - 16u)));
        for (uint32_t k = h >> 9;; k++) {
            uint32_t *e = &p->seen[k & 511];
            if (*e == h) break;
            if (!*e) { *e = h; break; }
        }
    }
    /* his bones: hips 1, right leg 2-5, chest 9, right arm 10-14, neck 17, head 18 in all his forms; the hair's nodes
       come then, as many as it has, and after them the left arm (the chest's) and the left leg (the hips') */
    p->parts = s_now.n;
    for (int i = 0; i < s_now.n; i++) p->part[i] = axis(i, 3);
    p->whole = 0;
    p->mid = s_now.n > 1 ? axis(1, 3) : (V3){0, 7, 0};
    /* (Piccolo's the same but for the nodes that stretch his left arm, between the shoulder and the elbow) */
    const int pic = p->chr == CHR_PICCOLO && p->costume == 0;
    const int la = child(9, 17), x = la > 0 ? child(1, la) : -1, ll = x > 0 && s_now.up[x + 1] != x ? child(1, x) : x;
    if ((p->chr == CHR_GOKU || pic) && s_now.n > 40 && la > 0 && ll > 0 && la + 4 < s_now.n && ll + 3 < s_now.n && s_now.up[18] == 17 && s_now.up[17] == 9) {
        const V3 X = {1, 0, 0}, Y = {0, 1, 0}, Z = {0, 0, 1}, O = {0, 0, 0};
        Place *b = p->bone;
        b[HEAD] = place(18, (V3){0, .034f, .67f}, X, (V3){0, .987f, .164f}, (V3){0, -.164f, .987f});
        p->skull = place(18, O, X, Y, Z);
        b[CHEST] = place(9, (V3){0, 1.155f, -.301f}, X, (V3){0, .993f, -.122f}, (V3){0, .122f, .993f});
        b[HIPS] = place(1, O, X, Y, Z);
        for (int s = 0; s < 2; s++) {
            const int a = s ? la + 2 : 12, l = s ? ll + 1 : 3, e = pic && s ? child(a, a + 1) : a + 1;
            if (e < 0) break;
            const V3 up = b[CHEST].y, side = mul(b[CHEST].x, s ? 1.f : -1.f);
            const V3 out = unit(add(mul(side, .8f), mul(unit(axis(a, 0)), .45f)));
            Place q = {axis(a, 3), out, O, O};
            q.y = unit(sub(up, mul(out, dot(up, out))));
            q.z = s ? cross(q.x, q.y) : cross(q.y, q.x);
            b[PAD_R + s] = q;
            b[ARM_R + s] = limb(a, a, 0, Z);
            b[WRIST_R + s] = limb(e, a, 1.5f, (V3){0, 0, s ? 1.f : -1.f});
            b[THIGH_R + s] = limb(l, l, 0, Z);
            b[SHIN_R + s] = limb(l + 1, l, 0, Z);
        }
        joints(p->joint, la, pic ? child(la + 2, la + 3) : la + 3, ll);
        p->whole = 1;
    }
    int node[2][J_SHOULDER_HALF], head;
    if (p->chr != CHR_GOKU && !pic && demon_of(p->chr) >= 0 && (p->costume == 0 || p->chr == CHR_SBUU) && s_now.n > 40 && skeleton(s_now.up, s_now.n, left_first(p->chr, p->form), node, &head)) {
        const V3 X = {1, 0, 0}, Y = {0, 1, 0}, Z = {0, 0, 1}, O = {0, 0, 0};
        joints_of(p->joint, node);
        p->bone[HEAD] = p->skull = place(head, O, X, Y, Z);
        p->bone[CHEST] = p->joint[J_CHEST], p->bone[HIPS] = p->joint[J_HIPS];
        for (int s = 0; s < 2; s++) p->bone[WRIST_R + s] = p->joint[J_WRIST + s * SIDE];
        p->whole = 1;
    }
#ifdef IW_PC_DEBUG
    memcpy(p->node, s_now.m, sizeof p->node); memcpy(p->up, s_now.up, sizeof p->up); p->nn = s_now.n;
#endif
    __atomic_store_n(&p->seq, 2 * s_posed + 2, __ATOMIC_RELEASE);
    __atomic_store_n(&s_posed, s_posed + 1, __ATOMIC_RELEASE);
#ifdef IW_PC_DEBUG
    if (getenv("IW_POSE_LOG")) {
        static unsigned n;
        if (n++ % 60 < 2 && p->whole)
            for (int s = 0; s < 2; s++) {
                const int a = s ? la + 2 : 12, l = s ? ll + 1 : 3;
                const V3 d = unit(axis(a, 0)), e = unit(axis(l, 0));
                rt_log("pose: side %d form %d nodes %d limb %d: elbow %.2f %.2f %.2f, knee %.2f %.2f %.2f", p->side, p->form, s_now.n, s,
                       dot(d, axis(a + 1, 0)), dot(d, axis(a + 1, 1)), dot(d, axis(a + 1, 2)), dot(e, axis(l + 1, 0)), dot(e, axis(l + 1, 1)), dot(e, axis(l + 1, 2)));
            }
    }
#endif
}

#include "suit.h"

/* ---- the stream */
enum { OUT, OTHER, HAIR, ARMS, MATERIAL, GONE, BELT, SLEEVED, BREAST };
/* his meshes that matter, by their first strip: its vertices, its s t */
static const struct { uint32_t n; uint64_t hash; uint8_t kind; } k_mesh[] = {
    {13, 0xe35a63e9ca515bf2ull, HAIR}, {12, 0xc84da17f165bf954ull, HAIR}, {9, 0x04810b771e3a90daull, HAIR},
    {51, 0xce6c6573e78592bdull, HAIR}, {17, 0xb4beb556a1d5ead9ull, HAIR}, {7, 0x3cb0d67a68b41bf1ull, HAIR},   /* Kaioken's, the third's, the fourth's */
    {27, 0xb5f22acc60b68a2aull, ARMS}, {50, 0x63f44612ae45a961ull, ARMS},
    {19, 0x21cd5f3f79c4a0caull, MATERIAL},      /* the shirt under the other: all forms but the fourth */
    {35, 0xd1aa1ed1a2f381d8ull, MATERIAL},      /* the fourth's trousers */
    {20, 0x8269ffaee5c9a253ull, MATERIAL},      /* Piccolo's shirt */
};
/* what is not drawn under whole clothes, but for the MATERIAL above: Goku's trousers, his ankles' ropes, his shirt; the
   fourth's fur, back, belt, what hangs from it; Piccolo's trousers, arms, belt. SLEEVED: arms, thinner where they are in a sleeve. BREAST: his face's, that goes down to it: flatter there. BELT: his belt, not his wrist bands */
static const struct { uint32_t n; uint64_t hash; uint8_t kind; } k_under[] = {
    {41, 0x9f5492bfc55d1ac8ull, GONE}, {49, 0x19cd07c258cf9d8cull, GONE}, {14, 0x11149d87c90b6832ull, GONE}, {19, 0xf638998621cb0288ull, GONE}, {12, 0xd876d8bb65f95ddcull, BELT},
    {13, 0xd0c2e7bffb14ada1ull, GONE}, {19, 0xc5c94648d8bd6966ull, GONE}, {23, 0x18b0874f273dca31ull, GONE}, {36, 0xf160a07cf9428713ull, GONE},
    {45, 0x3a1d55d9e4c7289eull, GONE}, {39, 0x744230e125f72101ull, GONE}, {27, 0xb5f22acc60b68a2aull, SLEEVED}, {50, 0x63f44612ae45a961ull, SLEEVED}, {38, 0xf5f4c59070e61d58ull, SLEEVED}, {14, 0x4907e04cec637eefull, GONE}, {25, 0x376fe9d893a0711full, BREAST}};
/* what the others' first costumes are made of, under whole clothes. Trunks', as he is and a Super Saiyan: a mesh of his jacket lends its material (the shirt's is lit too harshly
   in the second); the rest of it, its badge, the shirt, the belt, the fly and the strap ahead are not drawn */
static const struct { uint32_t n; uint64_t hash; uint8_t kind, chr; } k_wear[] = {
    {9, 0xcf7606028ced7cdbull, MATERIAL, CHR_TRUNKS}, {11, 0x8e991cd64d2fd455ull, GONE, CHR_TRUNKS}, {11, 0x8db80fd074295658ull, GONE, CHR_TRUNKS}, {25, 0x7540882d994e5bf8ull, GONE, CHR_TRUNKS}, {27, 0x6fd09cfd2b810aecull, GONE, CHR_TRUNKS},
    {7, 0x01463dd3225241e7ull, GONE, CHR_TRUNKS}, {7, 0x2eac50dfa8524aa3ull, GONE, CHR_TRUNKS}, {17, 0x2d01ff770ba59e2cull, GONE, CHR_TRUNKS}, {6, 0x86d65e81cd123eecull, GONE, CHR_TRUNKS}, {18, 0x67816d82cf9a119eull, GONE, CHR_TRUNKS}, {7, 0x9d9a2435f2c13fe1ull, GONE, CHR_TRUNKS},
    /* Krillin's: his shirt; the one under it, the belt */
    {21, 0x02f9ef55f7fd60bbull, MATERIAL, CHR_KRILLIN}, {19, 0x21cd5f3f79c4a0caull, GONE, CHR_KRILLIN}, {12, 0x0343c7f1eb862622ull, GONE, CHR_KRILLIN}, {9, 0x0e472e20c8a0fb46ull, GONE, CHR_KRILLIN}, {10, 0x317461b2b176bcd9ull, GONE, CHR_KRILLIN},
    /* Vegeta's: his body and arms, as he is and a Super Saiyan, the second, the fourth (and there the belt) */
    {24, 0xabb2a6200cf41838ull, MATERIAL, CHR_VEGETA}, {39, 0x3a848ec412690e9dull, GONE, CHR_VEGETA}, {25, 0x0497799cea098be2ull, MATERIAL, CHR_VEGETA}, {43, 0x8f1685549d9e55a4ull, GONE, CHR_VEGETA},
    {13, 0xd0c2e7bffb14ada1ull, GONE, CHR_VEGETA}, {17, 0xb380d15bf297b8c4ull, MATERIAL, CHR_VEGETA}, {19, 0xc5c94648d8bd6966ull, GONE, CHR_VEGETA}, {50, 0xacb1064de59adb72ull, GONE, CHR_VEGETA}, {7, 0x44e1452746fe27ebull, GONE, CHR_VEGETA}};
typedef struct { uint32_t w[400], n; } Material;
/* what went by of a fighter's list in a pass. The toon shading's two come mixed, a mesh in one and then in the other: kept
   apart (the second draws with the context 2) */
typedef struct {
    Material cloth;
} Pass;
static Pass s_passes[2] __attribute__((aligned(64))), *s_p = s_passes;
static int s_mesh, s_hairless;
static float s_con[28][4];                              /* the mesh at hand's constants: its place, the light's, the picture's */
static Material s_set;                                  /* and its GIF data but for the textures' */
static uint32_t s_rec, s_fresh;
static uint32_t s_from;                                 /* the pose found for the mesh going by, plus 1 */
static int s_side = -1, s_matched;                      /* whose it is (-1: nobody's) */
static Pose s_at;                                       /* his pose */
static uint32_t s_look;                                 /* what the textures are being read for */
static uint32_t s_held[3 + 1 + 1024] __attribute__((aligned(64)));   /* a strip cut by the end of the words, after three NOPs */
static uint32_t s_nheld, s_want, s_skip;

static uint64_t st_hash(const uint32_t *d, uint32_t n, uint32_t per) {
    uint64_t h = 1469598103934665603ull;
    for (uint32_t v = 0; v < n; v++) {
        const uint8_t *p = (const uint8_t *)&d[4 + per * v + per - 4];
        for (int i = 0; i < 8; i++) h = (h ^ p[i]) * 1099511628211ull;
    }
    return h;
}
static uint32_t data_words(uint32_t code) {
    uint32_t cmd = code >> 24 & 0x7F, num = code >> 16 & 0xFF, imm = code & 0xFFFF;
    if (!num) num = 256;
    if (cmd >= 0x60) return ((32u >> (cmd & 3)) * ((cmd >> 2 & 3) + 1) * num + 31) / 32;
    switch (cmd) {
    case 0x50: case 0x51: return (imm ? imm : 65536) * 4;
    case 0x4A: return num * 2;
    case 0x20: return 1;
    case 0x30: case 0x31: return 4;
    }
    return 0;
}
#define HEADER 0x6C0B4030u     /* UNPACK of a mesh's eleven quadwords: its GIF tags first */
/* the last header of a material: its first tag's PRIM and so */
static uint32_t prim(const Material *q) {
    uint32_t v = 0;
    for (uint32_t i = 0; i + 2 < q->n; i += 1 + data_words(q->w[i]))
        if (q->w[i] == HEADER) v = q->w[i + 2];
    return v;
}
/* a register of ours in the GS's stream */
static void reg(uint32_t r, uint32_t v, Emit emit) {
    const uint32_t b[12] __attribute__((aligned(64))) = {0, 0, 0, 0x50000002u, 0x8001u, 0x10000000u, 0xE, 0, v, 0, r, 0};
    emit(b, 12);
}
static void look_at(uint32_t v, Emit emit) {
    if (v == s_look) return;
    s_look = v;
    reg(0x7D, v, emit);
}
/* one of his poses, whole (the game's thread may be writing the oldest) */
static int take(uint32_t i) {
    const Pose *p = &s_pose[i % POSES];
    const uint32_t q = __atomic_load_n(&p->seq, __ATOMIC_ACQUIRE);
    if (q & 1 || !q) return 0;
    Pose t = *p;
    __atomic_thread_fence(__ATOMIC_ACQUIRE);
    if (__atomic_load_n(&p->seq, __ATOMIC_RELAXED) != q) return 0;
    s_at = t;
    return 1;
}
/* the aura of one whose meshes are going by: put once a picture, when the first pass of them is over, so that what it covers
   is there already */
static struct { int on, done; unsigned frame; uint32_t pose; float w[4][4], m[4][4]; } s_due[2];
static void aura_shot(int side, int kind, float far, float seed, Emit emit) {
    static uint32_t n;
    AuraShot *a = &g_aura_shot[n & 31];
    const float (*m)[4] = (const float (*)[4])s_due[side].m;
    const Pose *p = &s_at;
    /* (the matrix is the world's: he is put there first) across: level, and no nearer at one end than at the other */
    const float (*w)[4] = (const float (*)[4])s_due[side].w;
    V3 r = unit(cross((V3){0, 1, 0}, (V3){m[0][3], m[1][3], m[2][3]})), back = unit((V3){m[0][3], 0, m[2][3]});
    const V3 h = p->mid, at = {h.x * w[0][0] + h.y * w[1][0] + h.z * w[2][0] + w[3][0], h.x * w[0][1] + h.y * w[1][1] + h.z * w[2][1] + w[3][1],
                               h.x * w[0][2] + h.y * w[1][2] + h.z * w[2][2] + w[3][2]};
    const V3 c = add(at, mul(back, far));
    const float low = h.y < 7.2f ? -h.y - .2f : -7.4f;      /* (from his feet, not from under the floor) */
    for (int k = 0; k < 4; k++) {
        const V3 q = add(add(c, mul(r, k & 1 ? 12.5f : -12.5f)), (V3){0, k & 2 ? low + 27.5f : low, 0});
        for (int i = 0; i < 4; i++) a->v[k][i] = q.x * m[0][i] + q.y * m[1][i] + q.z * m[2][i] + m[3][i];
    }
    static uint64_t t0;
    if (!t0) t0 = rt_now_us();
    a->kind = kind;
    a->time = (float)((rt_now_us() - t0) % 600000000ull) * 1e-6f;
    a->seed = seed;
    a->power = 1.1f + .06f * (float)(p->form > 5 ? 5 : p->form < 0 ? 0 : p->form);
    __atomic_thread_fence(__ATOMIC_RELEASE);
    reg(0x7C, n++ & 31, emit);
}
static void aura_put(int side, Emit emit) {
    s_due[side].on = 0;
    if (k_aura[aura_worn(side)].bolts > 0) aura_shot(side, aura_worn(side), 1.2f, side ? 37.f : 11.f, emit);
}

static void aura_near(int side, Emit emit) {
    extern unsigned gGsFrame;
    for (int i = 0; i < 2; i++)
        if (s_due[i].on && (i != side || memcmp(s_due[i].m, s_con[8], 64))) {
            const Pose keep = s_at;
            if (side == i || (s_pose[s_due[i].pose % POSES].side == i && take(s_due[i].pose))) aura_put(i, emit);
            s_due[i].on = 0;
            s_at = keep;
        }
    if (side < 0 || !sparks(side)) return;
    /* (once a picture. The count of them may go up in the middle of one, so his shadow, whose picture is a small one, tells
       that he has been drawn; where there is none, his turn again after the
       other's does, or another pose) */
    static int turn;
    const float *m = &s_con[8][0];
    if (m[0] * m[0] + m[4] * m[4] + m[8] * m[8] < 200.f * 200.f) { s_due[side].done = 0; return; }
    if (side != turn && s_due[side].done) s_due[0].done = s_due[1].done = 0;
    turn = side;
    if (!s_due[side].done || gGsFrame - s_due[side].frame > 1 || (gGsFrame != s_due[side].frame && s_due[side].pose != s_from - 1)) {
        s_due[side].done = 1;
        s_due[side].frame = gGsFrame;
        s_due[side].on = 1;
        s_due[side].pose = s_from - 1;
        memcpy(s_due[side].m, s_con[8], 64);
        memcpy(s_due[side].w, s_con[0], 64);
    }
}
/* the look for a mesh that is no skin of anybody's: a hand, a face, a cape. The one whose bones are nearest has it; only its
   picture is looked after, and that is his or it stays as it was. (Its place may be far from the bone it goes with, Syn's
   shin's six from any, and nearer the other's when they are close: SK_GUESS then, and the picture tells, skin_guess) */
static uint32_t part_look(V3 at, uint32_t last) {
    float least = 144;
    uint32_t v = 0;
    int chr[2] = {-1, -1}, whom = -1;
    if (!worn(0) && !worn(1)) return 0;
    for (uint32_t i = last; i-- && last - i <= 4;) {
        const Pose *p = &s_pose[i % POSES];
        const uint32_t q = __atomic_load_n(&p->seq, __ATOMIC_ACQUIRE);
        if (q & 1 || !q) continue;
        const V3 d = sub(at, p->root);
        float near_ = 1e9f;
        for (int k = 2; k < p->parts && k < NODES; k++) { const V3 e = sub(d, p->part[k]); near_ = fminf(near_, dot(e, e)); }
        const int look = skin_look(skin_worn(p->side), p->chr, p->form), form = p->form, side = p->side & 1, his = p->chr;
        __atomic_thread_fence(__ATOMIC_ACQUIRE);
        if (__atomic_load_n(&p->seq, __ATOMIC_RELAXED) != q) continue;
        if (chr[side] < 0) chr[side] = his, skin_side_look[side] = look >= SK_DEMONS ? sk_wear(skin_worn(side), his, form) : 0;
        if (near_ >= least) continue;
        least = near_, whom = side, v = look >= SK_DEMONS ? sk_wear(skin_worn(side), his, form) : 0;
    }
    const int both = chr[0] >= 0 && chr[1] >= 0;
    if (whom < 0) {                                          /* (near nobody, as a cape's before it has moved: the picture tells) */
        if (chr[0] < 0 && chr[1] < 0) return 0;
        if (both && chr[0] == chr[1] && skin_side_look[0] != skin_side_look[1]) return 0;
        whom = chr[0] < 0, v = skin_side_look[whom];
    } else if (!v && least <= 9) return 0;
    if (both && chr[!whom] != chr[whom] && skin_side_look[!whom]) v |= SK_GUESS | (whom ? 0 : SK_GUESS_1);
    return v;
}
static uint32_t s_part;                                 /* the look of a mesh that is a part of somebody: his cape, his armour's plates */
/* the constants of a mesh have gone by: whose is it, which of his poses, the latest until the vertices tell */
static void whose(Emit emit) {
    const uint32_t last = __atomic_load_n(&s_posed, __ATOMIC_ACQUIRE);
    const V3 at = {s_con[3][0], s_con[3][1], s_con[3][2]};
    static V3 was;
    const int same = s_side >= 0 && !memcmp(&was, &at, 12);
    int side = same ? s_side : -1;
    if (!same && s_con[3][3] == 1) {
        for (uint32_t i = last; i-- && last - i <= POSES - 4 && side < 0;) {
            const V3 d = sub(s_pose[i % POSES].root, at);
            if (dot(d, d) < 1e-4f && take(i)) side = s_at.side, s_from = i + 1;
        }
        s_matched = 0;
    }
    was = at;
    s_side = side;
    const int skin = side >= 0 ? skin_worn(side) : 0;
    const int look = skin ? skin_look(skin, s_at.chr, s_at.form) : 0;
    s_part = side < 0 && s_con[3][3] == 1 ? part_look(at, last) : 0;
    look_at(look ? sk_wear(skin, s_at.chr, s_at.form) : s_part, emit);
    aura_near(side, emit);
    s_p = &s_passes[prim(&s_set) >> 24 & 1];
}
static void match(const uint32_t *d, uint32_t n) {
    const uint32_t last = s_from;
    for (uint32_t v = 0; v < n && !s_matched; v++) {
        const uint32_t h = place_hash(&d[4 + 12 * v]);
        for (uint32_t i = last; i-- && last - i <= 12 && !s_matched;) {
            const Pose *p = &s_pose[i % POSES];
            if (p->side != s_side) continue;
            for (uint32_t k = h >> 9, t = 0; t < 512 && p->seen[k & 511]; k++, t++)
                if (p->seen[k & 511] == h) { s_matched = take(i); break; }
        }
    }
}
/* he wears one with pieces */
static int pieces(void) { const int k = s_side >= 0 ? worn(s_side) : 0; return k && !dyed(k) && s_at.whole && skin_fits(skin_worn(s_side), s_at.chr); }
static int look_now(void) { return skin_look(skin_worn(s_side), s_at.chr, s_at.form); }
static int legend(void) { return pieces() && (tier_of(skin_worn(s_side)) == 3 || skin_worn(s_side) == SKIN_BLACK_GOLD); }
static int clad(void) { return pieces() && (worn(s_side) == SKIN_NATAL || legend()); }      /* (whole clothes: nothing of his own under them) */
static int fiend(void) { return pieces() && look_now() >= SK_DEMONS; }
static int casual(void) { return pieces() && !fiend() && worn(s_side) >= SKIN_DRIVER; }
static int astronaut(void) { return pieces() && worn(s_side) >= SKIN_ASTRONAUT && worn(s_side) <= SKIN_DEMON && !fiend(); }

/* (declared above, for the clothes) */
static V3 turn(const Place *w, V3 v) { return add(add(mul(w->x, v.x), mul(w->y, v.y)), mul(w->z, v.z)); }
static void colour_at(float *st, int c, float u, float v) {
    if (c >= P_WHOLE) { st[0] = u; st[1] = v; return; }
    if (c < P_FIRST) { st[0] = ((float)(c & 7) + .5f) / 8; st[1] = ((float)(c >> 3) + .5f) / 8; return; }
    c -= P_FIRST;
    st[0] = ((float)(c & 3) + .03f + .94f * u) / 4;
    st[1] = .25f + ((float)(c >> 2) + .03f + .94f * v) / 4;
}
/* the cloth's material again; glass: mixed with what is there, and leaving no depth (what comes later, as the eyes of his
   other forms, still shows) */
static void material(int glass, Emit emit) {
    static uint32_t b[400] __attribute__((aligned(64)));
    const uint32_t n = s_p->cloth.n;
    memcpy(b, s_p->cloth.w, n * 4);
    for (uint32_t i = 0; glass && i < n;) {
        const uint32_t code = b[i++];
        if (code == HEADER)
            for (int k = 0; k < 3; k++) b[i + 4 * k + 1] |= 1u << 21;                /* PRIM: ABE */
        for (uint32_t k = i; (code >> 24) == 0x50 && k < i + data_words(code); k += 4) {
            if (b[k + 2] == 0x42) { b[k] = 0x64; b[k + 1] = (uint32_t)glass; }       /* ALPHA_1: (ours - there) * glass + there */
            if (b[k + 2] == 0x47) b[k] = 0x51001;                                    /* TEST_1: never passes, then only the colour */
        }
        i += data_words(code);
    }
    emit(b, n);
}
static int s_loose;                                         /* (the strip now is one of what drifts about him: preview.c does not measure him by it) */
static void strips(int set, int glass, Emit emit) {
    static uint32_t b[4 + 4 + 12 * PER + 4] __attribute__((aligned(64)));
    uint32_t sent = 0;
    const float now = (float)(rt_now_us() % 628318531ull) * 1e-6f;
    for (int i = 0; i < s_suit[set].n; i++) {
        const Strip *s = &s_suit[set].at[i];
        const Place *w = &s_at.bone[s->bone < BONES ? s->bone : 0];
        const int joint = s->bone >= SKULL && s->bone < SEWN;
        const V3 size = joint ? demon_size(demon_of(s_at.chr), s_at.form, s->bone) : (V3){1, 1, 1};
        if (joint) w = s->bone == SKULL ? &s_at.skull : &s_at.joint[s->bone - JOINTED];
        if (!s->glass != !glass) continue;
        if (s->glass != glass) {
            glass = s->glass;
            material(glass, emit);
            sent = 0;
        }
        const uint32_t nv = (uint32_t)s->nv;
        b[0] = b[1] = b[2] = 0;
        b[3] = 0x6C00C000u | (1u + 3u * nv) << 16;
        b[4] = 1; b[5] = nv; b[6] = b[7] = 0;
        for (uint32_t v = 0; v < nv; v++) {
            const uint32_t i = v ^ (s->bone == PAD_R);      /* (his right shoulder's space is the left one's in a mirror) */
            V3 at = s->p[i], face = s->n[i];
            if (joint && s->wave == DRIFT) face = drift(s->uv, face, now, 1);
            else if (joint && s->wave >= SPIN && s->wave < STREAM) face = spin(s->wave, face, now, 1);
            if (s->wave >= STREAM) at = stream_move(s->wave, at, s->uv[i][1], now);
            if (joint) { if (s->wave == DRIFT) at = drift(s->uv, at, now, 0); else if (s->wave && s->wave < STREAM) at = demon_move(s->wave, at, now); at = (V3){at.x * size.x, at.y * size.y, at.z * size.z}; }
            else if (s->wave && s->wave < STREAM) {                                  /* (a flame streams: the further along, the more) */
                const float l = s->uv[i][1], k = l * (.25f + .75f * l), g = (float)s->wave * 2.1f;
                at.x += k * (.85f * sinf(9 * l - now * 8 + g) + .22f * sinf(21 * l - now * 17 + g));
                at.y += k * (.95f * sinf(8 * l - now * 7 + g * 1.7f) + .32f * sinf(19 * l - now * 15));
            }
            V3 p, q;
            if (s->bone >= SEWN) sewn(s_at.joint, s_at.chr, set >= SUIT_DEMONS ? s_at.form < 0 ? 0 : s_at.form : -1, SEWN_AT(s->bone - SEWN)->b[i], SEWN_AT(s->bone - SEWN)->w[i], at, face, &p, &q);
            else p = add(w->o, turn(w, at)), q = turn(w, face);
            float f[12] = {p.x, p.y, p.z, 1, q.x, q.y, q.z, 1, 0, 0, 1, 0};
            colour_at(&f[8], s->color, s->uv[i][0], s->uv[i][1]);
            memcpy(&b[8 + 12 * v], f, 48);
        }
        const uint32_t n = 8 + 12 * nv;
        b[n] = sent++ ? 0x17000000u : 0x14000008u;   /* (the program goes over to strips: a mesh's last batches are lists) */
        b[n + 1] = b[n + 2] = b[n + 3] = 0;
        s_loose = s->wave == DRIFT;
        emit(b, n + 4);
        s_loose = 0;
    }
}
static int suit_now(void) {
    if (fiend()) {
        const int look = pack_look(look_now()), n = pack_forms(look % DEMONS, look / DEMONS);
        return SUIT_DEMONS + 6 * look + (s_at.form < n ? s_at.form : n - 1);
    }
    if (casual()) return grown_suit(worn(s_side), s_at.form, worn(s_side) == SKIN_DRIVER ? SUIT_DRIVER : worn(s_side) == SKIN_RANGER && s_at.form ? SUIT_RANGER_SUPER : worn(s_side) >= SKIN_RANGER ? SUIT_RANGER + worn(s_side) - SKIN_RANGER : SUIT_POSTBOY);
    const int d = worn(s_side) == SKIN_DEMON ? SUIT_SUN - SUIT_STATION : 0;
    return s_at.form == 4 ? SUIT_STATION + d : s_at.form == 5 ? SUIT_TITAN + d : SUIT_SPACE;
}
static int closed(void) { const int k = suit_now(); return k != SUIT_SUN && k != SUIT_BEAST; }       /* the helmet: no hair out of it */
static int has_plates(int who) { return (who >= 19 && who <= 22) || who == 34; }      /* an armour with plates: Raditz, Nappa, Ginyu, Recoome, Bardock */
#include "tuck.h"
#include "blows.h"
static void mesh_end(Emit emit) {
    if (s_mesh == MATERIAL && pieces()) {
        s_p->cloth = s_set;
        suits();
        if (fiend() && !legend()) pack_suits(pack_look(look_now()) / DEMONS, pack_look(look_now()) % DEMONS);
        int set = suit_now();
        if (streams_of(skin_worn(s_side)) >= 0) set = supreme_suit(streams_of(skin_worn(s_side)), demon_of(s_at.chr), s_at.form, set);
        look_at(sk_wear(skin_worn(s_side), s_at.chr, s_at.form) | SK_PALETTE, emit);
        material(0, emit);
        strips(set, 0, emit);
        /* (the glass in the first pass alone: the next ones add shade, outline and shadow) */
        const int first = prim(&s_p->cloth) == 0x300DC018u;
        static Blow blow;
        const int blows = streams_of(skin_worn(s_side)) >= 0 && blow_of(&blow);
        if (first && blows) blow_drawn(streams_of(skin_worn(s_side)), &blow, 0, emit);      /* (light: with no black line about it) */
        if (first) strips(set, 1, emit);
        if (first && blows) material(0x34, emit), blow_drawn(streams_of(skin_worn(s_side)), &blow, 1, emit);
        look_at(sk_wear(skin_worn(s_side), s_at.chr, s_at.form), emit);
    }
    s_mesh = OUT;
}
static void gather(uint32_t *d, uint32_t n, uint32_t per) {   /* (his hair inside the helmet: pressed by the glass, and all of it there) */
    const Place *h = &s_at.bone[HEAD];
    const V3 c = {0, .95f, -.45f};
    for (uint32_t v = 0; v < n; v++) {
        V3 p;
        memcpy(&p, &d[4 + per * v], 12);
        const V3 e = sub(p, h->o);
        V3 q = sub((V3){dot(e, h->x), dot(e, h->y), dot(e, h->z)}, c);
        const float far = sqrtf(dot(q, q)), over = far - 1.12f;
        if (over > 0) q = mul(q, (1.12f + .40f * over / (over + .55f)) / far);
        p = add(h->o, turn(h, add(c, q)));
        memcpy(&d[4 + per * v], &p, 12);
    }
}
#ifdef IW_PC_DEBUG
/* IW_MESH_DUMP=file: when the file "file.go" is there, all the meshes of the fighters in one picture: their bones, materials, strips */
#include <stdio.h>
static void mesh_dump(const uint32_t *d, uint32_t n, uint32_t per) {
    extern unsigned gGsFrame;
    static const char *path = (const char *)1;
    static FILE *f;
    static unsigned frame, tried;
    static uint32_t set, posed[2];
    if (path == (const char *)1) path = getenv("IW_MESH_DUMP");
    if (!path) return;
    if (f && gGsFrame - frame > 6) { fclose(f); f = NULL; rt_log("mesh dump: done"); }
    if (!f) {
        if (gGsFrame == tried || gGsFrame == frame) return;
        tried = gGsFrame;
        char go[600];
        snprintf(go, sizeof go, "%s.go", path);
        FILE *g = fopen(go, "rb");
        if (!g) return;
        fclose(g);
        remove(go);
        f = fopen(path, "w");
        if (!f) return;
        frame = gGsFrame, set = 0, posed[0] = posed[1] = 0;
    }
    if (!posed[s_side] && s_matched) {
        posed[s_side] = 1;
        fprintf(f, "P %d %d %d %d %d\n", s_side, s_at.chr, s_at.costume, s_at.form, s_at.nn);
        for (int i = 0; i < s_at.nn; i++) {
            fprintf(f, "N %d %d", i, s_at.up[i]);
            for (int k = 0; k < 16; k++) fprintf(f, " %.9g", (double)s_at.node[i][k]);
            fprintf(f, "\n");
        }
    }
    uint32_t h = 0;
    for (uint32_t i = 0; i < s_set.n; i++) h = (h ^ s_set.w[i]) * 16777619u;
    if (s_mesh == OUT || h != set) {
        set = h;
        fprintf(f, "M %d %08x %d", s_side, prim(&s_set), s_matched);
        for (uint32_t i = 0; i < s_set.n;) {
            const uint32_t code = s_set.w[i++], k1 = i + data_words(code);
            if ((code >> 24) == 0x50) for (uint32_t k = i; k + 3 < k1; k += 4) if (s_set.w[k + 2] < 0x64 && !s_set.w[k + 3]) fprintf(f, " %x:%08x%08x", s_set.w[k + 2], s_set.w[k + 1], s_set.w[k]);
            i = k1;
        }
        fprintf(f, "\nC");
        for (int i = 0; i < 28; i++) for (int k = 0; k < 4; k++) fprintf(f, " %g", (double)s_con[i][k]);
        fprintf(f, "\n");
    }
    fprintf(f, "S %u %u %u %016llx\n", n, per, d[0], (unsigned long long)st_hash(d, n, per));
    for (uint32_t v = 0; v < n; v++) {
        const float *p = (const float *)&d[4 + per * v];
        for (uint32_t k = 0; k < per; k++) fprintf(f, " %.9g", (double)p[k]);
        fprintf(f, "\n");
    }
}
#endif
/* under the Christmas clothes: what he wore is not drawn (gathered at his hips), what is on his head goes into the hat. The
   strip's vertices go to b, after its code and header. 0: nothing of this */
#include "natal_mesh.h"
static int s_under;
/* what he has on his head, that his hair goes in: 0 nothing */
static int hat_now(int who, int form) {
    form = form < 0 ? 0 : form > 5 ? 5 : form;
    suits();
    if (s_side >= 0 ? legend() : 1) if (s_side >= 0) { supreme_suit(streams_of(skin_worn(s_side)), who, form, 0); return s_hats_l[who][form]; }
    pack_suits(PACK_NATAL, who);
    return s_hats[who][form < k_demon_forms[who] ? form : k_demon_forms[who] - 1];
}
static int natal_mesh(const uint32_t *d, uint32_t n, uint32_t per, uint32_t *b) {
    if (s_mesh == OUT) {
        const uint64_t hash = st_hash(d, n, per);
        s_mesh = OTHER, s_under = 0;
        for (uint32_t i = 0; per == 12 && i < sizeof k_fiend_cloth / sizeof *k_fiend_cloth; i++)
            if (s_at.chr == k_fiend_cloth[i].chr && n == k_fiend_cloth[i].n && hash == k_fiend_cloth[i].hash) s_mesh = MATERIAL;
        /* (the shell of a grown Cell shines as metal, and so would the cloth: his skin lends its material) */
        if (s_at.chr == 28 && n == 24 && hash == 0xe6cc7b4a75612715ull) s_mesh = OTHER;
        if (s_at.chr == 28 && n == 20 && hash == 0x4291186c468aea87ull) s_mesh = MATERIAL;
        for (int i = k_under_first[s_at.chr], to = k_under_first[s_at.chr + 1]; i < to; i++)
            if (k_natal_under[i].n == n && k_natal_under[i].hash == hash) s_under = k_natal_under[i].kind;
    }
    const int hat = hat_now(demon_of(s_at.chr), s_at.form);
    if (!s_under || (s_under == 2 && !hat)) return s_under = s_under == 2 ? 3 : s_under, 1;
    if (s_under == 3) { if (!hat) return 1; s_under = 2; }
    b[0] = b[1] = b[2] = 0;
    memcpy(&b[4], d, (4 + per * n) * 4);
    const Place *h = &s_at.skull;
    const V3 size = demon_size(demon_of(s_at.chr), s_at.form, SKULL);
    int hand = -1;                                           /* (the young Cell's hand is of one mesh with his arm: it stays, from the cuff on) */
    for (uint32_t v = 0; s_under == 1 && s_at.chr == 28 && s_at.form < 2 && hand < 0 && v < n; v++)
        for (int s = 0; s < 2; s++) {
            V3 p;
            memcpy(&p, &d[4 + per * v], 12);
            const Place *w = &s_at.joint[J_WRIST + s * SIDE];
            const V3 e = sub(p, w->o);
            if (dot(e, w->x) * (s ? 1.f : -1.f) > 0 && dot(e, e) < 9 * size.x * size.x) hand = s;
        }
    for (uint32_t v = 0; v < n; v++) {
        V3 p;
        if (hand >= 0) {
            memcpy(&p, &d[4 + per * v], 12);
            const Place *w = &s_at.joint[J_WRIST + hand * SIDE];
            const V3 e = sub(p, w->o);
            if (dot(e, w->x) * (hand ? 1.f : -1.f) < -.6f * size.x || dot(e, e) > 9 * size.x * size.x) p = w->o;
        } else if (s_under == 1) p = s_at.joint[J_HIPS].o;
        else {
            memcpy(&p, &d[4 + per * v], 12);
            const V3 e = sub(p, h->o);
            p = in_hat(hat, (V3){dot(e, h->x) / size.x, dot(e, h->y) / size.y, dot(e, h->z) / size.z});
            p = add(h->o, turn(h, (V3){p.x * size.x, p.y * size.y, p.z * size.z}));
        }
        memcpy(&b[8 + per * v], &p, 12);
    }
    return 1;
}
static int natal_part(const uint32_t *c, uint32_t words, uint32_t n, uint32_t per, Emit emit);
/* the black under some hair (Goku's, Goten's), places alone: none of it under a hat. 1: it was sent on here */
static int natal_black(const uint32_t *c, uint32_t words, Emit emit) {
    static uint32_t b[1060] __attribute__((aligned(64)));
    const uint32_t n = c[2] & 0xFFFF;
    if (s_side < 0) return natal_part(c, words, n, 4, emit);
    if (s_side < 0 || words + 3 > sizeof b / 4 || !clad() || demon_of(s_at.chr) < 0) return 0;
    if (!hat_now(demon_of(s_at.chr), s_at.form)) return 0;
    b[0] = b[1] = b[2] = 0;
    memcpy(&b[3], c, words * 4);
    for (uint32_t v = 0; v < n; v++) memcpy(&b[8 + 4 * v], &s_at.skull.o, 12);
    emit(b, words + 3);
    return 1;
}
/* a part of his that is under his Christmas clothes, or in their way: his armour's plates, his own cape */
static int natal_part(const uint32_t *c, uint32_t words, uint32_t n, uint32_t per, Emit emit) {
    static uint32_t b[1060] __attribute__((aligned(64)));
    static int gone;
    int sup;
    const uint32_t his = sk_plain(s_part & 0xFFFF, &sup);
    const int look = s_part && (his & 7) < RICH_FORM ? (int)SK_WHO(his) - SK_DEMONS : -1;
    /* (an epic's too, of who wears an armour with plates: they would go through its shoulders and its belt) */
    const int epic = look >= 0 && !sup && look / DEMONS != PACK_NATAL;
    if (look < 0 || (epic && !has_plates(look % DEMONS)) || words + 3 > sizeof b / 4) return 0;
    if (s_mesh == OUT) {
        const uint64_t hash = st_hash(c + 1, n, per);
        s_mesh = OTHER, gone = 0;
        for (uint32_t i = 0; i < sizeof k_natal_part / sizeof *k_natal_part; i++) if (k_natal_part[i].n == n && k_natal_part[i].hash == hash) gone = 1 + (int)i;
#ifdef IW_PC_DEBUG
        static uint64_t said[512];
        static int nsaid;
        int k = 0;
        while (k < nsaid && said[k] != hash) k++;
        if (k == nsaid && nsaid < 512) {
            V3 lo = {1e9f, 1e9f, 1e9f}, hi = {-1e9f, -1e9f, -1e9f};
            for (uint32_t v = 0; v < n; v++) { V3 p; memcpy(&p, &c[5 + per * v], 12); lo = (V3){fminf(lo.x, p.x), fminf(lo.y, p.y), fminf(lo.z, p.z)}, hi = (V3){fmaxf(hi.x, p.x), fmaxf(hi.y, p.y), fmaxf(hi.z, p.z)}; }
            said[nsaid++] = hash;
            rt_log("PART %d %u/%u 0x%016llxull %d | %.1f %.1f %.1f | %.1f %.1f %.1f", look % DEMONS, n, per, (unsigned long long)hash, gone, lo.x, lo.y, lo.z, hi.x, hi.y, hi.z);
        }
#endif
    }
    if (!gone || (epic && k_natal_part[gone - 1].y > 0) || (sup && k_natal_part[gone - 1].y > 0 && !s_hats_l[look % DEMONS][his & 7])) return 0;
    b[0] = b[1] = b[2] = 0;
    memcpy(&b[3], c, words * 4);
    const float up = k_natal_part[gone - 1].y, out = k_natal_part[gone - 1].z;
    const int who = look % DEMONS, hat = up != 98 ? 0 : sup ? s_hats_l[who][his & 7] : hat_now(who, (int)(his & 7));
    if (up == 98 && !hat) return 0;
    const V3 size = up == 98 ? demon_size(who, (int)(his & 7), SKULL) : (V3){1, 1, 1};
    for (uint32_t v = up > 0 ? 0 : 1; v < n; v++) {
        V3 p;
        memcpy(&p, &b[8 + (up > 0 ? per * v : 0)], 12);
        if (up == 99) p = round_in_hat(p);
        else if (up == 98) p = in_hat(hat, (V3){p.x / size.x, p.y / size.y, p.z / size.z}), p = (V3){p.x * size.x, p.y * size.y, p.z * size.z};
        else if (up > 0 && p.y > up) p.y = up + .12f * (p.y - up), p.z = fminf(p.z, out);
        memcpy(&b[8 + per * v], &p, 12);
    }
    emit(b, words + 3);
    return 1;
}
/* a strip whole: c its code, then its data. 1: it was sent on (or kept) here */
static int strip(const uint32_t *c, uint32_t words, Emit emit) {
    static uint32_t b[1060] __attribute__((aligned(64)));
    const uint32_t *d = c + 1;
    const uint32_t n = d[1] & 0xFFFF, per = (words - 5) / n;
#ifdef IW_PC_DEBUG
    if (s_side < 0 && per == 12 && s_mesh == OUT && getenv("IW_GAPS")) {      /* (his cloth, and nobody knows whose) */
        const uint64_t hash = st_hash(d, n, 12);
        const V3 at = {s_con[3][0], s_con[3][1], s_con[3][2]};
        const uint32_t last = __atomic_load_n(&s_posed, __ATOMIC_ACQUIRE);
        for (uint32_t i = 0; i < sizeof k_fiend_cloth / sizeof *k_fiend_cloth; i++)
            for (int side = 0; side < 2 && n == k_fiend_cloth[i].n && hash == k_fiend_cloth[i].hash; side++) {
                float best = 1e9f; uint32_t which = 0;
                for (uint32_t k = last; k-- && last - k <= POSES - 4;) { const Pose *p = &s_pose[k % POSES]; const V3 e = sub(p->root, at); if (p->side == side && p->chr == k_fiend_cloth[i].chr && dot(e, e) < best) best = dot(e, e), which = last - k; }
                if (best < 1e8f) rt_log("LOST side %d fighter %d: %.4f away, %u poses ago, w %g", side, k_fiend_cloth[i].chr, (double)sqrtf(best), which, (double)s_con[3][3]);
            }
    }
#endif
    if (s_side < 0) return natal_part(c, words, n, per, emit);
    if (per == 12 && !s_matched) match(d, n);
#ifdef IW_PC_DEBUG
    mesh_dump(d, n, per);
#endif
    if (words + 3 <= sizeof b / 4 && casual()) {       /* (his own clothes gathered out of sight, the new ones after the cloth they are made of) */
        static int kept;                                     /* a MATERIAL that is drawn as well: the fourth's trousers */
        if (s_mesh == OUT) {
            const uint64_t hash = per == 12 ? st_hash(d, n, 12) : 0;
            s_mesh = OTHER;
            const int own = s_at.chr != CHR_GOKU && s_at.chr != CHR_PICCOLO;
            for (uint32_t i = 0; own && i < sizeof k_wear / sizeof *k_wear; i++)
                if (s_at.chr == k_wear[i].chr && n == k_wear[i].n && hash == k_wear[i].hash) s_mesh = k_wear[i].kind;
            for (uint32_t i = 0; !own && i < sizeof k_mesh / sizeof *k_mesh; i++)
                if (k_mesh[i].kind == MATERIAL && n == k_mesh[i].n && hash == k_mesh[i].hash) s_mesh = MATERIAL;
            if (s_mesh == MATERIAL && n == 20 && s_at.chr == CHR_GOKU) s_mesh = GONE;      /* (his third's shirt is made as Piccolo's) */
            for (uint32_t i = 0; !own && i < sizeof k_under / sizeof *k_under; i++)
                if (n == k_under[i].n && hash == k_under[i].hash) s_mesh = k_under[i].kind;
            if (worn(s_side) == SKIN_COAT_GOKU && s_mesh == GONE && (n == 41 || n == 49 || n == 14 || n == 36)) s_mesh = OTHER;      /* (a jacket over his own trousers) */
            kept = s_mesh == MATERIAL && n == 35 && worn(s_side) == SKIN_COAT_GOKU;
        }
        if (s_mesh < MATERIAL || per != 12) return 0;
        const float *v = (const float *)&d[4];
        const V3 one = {v[0], v[1], v[2]}, r = sub(one, s_at.bone[WRIST_R].o), l = sub(one, s_at.bone[WRIST_L].o), h = sub(one, s_at.joint[J_SPINE].o);
        const int wrist = s_mesh == BELT && (dot(r, r) < dot(h, h) || dot(l, l) < dot(h, h));
        b[0] = b[1] = b[2] = 0;
        memcpy(&b[3], c, words * 4);
        for (uint32_t k = 0; (s_mesh == SLEEVED || wrist) && k < n; k++) {
            const V3 p = {v[12 * k], v[12 * k + 1], v[12 * k + 2]};
            const Place *q[2] = {&s_at.joint[J_ELBOW], &s_at.joint[J_ELBOW + SIDE]};
            const V3 d0 = sub(p, q[0]->o), d1 = sub(p, q[1]->o);
            const int left = dot(d1, d1) < dot(d0, d0);
            const float way = left ? 1.f : -1.f;
            const V3 e = left ? d1 : d0;
            const Place *up = &s_at.joint[J_ARM + left * SIDE];
            float out = dot(e, q[left]->x) * way, thin = 0;
            V3 d = e, x = q[left]->x;
            if (out > 0 || wrist) {                          /* a forearm: down to the wrist, no wider than his hand (it was in a band) */
                if (s_at.form != 5) thin = .05f * smooth(0, .5f, out) + .23f * smooth(.4f, 1.95f, out);
            } else {
                d = sub(p, up->o), x = up->x, out = dot(d, x) * way;
                thin = .20f * (1 - smooth(1.05f, 1.65f, out));
            }
            const V3 to = sub(p, mul(sub(d, mul(x, dot(d, x))), thin));
            memcpy(&b[3 + 5 + 12 * k], &to, 12);
        }
        for (uint32_t k = 0; s_mesh == BREAST && k < n; k++) {
            const Place *at = &s_at.joint[J_CHEST];
            const V3 p = {v[12 * k], v[12 * k + 1], v[12 * k + 2]}, d = sub(p, at->o);
            const V3 q = sub(p, mul(at->z, dot(d, at->z) * .24f * (1 - smooth(1.75f, 2.35f, dot(d, at->y)))));
            memcpy(&b[3 + 5 + 12 * k], &q, 12);
        }
        for (uint32_t k = 0; s_mesh < SLEEVED && !wrist && !kept && k < n; k++) memcpy(&b[3 + 5 + 12 * k], &s_at.joint[J_HIPS].o, 12);
        emit(b, words + 3);
        return 1;
    }
    if (clad() && words + 3 <= sizeof b / 4 && natal_mesh(d, n, per, b)) {
        if (s_under == 1 || s_under == 2) {
            memcpy(&b[3], c, 5 * 4);
            emit(b, words + 3);
            return 1;
        }
        return 0;
    }
    if (fiend()) {                                           /* (his own clothes stay, painted: the pieces go after one cloth of each model) */
        const int fresh = s_mesh == OUT;
        static int gone;                                     /* (but under the basalt's rags: his trousers, his belt, its buckle) */
        if (s_mesh == OUT) {
            s_mesh = OTHER;
            const uint64_t hash = per == 12 ? st_hash(d, n, 12) : 0;
            for (uint32_t i = 0; i < sizeof k_fiend_cloth / sizeof *k_fiend_cloth; i++)
                if (s_at.chr == k_fiend_cloth[i].chr && n == k_fiend_cloth[i].n && hash == k_fiend_cloth[i].hash) s_mesh = MATERIAL;
            gone = worn(s_side) == SKIN_BASALT && ((n == 26 && (hash == 0xfd92d972770a6928ull || hash == 0xb5d38e60297488cdull)) || (n == 11 && hash == 0xadff9cf494aa30e3ull));
        }
        if (fresh && per == 12 && has_plates(s_at.chr)) for (uint32_t i = 0; i < sizeof k_natal_part / sizeof *k_natal_part; i++) if (k_natal_part[i].n == n && k_natal_part[i].hash == st_hash(d, n, 12) && k_natal_part[i].y == 0) gone = 1;
        if (gone && per == 12 && words + 3 <= sizeof b / 4) {
            b[0] = b[1] = b[2] = 0;
            memcpy(&b[3], c, words * 4);
            for (uint32_t v = 0; v < n; v++) memcpy(&b[3 + 5 + 12 * v], &s_at.joint[J_HIPS].o, 12);
            emit(b, words + 3);
            return 1;
        }
        static int body;                                     /* (cloth or skin, and not hair) */
        if (fresh) {
            body = 0;
            const uint64_t hash = per == 12 ? st_hash(d, n, 12) : 0;
            for (int i = k_under_first[s_at.chr], to = k_under_first[s_at.chr + 1]; per == 12 && i < to; i++) if (k_natal_under[i].n == n && k_natal_under[i].hash == hash) body = k_natal_under[i].kind == 1;
        }
        if (words + 3 > sizeof b / 4) return 0;
        b[0] = b[1] = b[2] = 0;
        memcpy(&b[3], c, words * 4);
        if (!(tuck(&b[3 + 5], n, per, body) | headed(&b[3 + 5], n, per, st_hash(d, n, per), fresh))) return 0;
        emit(b, words + 3);
        return 1;
    }
    if (!astronaut()) return 0;
    if (s_mesh == OUT) {
        s_mesh = OTHER;
        if (per == 8) {
            if (n >= 30 && closed()) s_mesh = HAIR;   /* (its loose tufts, without normals; the smaller ones are his brows) */
        } else {
            const uint64_t hash = st_hash(d, n, 12);
            for (uint32_t i = 0; i < sizeof k_mesh / sizeof *k_mesh; i++)
                if (n == k_mesh[i].n && hash == k_mesh[i].hash) s_mesh = k_mesh[i].kind;
            if (s_mesh == HAIR && !closed()) s_mesh = OTHER;
        }
    }
    const int arm = s_mesh == ARMS && per == 12;
    if ((s_mesh != HAIR && !arm) || words + 3 > sizeof b / 4) return 0;
    b[0] = b[1] = b[2] = 0;
    memcpy(&b[3], c, words * 4);
    gather(&b[4], n, per);
    emit(b, words + 3);
    return 1;
}
static void record(const uint32_t *w, uint32_t n) {
    if (s_set.n + n > sizeof s_set.w / 4) return;
    memcpy(&s_set.w[s_set.n], w, n * 4);
    s_set.n += n;
}
/* (the draw thread) VIF words on their way: 0, nothing to do with them; 1, sent on through emit, changed or not */
int skin_vif(const uint32_t *w, uint32_t count, Emit emit) {
    static int on;
    if (!on) {
        extern int gs_vif_clean(void);
        if ((!wants(0) && !wants(1)) || !gs_vif_clean()) return 0;   /* (from a command on, not from the middle of one's data) */
        on = 1;
    } else if (!wants(0) && !wants(1) && !s_nheld && !s_look && !s_skip) {
        s_mesh = OUT;
        s_side = -1;
        return on = 0;
    }
    uint32_t i = 0, from = 0;      /* from: the first word not sent on yet */
#define SEND(to) do { if ((to) > from) emit(&w[from], (to) - from); from = (to); } while (0)
    if (s_nheld) {
        uint32_t n = s_want - s_nheld < count ? s_want - s_nheld : count;
        memcpy(&s_held[3 + s_nheld], w, n * 4);
        s_nheld += n;
        i = from = n;
        if (s_nheld < s_want) return 1;
        s_nheld = 0;
        n = s_held[3 + 2] & 0xFFFF;
        if (n && s_want == 5 + 4 * n && natal_black(&s_held[3], s_want, emit)) {}
        else if (!n || (s_want != 5 + 12 * n && s_want != 5 + 8 * n)) { mesh_end(emit); emit(s_held, s_want + 3); }
        else if (!strip(&s_held[3], s_want, emit)) emit(s_held, s_want + 3);
    }
    while (i < count) {
        if (s_skip) {
            uint32_t n = s_skip < count - i ? s_skip : count - i;
            if (s_rec) record(&w[i], n);
            i += n;
            s_skip -= n;
            continue;
        }
        const uint32_t at = i, code = w[i++], cmd = code >> 24 & 0x7F;
        if (!cmd) continue;
        if (cmd == 0x6C && (code & 0xBFFF) == 0x8000) {
            uint32_t words = 1 + data_words(code);
            if (count - at < words) {
                SEND(at);
                s_want = words;
                s_nheld = count - at;
                s_held[0] = s_held[1] = s_held[2] = 0;
                memcpy(&s_held[3], &w[at], s_nheld * 4);
                return 1;
            }
            const uint32_t nv = w[at + 2] & 0xFFFF;
            if (nv && (words == 5 + 12 * nv || words == 5 + 8 * nv)) {
                SEND(at);          /* (what came before goes first: a strip may send words of its own) */
                if (strip(&w[at], words, emit)) from = at + words;
            } else if (nv && words == 5 + 4 * nv && (s_side >= 0 ? clad() : s_part != 0)) {
                SEND(at);
                if (natal_black(&w[at], words, emit)) from = at + words;
            } else
                mesh_end(emit);
            i = at + words;
            continue;
        }
        if (cmd != 0x17 && code != 0x14000008u) {
            if (s_mesh > OTHER) {
                SEND(at);
                mesh_end(emit);
            }
            s_mesh = OUT;
        }
        s_skip = data_words(code);
        /* the material: from the constants on, the GIF data of three quadwords and of seven (the rest loads textures) */
        if (code == 0x6C1C0000u) { s_set.w[0] = 0x13000000u; s_set.w[1] = 0x01000404u; s_set.n = 2; s_fresh = 1; }
        else if (s_fresh && s_set.n >= 3 + 112) {
            s_fresh = 0;
            memcpy(s_con, &s_set.w[3], sizeof s_con);
            SEND(at);
            whose(emit);
        }
        if (s_side >= 0 && cmd == 0x50 && code == 0x50000003u) s_p = &s_passes[prim(&s_set) >> 24 & 1];
        s_rec = code == 0x6C1C0000u || code == HEADER || code == 0x14000000u || code == 0x01000404u || code == 0x50000003u || code == 0x50000007u;
        if (s_rec) record(&code, 1);
    }
    SEND(count);
    return 1;
}
int skin_vif_waits(void) { return s_nheld != 0; }   /* (words kept here: the VIF is not idle) */
