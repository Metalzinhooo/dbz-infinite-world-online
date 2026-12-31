/* The shop's chests: the shelf with one for each collection, what is inside one, and its opening: the strip of prizes that
   runs and stops on the one the server has drawn. What is drawn, what it costs and the odds are the server's alone; here it is
   only shown. (only ui.c includes it, before the shop) */
#include "chest_art.h"
uint8_t *ux_png_decode(const unsigned char *png, int n, int *w, int *h);     /* runtime/bars.c */
enum { CHESTS = 24, SHELF = 8, PRIZES = 180, GRID = 8, STRIP_ = 46, STOP = 40 };
typedef struct { uint8_t rarity, own; uint16_t num; uint8_t chr; char kind; } Prize;          /* chr: whose, of a pack's; 255: not one fighter's; kind S, A, M, Y a key, Z that much Zeni */
typedef struct { char id[12], cat[16], name[32], key[12]; int price, opened, epic, legend, n, have, fresh, keys, key_price, event, way, odds[4], every; uint32_t free_at; Prize p[PRIZES]; } Chest;      /* (key_price -1: not sold; event: how long its event still lasts; way: 1 the key is an event's, 2 it is the Discord's Dragon Balls'; odds: its own, if it has them; every: the seconds between two free ones, 0: it is not a free chest; free_at: when the next is) */
static Chest s_chest[CHESTS];
static int s_chests, s_odds[4], s_back_pc[4], s_sure_at[2];
static int s_a_day, s_opened;                           /* how many chests a day the server lets him open (0: any), and today's */
static int spent(void) { return s_a_day > 0 && s_opened >= s_a_day; }
static uint32_t s_chest_serial;
static int s_case = -1, s_kind, s_grid;                    /* the chest seen from near, the rarity shown there, its page */
static int s_look = -1;                                  /* one of its prizes, seen from near */
/* on: 1 asked for, 2 it opens and runs, 3 there it is */
static struct { int on, chest, pos, rarity, is_new, back, cell[STRIP_], seeded; uint32_t at; float off; } s_reel = {.seeded = -1};
static const char *const k_rarity[4] = {"Common", "Rare", "Epic", "Legendary"};
static const uint32_t k_rare_c[4] = {RGB(132, 160, 196), RGB(64, 124, 255), RGB(196, 76, 255), RGB(255, 190, 44)};
static const uint32_t k_rare_low[4] = {RGB(44, 56, 76), RGB(18, 40, 104), RGB(66, 16, 98), RGB(120, 66, 0)};
static const uint32_t k_theme_c[14] = {RGB(110, 92, 224), RGB(214, 44, 40), RGB(228, 168, 52), RGB(28, 206, 226), RGB(74, 170, 66), RGB(96, 176, 236), RGB(240, 128, 28), RGB(255, 204, 62), RGB(216, 80, 214), RGB(236, 52, 58), RGB(40, 184, 118), RGB(72, 176, 255), RGB(255, 142, 32), RGB(84, 164, 255)};

static int own_odds(const Chest *c) { return c->odds[0] + c->odds[1] + c->odds[2] + c->odds[3] > 0; }      /* (keys and Zeni: nothing in it is ever "his") */
static int theme_of(const Chest *c) {
    static const char *const id[14] = {"XSPACE", "XDEMON", "XDESERT", "XCYBER", "XDRUID", "XNATAL", "XCLASSIC", "XAURA", "XMAGIC", "XWIN", "XCOIN", "XFREE", "XDRAGON", "XOLIMPO"};
    for (int i = 0; i < 14; i++) if (!strcmp(c->id, id[i])) return i;
    return c->cat[0] == 'A' ? 7 : c->cat[0] == 'M' ? 8 : 6;
}
static const Img *chest_img(int theme, int open, int small) {
    static Img *m[28][2];
    static uint8_t tried[28];
    const int k = theme * 2 + open;
    if (!tried[k]++) {
        Img t;
        t.px = (uint32_t *)ux_png_decode(k_chest_png[k].png, k_chest_png[k].n, &t.w, &t.h);
        if (t.px) {
            if ((m[k][0] = malloc(sizeof t))) *m[k][0] = t;
            m[k][1] = art_scale(&t, 192, 180, 0);
        }
    }
    return m[k][small];
}
#include "chest_lid.h"
/* the same with its lid at any place: 0 shut, 1 open (a little more too: it swings) */
static const Img *lid_img(int theme, float at) {
    static uint32_t px[256 * 240];
    static Img m = {.w = 256, .h = 240, .px = px};
    const Img *shut = chest_img(theme, 0, 0), *open = chest_img(theme, 1, 0);
    if (at <= .004f || !shut || !open || shut->w != 256 || shut->h != 240 || open->w != 256 || open->h != 240) return at > .5f ? open : shut;
    if (fabsf(at - 1) < .004f) return open;
    lid_turn(shut->px, open->px, 256, 240, .3f, at * LID_OPEN, px);
    return &m;
}
/* a lid thrown open: past its place, and back; ms since it began */
static float lid_swing(int ms) {
    const float t = (float)ms / 430;
    if (t <= 0) return 0;
    if (t >= 1.6f) return 1;
    return 1 - expf(-t * 5.2f) * cosf(t * 6.4f);
}
static void add_prize(Chest *c, const char *what, int chr, int rarity, int own) {
    if (c->n >= PRIZES) return;
    c->p[c->n++] = (Prize){(uint8_t)(rarity & 3), (uint8_t)own, (uint16_t)atoi(what + (what[0] != 0)), (uint8_t)chr, what[0]};
    c->have += own;
}
static void read_chests(const SesBlock *b) {
    if (b->serial == s_chest_serial) return;
    s_chest_serial = b->serial;
    s_chests = 0;
    for (int i = 0; i < b->n; i++) {
        const char *l = b->line[i] + 2;
        if (b->line[i][0] == 'O') {
            for (int k = 0; k < 4; k++) s_odds[k] = ses_int(l, k), s_back_pc[k] = ses_int(l, 4 + k);
            s_sure_at[0] = ses_int(l, 8), s_sure_at[1] = ses_int(l, 9), s_a_day = ses_int(l, 10), s_opened = ses_int(l, 11);
        }
        if (b->line[i][0] == 'C' && s_chests < CHESTS) {
            Chest *c = &s_chest[s_chests++];
            memset(c, 0, sizeof *c);
            ses_field(l, 0, c->id, sizeof c->id), ses_field(l, 1, c->cat, sizeof c->cat), ses_field(l, 3, c->name, sizeof c->name);
            c->price = ses_int(l, 2), c->opened = ses_int(l, 4), c->epic = ses_int(l, 5), c->legend = ses_int(l, 6);
            ses_field(l, 7, c->key, sizeof c->key), c->keys = ses_int(l, 8), c->key_price = ses_int(l, 9), c->event = ses_int(l, 10), c->way = ses_int(l, 11);
            for (int k = 0; k < 4; k++) c->odds[k] = ses_int(l, 12 + k);
            c->free_at = now_ms() + (uint32_t)ses_int(l, 16) * 1000 + 300, c->every = ses_int(l, 17);
        }
        if (b->line[i][0] == 'N' && s_chests) { char id[12]; ses_field(l, 0, id, sizeof id); if (!strcmp(id, s_chest[s_chests - 1].id)) s_chest[s_chests - 1].fresh = 1; }      /* (it has just come: shown more) */
        if (b->line[i][0] == 'P' && s_chests) {
            char id[12], what[96], rare[48], hex[20];
            Chest *c = &s_chest[s_chests - 1];
            ses_field(l, 0, id, sizeof id), ses_field(l, 1, what, sizeof what), ses_field(l, 2, rare, sizeof rare), ses_field(l, 3, hex, sizeof hex);
            const unsigned long long own = strtoull(hex, NULL, 16);
            const int n = (int)strlen(rare);
            const char *q = strchr(what, ':'), *w = what;
            if (strcmp(id, c->id)) continue;
            for (int k = 0; k < n; k++) {
                if (strchr(what, '*')) add_prize(c, what, k, rare[k] - '0', (int)(own >> k & 1));
                else if (strchr(what, ':')) {                   /* (a pack of these fighters alone) */
                    add_prize(c, what, q ? atoi(q + 1) : 0, rare[k] - '0', (int)(own >> k & 1));
                    q = q ? strchr(q + 1, ',') : NULL;
                } else {
                    add_prize(c, w, 255, rare[k] - '0', (int)(own >> k & 1));
                    w = strchr(w, ',') ? strchr(w, ',') + 1 : "";
                }
            }
        }
    }
    if (s_case >= s_chests) s_case = -1;
}
/* the skin's or colour's own name, as the shop has it */
static const char *thing_name(char kind, int num) {
    static char name[32];
    const SesBlock *b = &s_got[SES_SHOP];
    char icon[8], want_[8];
    snprintf(want_, sizeof want_, "%c%d", kind, num);
    for (int i = 0; i < b->n; i++) {
        if (b->line[i][0] != 'I') continue;
        ses_field(b->line[i] + 2, 5, icon, sizeof icon);
        if (!strcmp(icon, want_)) { ses_field(b->line[i] + 2, 6, name, sizeof name); return T(name); }
    }
    return "";
}
static const char *thing_id(char kind, int num, char *id, int max) {
    const SesBlock *b = &s_got[SES_SHOP];
    char icon[8], want_[8];
    snprintf(want_, sizeof want_, "%c%d", kind, num);
    id[0] = 0;
    for (int i = 0; i < b->n; i++) {
        if (b->line[i][0] != 'I') continue;
        ses_field(b->line[i] + 2, 5, icon, sizeof icon);
        if (!strcmp(icon, want_)) ses_field(b->line[i] + 2, 0, id, max);
    }
    return id;
}
static int whose(const Prize *p) {
    if (p->kind != 'S') return -1;
    if (p->chr < DEMONS) return p->chr;
    for (int k = 0; k < DEMONS; k++) if (skin_fits(p->num, k)) return k;
    return 0;
}
/* a picture of w x h from another's, smoothly */
typedef struct { const uint32_t *px; int sw, sh, x0, y0, w, h, solid; } Shrunk;
static void shrunk_rows(int j0, int j1, const void *a_) {
    const Shrunk *z = a_;
    const uint32_t *px = z->px;
    const int sw = z->sw, sh = z->sh, w = z->w, h = z->h;
    for (int j = j0; j < j1; j++) {
        const int Y = z->y0 + j;
        if (Y < 0 || Y >= UI_H) continue;
        if (sw == w && sh == h) {                        /* (its own size: as it is) */
            for (int i = 0; i < w; i++) { const uint32_t o = px[j * sw + i], al = z->solid ? 255 : o >> 24; if (al) dot(z->x0 + i, Y, o | 0xFF000000u, al); }
            continue;
        }
        const float v = ((float)j + .5f) * (float)sh / (float)h - .5f;
        const int b = v < 0 ? 0 : (int)v, b1 = b + 1 < sh ? b + 1 : b, fy = (int)((v - (float)b) * 256), g = fy < 0 ? 0 : fy;
        const float step = (float)sw / (float)w;
        for (int i = 0; i < w; i++) {
            const int X = z->x0 + i;
            if (X < 0 || X >= UI_W) continue;
            const float u = ((float)i + .5f) * step - .5f;
            const int a = u < 0 ? 0 : (int)u, a1 = a + 1 < sw ? a + 1 : a, fx = (int)((u - (float)a) * 256), f = fx < 0 ? 0 : fx;
            const uint32_t p[4] = {px[b * sw + a], px[b * sw + a1], px[b1 * sw + a], px[b1 * sw + a1]};
            if (!z->solid && !((p[0] | p[1] | p[2] | p[3]) >> 24)) continue;
            const int k[4] = {(256 - f) * (256 - g), f * (256 - g), (256 - f) * g, f * g};
            uint32_t c[3] = {0}, al = 0;
            for (int q = 0; q < 4; q++) {
                const uint32_t o = z->solid ? 255 : p[q] >> 24, m = (uint32_t)k[q] * o / 256;
                for (int t = 0; t < 3; t++) c[t] += (p[q] >> 8 * t & 255) * m;
                al += m;
            }
            if (al < 256) continue;
            dot(X, Y, RGB(c[0] / al, c[1] / al, c[2] / al), al / 256 > 255 ? 255 : al / 256);
        }
    }
}
static void shrunk(const uint32_t *px, int sw, int sh, int x0, int y0, int w, int h, int solid) {
    const Shrunk z = {px, sw, sh, x0, y0, w, h, solid};
    if (w > 0 && h > 0) sl_share(shrunk_rows, &z, h, w * h);
}
static void glow_at(float cx, float cy, float rx, float ry, uint32_t c, int most);
static int spends(const Prize *p) { return p->kind == 'Y' || p->kind == 'Z'; }      /* a key, Zeni: as many as come */
static void heap(int zeni, int x, int y, int w, int h) {                             /* that much Zeni, in piles */
    static const int most[5] = {25, 40, 100, 200, 1000};
    static const signed char pile[6][5] = {{0, 0, 1}, {0, 0, 2}, {0, 2, 1}, {1, 3, 2}, {2, 4, 3}, {3, 6, 5, 4, 2}};
    int k = 0;
    while (k < 5 && zeni > most[k]) k++;
    const float r = fminf((float)w * .17f, (float)h * .20f) * (k < 2 ? 1.35f : k == 5 ? .88f : 1), x0 = (float)x + (float)w / 2, y0 = (float)y + (float)h * (k < 2 ? .62f : .78f);
    if (zeni >= 1000) glow_at(x0, (float)(y + h / 2), (float)w * .5f, (float)h * .5f, C_GOLD, 120);
    int n = 0;
    while (n < 5 && pile[k][n] >= 0 && (pile[k][n] || n < 3)) n++;
    static const float at[5] = {-1.55f, 0, 1.55f, -.80f, .80f};
    for (int pass = 0; pass < 2; pass++) for (int i = 0; i < 5; i++) {               /* (the ones behind first) */
        if ((i > 2) == pass || (i > 2 && k < 5)) continue;
        const int many = pile[k][i];
        for (int q = 0; q < many; q++) coin(x0 + at[i] * r * 1.25f + (k < 2 ? 1.95f * r : 0) * (i == 2 ? -1.f : 0) + (float)((q * 7 + i) % 3 - 1) * r * .07f, y0 - (i > 2 ? r * .55f : 0) - (float)q * r * .46f, r);
    }
}
static int free_left(const Chest *c) { const int ms = (int)(c->free_at - now_ms()); return c->every && ms > 0 ? (ms + 999) / 1000 : 0; }      /* seconds to the next free one */
static const char *clock_text(int s) { return s >= 3600 ? fmt("%d:%02d:%02d", s / 3600, s / 60 % 60, s % 60) : fmt("%d:%02d", s / 60, s % 60); }
static int locked(const Chest *c) { return c->every ? free_left(c) > 0 : key_theme(c->key) >= 0 && c->keys < 1; }      /* it asks for a key that is not there */
static void prize_picture(const Prize *p, int x, int y, int w, int h, uint32_t ground) {
    if (p->kind == 'Y') { key_picture(p->num, x, y, w, h, key_turn()); return; }
    if (p->kind == 'Z') { heap(p->num, x, y, w, h); return; }
    if (p->kind == 'S') {
        static uint32_t px[SHARP_MOST];
        if (preview_sharp(p->num, whose(p), w, h, px) > 0) { for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) { const uint32_t q = px[j * w + i]; if (q >> 24) dot(x + i, y + j, q, q >> 24); } }
        else for (int i = 0; i < 3; i++) disc((float)(x + w / 2 - 14 + 14 * i), (float)(y + h / 2), 3.5f, C_SOFT, C_SOFT, 0, 0);
        return;
    }
    char icon[8];
    snprintf(icon, sizeof icon, "%c%d", p->kind, p->num);
    s_exact = 1;
    item_picture(icon, x, y, w, h, 0);
    s_exact = 0;
    (void)ground;
}
static const char *prize_name(const Prize *p) { return p->kind == 'Z' ? fmt("%s Zeni", money(p->num)) : p->kind == 'Y' ? T(k_key_name[p->num % KEYS_]) : p->chr < DEMONS ? k_whose[p->chr] : thing_name(p->kind, p->num); }
/* a prize's card: its picture, the rarity's colour under it, its name */
static void prize_card(const Prize *p, int x, int y, int w, int h, int focus, int dark) {
    const uint32_t c = k_rare_c[p->rarity], low = k_rare_low[p->rarity];
    box(x, y, w, h, 9, RGB(34, 40, 60), low, 255, focus ? c : mix(C_INK, c, 90), 1.5f);
    const char *name = prize_name(p);
    prize_picture(p, x + 5, y + 4, w - 10, h - 46, mix(RGB(34, 40, 60), low, 110));
    box(x + 2, y + h - 40, w - 4, 4, 2, c, c, 255, 0, 0);       /* (at one height in all of them, whether the name takes a line or two) */
    const int big = w > 170 ? 15 : 12;
    if (text_w(name, big) > (float)(w - 14) && strchr(name, ' ')) wrap((float)(x + w / 2), (float)(y + h - 26), name, 11, dark ? C_SOFT : C_WHITE, w - 10, 13, MID);
    else text((float)(x + w / 2), (float)(y + h - 19), name, big, dark ? C_SOFT : C_WHITE, MID, w - 14);
    if (focus) lit(x, y, w, h, 9);
}
static void own_mark(int x, int y) {
    static const float tick[6][2] = {{-.62f, .02f}, {-.36f, -.24f}, {-.10f, .06f}, {.46f, -.52f}, {.72f, -.26f}, {-.10f, .60f}};
    disc((float)x, (float)y, 11, C_GREEN, RGB(24, 132, 58), C_INK, 1.5f);
    poly(tick, 6, (float)x, (float)y, 9, C_WHITE);
}
/* the inventory's, of a pack that is only partly his: the ones he has, one after another */
static int bits(uint64_t v) { int n = 0; for (; v; v &= v - 1) n++; return n; }
static int skin_many(int skin) { int n = 0; for (int k = 0; k < DEMONS; k++) n += skin_fits(skin, k); return n; }
static void part_picture(int skin, uint64_t who, int x, int y, int w, int h) {
    int k = (int)(now_ms() / 1600) % bits(who);
    for (int i = 0; i < DEMONS; i++) if (who >> i & 1 && !k--) { const Prize p = {0, 1, (uint8_t)skin, (uint8_t)i, 'S'}; prize_picture(&p, x + (w - PREVIEW_W) / 2, y + h - PREVIEW_H, PREVIEW_W, PREVIEW_H, 0); text((float)(x + w / 2), (float)(y + 8), k_whose[i], 12, C_SOFT, MID, w); }
}
static uint32_t s_dice = 1;
static uint32_t dice(uint32_t n) { s_dice ^= s_dice << 13, s_dice ^= s_dice >> 17, s_dice ^= s_dice << 5; return s_dice % n; }
/* one's chance, of those the server says (they are per mille): 7%, 0,1% */
static const int *odds_of(const Chest *c) { return own_odds(c) ? c->odds : s_odds; }
static const char *odds_text(const int *o, int k) {
    const int all = o[0] + o[1] + o[2] + o[3], n = all > 0 ? (o[k] * 1000 + all / 2) / all : 0;
    return n % 10 ? fmt("%d,%d%%", n / 10, n % 10) : fmt("%d%%", n / 10);
}
/* what will run by: of some few of its prizes, by the odds (their pictures are asked for while the chest is still looked at) */
static void seed_reel(int chest) {
    const Chest *c = &s_chest[chest];
    int few[18], n = 0;
    s_dice ^= now_ms() * 2654435761u | 1;
    if (!s_dice) s_dice = 1;
    if (!c->n) return;
    for (int tries = 0; n < 18 && tries < 400; tries++) {
        const int *o = odds_of(c), all = o[0] + o[1] + o[2] + o[3], d = (int)dice(all > 0 ? (uint32_t)all : 1);
        const int r = d < o[0] ? 0 : d < o[0] + o[1] ? 1 : d < all - o[3] ? 2 : 3, k = (int)dice((uint32_t)c->n);
        if (c->p[k].rarity == r) few[n++] = k;
    }
    for (int i = 0; i < STRIP_; i++) s_reel.cell[i] = n ? few[dice((uint32_t)n)] : 0;
    s_reel.seeded = chest;
    s_reel.off = ((float)dice(1000) / 1000 - .5f) * .7f;
}
enum { REEL_W = 158, REEL_H = 168 };
static void warm_reel(void) {
    static uint32_t px[SHARP_MOST];
    const Chest *c = &s_chest[s_reel.seeded];
    static int at;
    for (int i = 0; i < 3; i++) { at = (at + 1) % STRIP_; const Prize *p = &c->p[s_reel.cell[at]]; if (p->kind == 'S') preview_sharp(p->num, whose(p), REEL_W - 10, REEL_H - 46, px); }      /* (as large as the strip shows them: prize_card) */
}
static void chest_heard(const char *l) {                      /* id|the prize|rarity|new|Zeni back */
    if (s_reel.on != 1) { again(SES_SHOP), again(SES_CHESTS); return; }
    const Chest *c = &s_chest[s_reel.chest];
    s_reel.pos = ses_int(l, 1), s_reel.rarity = ses_int(l, 2) & 3, s_reel.is_new = ses_int(l, 3), s_reel.back = ses_int(l, 4);
    if (s_reel.pos < 0 || s_reel.pos >= c->n) { s_reel.on = 0, again(SES_SHOP), again(SES_CHESTS); return; }
    s_reel.cell[STOP] = s_reel.pos, s_opened++;
    s_reel.on = 2, s_reel.at = now_ms();
}
static int chest_busy(void) { return s_reel.on != 0; }
static void chest_failed(void) { if (s_reel.on == 1) s_reel.on = 0, s_aim = 1, again(SES_SHOP), again(SES_CHESTS); }
static int chest_back(void) {                                  /* 1: it was here that something closed */
    if (s_reel.on == 1 || s_reel.on == 2) return 1;            /* (it has been paid for: it is seen) */
    if (s_reel.on == 3) { s_reel.on = 0, s_aim = 1; return 1; }
    if (s_look >= 0) { s_look = -1, s_aim = 1; return 1; }
    if (s_case >= 0) { s_case = -1, s_aim = 1; return 1; }
    return 0;
}
static void open_chest(int k) {
    if (s_reel.seeded != k) seed_reel(k);
    s_reel.on = 1, s_reel.chest = k, s_reel.at = now_ms(), s_aim = 1;
    ses_ask("OPEN %s|%d", s_chest[k].id, s_chest[k].price);
}
typedef struct { float cx, cy, rx, ry; uint32_t c; int most, y; } Light;
static void glow_rows(int j0, int j1, const void *a_) {
    const Light *l = a_;
    for (int y = l->y + j0; y < l->y + j1; y++) {
        const float v = ((float)y - l->cy) / l->ry, left = 1 - v * v;
        if (left <= 0 || y < 0 || y >= UI_H) continue;
        const float half = sqrtf(left) * l->rx, k = 1 / l->rx;
        for (int x = (int)(l->cx - half), x1 = (int)(l->cx + half) + 1; x <= x1; x++) {
            const float u = ((float)x - l->cx) * k, g = left - u * u;
            if (g > 0) dot(x, y, l->c, (uint32_t)(g * g * (float)l->most));
        }
    }
}
static void glow_at(float cx, float cy, float rx, float ry, uint32_t c, int most) {
    const Light l = {cx, cy, rx, ry, c, most, (int)(cy - ry)};
    if (rx > 0 && ry > 0) sl_share(glow_rows, &l, (int)(cy + ry) + 1 - l.y, (int)(rx * ry * 3));
}
/* sparks out of what has just opened; ms since */
static void sparkles(float cx, float cy, uint32_t c, int ms) {
    for (int i = 0; i < 34; i++) {
        const float a = (float)(i * 73 % 34) / 34, b = (float)(i * 41 % 29) / 29, k = (float)(i * 17 % 23) / 23, t = (float)(ms - (int)(k * 260)) / 1000, life = .75f + .75f * b;
        if (t <= 0 || t >= life) continue;
        const float x = cx + (a - .5f) * (110 + 420 * t), y = cy - (250 + 230 * b) * t + 300 * t * t, r = (3.5f + 4 * k) * (1 - t / life);
        glow_at(x, y, r * 2.6f, r * 2.6f, c, 150), star(x, y, r, i % 3 ? C_WHITE : C_GOLD);
    }
}
/* the angle of (u, v), near enough for a light: atan2 to a two-hundredth of a turn's sixtieth */
static inline float angle(float v, float u) {
    const float a = fabsf(u), b = fabsf(v), hi = a > b ? a : b, q = hi > 0 ? (a > b ? b : a) / hi : 0, s = q * q;
    float r = ((-.0464964749f * s + .15931422f) * s - .327622764f) * s * q + q;
    if (b > a) r = 1.57079637f - r;
    if (u < 0) r = 3.14159274f - r;
    return v < 0 ? -r : r;
}
static void beam_rows(int j0, int j1, const void *a_) {
    const Light *l = a_;
    const float r = l->rx, t = l->ry;
    for (int y = l->y + j0; y < l->y + j1; y++) {
        const float v = (float)y - l->cy, left = r * r - v * v;
        if (left <= 0 || y < 0 || y >= UI_H) continue;
        const float half = sqrtf(left);
        for (int x = (int)(l->cx - half), x1 = (int)(l->cx + half) + 1; x <= x1; x++) {
            const float u = (float)x - l->cx, d = sqrtf(u * u + v * v) / r;
            if (d >= 1) continue;
            const float a = (angle(v, u) + t) * 14 / 6.28318f, f = fabsf(a - floorf(a) - .5f) * 2, k = clamp01((f - .42f) * 5) * (1 - d) + .55f * (1 - d) * (1 - d);
            if (k > 0) dot(x, y, l->c, (uint32_t)(clamp01(k) * (float)l->most));
        }
    }
}
static void beams(float cx, float cy, float r, uint32_t c, int most) {        /* light that turns behind it */
    const Light l = {cx, cy, r, (float)(now_ms() % 628318u) * .00035f, c, most, (int)(cy - r)};
    if (r > 0) sl_share(beam_rows, &l, (int)(cy + r) + 1 - l.y, (int)(r * r * 3));
}
/* one of them from near: him, large, going round, or the colour; and what it is */
static void prize_near(const Chest *c, const Prize *p, int x, int y) {
    static uint32_t px[FIGHTER_W * FIGHTER_H];
    const uint32_t col = k_rare_c[p->rarity & 3];
    box(x, y, 500, 430, 14, mix(RGB(20, 24, 40), k_rare_low[p->rarity], 120), RGB(12, 14, 24), 255, col, 2.5f);
    beams((float)(x + 250), (float)(y + 215), 206, col, p->rarity == 3 ? 150 : 84);
    if (p->kind == 'S') {
        const int ok = preview_fighter(whose(p), p->num, px);
        if (ok > 0) {
            glow_at((float)(x + 250), (float)(y + 382), 170, 24, RGB(0, 0, 0), 150);
            for (int j = 0; j < FIGHTER_H; j++) for (int i = 0; i < FIGHTER_W; i++) { const uint32_t q = px[j * FIGHTER_W + i]; if (q >> 24) dot(x + 40 + i, y + 40 + j, q, q >> 24); }
        } else text((float)(x + 250), (float)(y + 215), ok ? "?" : T("Loading..."), ok ? 80 : 16, C_SOFT, MID, 400);
    } else if (p->kind == 'Y') key_picture(p->num, x + 60, y + 10, 380, 410, key_turn());
    else if (p->kind == 'M') item_magic(p->num, x + 60, y + 60, 380, 310);
    else prize_picture(p, x + 60, y + 50, 380, 328, mix(RGB(20, 24, 40), k_rare_low[p->rarity], 150));
    (void)c;
}
static void prize_words(const Chest *c, const Prize *p, int x, int y) {
    const uint32_t col = k_rare_c[p->rarity];
    box(x, y, 210, 40, 8, col, mix(col, C_INK, 110), 255, 0, 0);
    text((float)(x + 105), (float)(y + 20), T(k_rarity[p->rarity]), 19, C_WHITE, MID, 190);
    text((float)x, (float)(y + 78), prize_name(p), 32, C_WHITE, LEFT, 470);
    text((float)x, (float)(y + 116), p->chr < DEMONS ? thing_name(p->kind, p->num) : p->kind == 'S' ? k_whose[whose(p)] : T(c->name), 18, C_SOFT, LEFT, 470);
}
static float eased(float t) { return 1 - powf(1 - t, 4.2f); }
/* it opens: the chest shakes, its lid goes up, the strip runs under the mark and stops */
static void reel(void) {
    enum { CW = REEL_W, CH_ = REEL_H, SY = 418, OPENS = 900, LIDS = 420, RUNS = 5600, WAITS = 650 };      /* LIDS: the lid is up before the strip runs */
    const Chest *c = &s_chest[s_reel.chest];
    const int theme = theme_of(c), ms = (int)(now_ms() - s_reel.at), lid = s_reel.on == 2 ? ms - OPENS : 0, run = lid - LIDS;
    static int heard, card;                                     /* the key turns, the lid, each card under the mark, the prize */
    if (s_reel.on == 1 && ms < heard) heard = 0;
    if (s_reel.on < 3) {
        if (key_theme(c->key) >= 0 && heard < 520 && ms >= 520 && lid <= 0) sfx_play(SFX_KEY), heard = 520;
        if (lid > 0 && heard < 10000) sfx_play(SFX_OPEN), heard = 10000, card = -1;
    } else if (heard != 20000) {
        const Prize *won = &c->p[s_reel.pos];
        heard = 20000, sfx_play(won->kind != 'Z' && !s_reel.is_new ? SFX_COIN : won->rarity > 1 ? SFX_RARE : SFX_PRIZE);
    }
    if (s_reel.on == 1 && ms > 9000) { s_reel.on = 0, s_aim = 1, note(1, T("That didn't work.")), again(SES_SHOP), again(SES_CHESTS); return; }
    if (s_reel.on == 3) {
        const Prize *p = &c->p[s_reel.pos];
        char id[16];
        const float in = clamp01((float)ms / 260);
        prize_near(c, p, X0 + 6, 116);
        if (ms < 1500) sparkles((float)(X0 + 256), 400, k_rare_c[p->rarity], ms);
        if (ms < 260 && p->rarity) { const uint32_t a = (uint32_t)(210 * (260 - ms) / 260); for (int y = 116; y < 606; y++) for (int i = X0 + 6; i < X0 + 520; i++) dot(i, y, mix(C_WHITE, k_rare_c[p->rarity], 90), a); }
        const int x = X0 + 548;
        prize_words(c, p, x, 138);
        if (p->kind == 'Z') coin((float)(x + 18), 311, 18), text((float)(x + 46), 311, fmt("+%s Zeni!", money(p->num)), 26, C_GOLD, LEFT, 420);
        else if (s_reel.is_new) {
            box(x, 288, (int)(230 * in) + 1, 46, 10, RGB(46, 176, 84), RGB(18, 104, 48), 255, C_GREEN, 2);
            if (in >= 1) text((float)(x + 115), 311, T("New in your inventory!"), 16, C_WHITE, MID, 214);
        } else {
            text((float)x, 300, T("You already had this one."), 17, C_SOFT, LEFT, 470);
            if (s_reel.back > 0) coin((float)(x + 18), 338, 17), text((float)(x + 44), 338, fmt(T("+%s Zeni back"), money(s_reel.back)), 22, C_GOLD, LEFT, 420);
            else text((float)x, 330, T("One more copy kept for you."), 18, C_GOLD, LEFT, 470);
        }
        const int coins = ses_int(s_got[SES_SHOP].head, 0);
        if (button(100, x, 396, 470, 56, spent() ? T("Come back tomorrow") : c->every && locked(c) ? fmt(T("Free in %s"), clock_text(free_left(c))) : fmt(T(locked(c) ? "You need another key" : c->price ? "Open another: %s Zeni" : "Open another"), money(c->price)), 1, coins >= c->price && c->have < c->n && !locked(c) && !spent())) { seed_reel(s_reel.chest), open_chest(s_reel.chest); return; }
        thing_id(p->kind, p->num, id, sizeof id);
        const int put = !spends(p) && p->kind != 'S';      /* (the clothes are put on with the fighter, in character select) */
        if (p->kind == 'S') text((float)x, 532, T("Put it on when choosing your fighter."), 15, C_GOLD, LEFT, 470);
        if (put && button(101, x, 462, 230, 48, T("Wear it"), 0, id[0] != 0)) ses_ask("WEAR %s|%s", p->kind == 'A' ? "AURAS" : "MAGICS", id), s_reel.on = 0, s_aim = 1, note(0, T("Done."));
        if (button(102, put ? x + 240 : x, 462, put ? 230 : 470, 48, T("Back"), 0, 1)) s_reel.on = 0, s_aim = 1;
        return;
    }
    hot(100, X0, 116, X1 - X0, 500, 0);                          /* (its cross: straight to the prize) */
    if (s_press == 100 && s_reel.on == 2 && lid > 700) s_reel.at = now_ms() - OPENS - LIDS - RUNS - WAITS;
    /* the chest */
    const int open = lid > 0;
    const float sh = open ? 0 : clamp01((float)ms / OPENS) * (s_reel.on == 2 ? 9.f : 3.f), sway = sinf((float)ms * .055f) * sh, hop = fabsf(sinf((float)ms * .021f)) * sh;
    /* it draws itself in, springs open, and settles */
    const float low = s_reel.on == 2 && !open ? clamp01((float)(ms - OPENS + 170) / 170) : 0, burst = open ? expf(-(float)lid * .0085f) : 0, spring = open ? expf(-(float)lid * .007f) * cosf((float)lid * .021f) : 0;
    const int cw = (int)(256 * (1 + .05f * low - .05f * spring)), ch = (int)(240 * (1 - .08f * low + .08f * spring)), leap = open ? (int)(22 * sinf(clamp01((float)lid / 300) * 3.14159f)) : 0;
    const Img *m = lid_img(theme, lid_swing(lid));
    glow_at(640, 262, 330, 150, k_theme_c[theme], open ? 170 : 90);
    if (open) beams(640, 214, 150 + 46 * burst, RGB(255, 240, 190), (int)(90 + 160 * burst));
    if (m) shrunk(m->px, m->w, m->h, 640 - cw / 2 + (int)sway, 372 - ch - (int)hop - leap, cw, ch, 0);
    if (open) sparkles(640, 246, k_theme_c[theme], lid);
    if (!open && key_theme(c->key) >= 0) {                      /* (its key comes to it, and turns) */
        const float in = clamp01((float)ms / 520), u = 1 - (1 - in) * (1 - in);
        glow_at(640 + 300 * (1 - u), 250, 80, 80, k_theme_c[theme], 130);
        key_picture(key_theme(c->key), 540 + (int)(300 * (1 - u)), 150 + (int)(16 * u), 200, 200, in < 1 ? 0 : (float)(ms - 520) * .011f);
    }
    text(640, 380, T(c->name), 20, C_WHITE, MID, 700);
    /* the strip */
    const float t = run <= 0 ? 0 : run >= RUNS ? 1 : (float)run / RUNS, settle = clamp01((float)(run - RUNS) / 260);
    const float at = eased(t) * ((float)(STOP - 3) + s_reel.off) - s_reel.off * settle * settle * (3 - 2 * settle) + 3;     /* (in cells: the one under the mark) */
    if (run > 0 && (int)(at + .5f) != card) { static uint32_t last; card = (int)(at + .5f); if (now_ms() - last > 45) last = now_ms(), sfx_play(SFX_TICK); }
    box(X0, SY - 10, X1 - X0, CH_ + 20, 12, RGB(10, 14, 24), RGB(16, 22, 36), 255, RGB(62, 80, 110), 1.5f);
    static uint32_t beside[2][CH_ + 24][CW + 12];               /* (what is beside the strip: put back over the cards that stick out) */
    const int from[2] = {X0 - CW - 12, X1};
    for (int q = 0; q < 2; q++) for (int j = 0; j < CH_ + 24; j++) for (int i = 0; i < CW + 12; i++) if (from[q] + i >= 0 && from[q] + i < UI_W) beside[q][j][i] = U[(SY - 12 + j) * UI_W + from[q] + i];
    for (int i = 0; i < STRIP_; i++) {
        const int x = (int)floorf(640 + ((float)i - at) * (CW + 8) - CW / 2.f);
        if (x < X0 - CW || x > X1) continue;
        prize_card(&c->p[s_reel.cell[i]], x, SY, CW, CH_, i == STOP && run > RUNS + 200, 0);
    }
    for (int q = 0; q < 2; q++) for (int j = 0; j < CH_ + 24; j++) for (int i = 0; i < CW + 12; i++) if (from[q] + i >= 0 && from[q] + i < UI_W) U[(SY - 12 + j) * UI_W + from[q] + i] = beside[q][j][i];
    for (int y = SY - 9; y < SY + CH_ + 9; y++) {                /* (its ends go into the dark) */
        for (int i = 0; i < 90; i++) dot(X0 + i, y, C_INK, (uint32_t)(210 * (90 - i) / 90)), dot(X1 - 1 - i, y, C_INK, (uint32_t)(210 * (90 - i) / 90));
    }
    static const float up[3][2] = {{-1, -1}, {1, -1}, {0, .7f}}, down[3][2] = {{-1, 1}, {1, 1}, {0, -.7f}};
    box(638, SY - 12, 4, CH_ + 24, 2, C_GOLD, C_GOLD, 230, 0, 0);
    poly(up, 3, 640, SY - 12, 12, C_GOLD), poly(down, 3, 640, SY + CH_ + 12, 12, C_GOLD);
    {                                                           /* (him from near, ready for when it stops) */
        static uint32_t px[FIGHTER_W * FIGHTER_H];
        const Prize *p = &c->p[s_reel.pos];
        if (run > RUNS - 1500 && p->kind == 'S') preview_fighter(whose(p), p->num, px);
    }
    if (run > RUNS + WAITS) s_reel.on = 3, s_reel.at = now_ms(), s_reel.seeded = -1, s_aim = 1, again(SES_SHOP), again(SES_CHESTS);
}
/* which page of how many, between its two arrows; how many on it goes (the way back is one short of all of them) */
static int turner(int x, int at, int pages) {
    int by = 0;
    if (button(40, x, 626, 46, 42, "<", 0, 1)) by = pages - 1;
    text((float)(x + 87), 647, fmt("%d / %d", at + 1, pages), 16, C_WHITE, MID, 74);
    if (button(41, x + 128, 626, 46, 42, ">", 0, 1)) by = 1;
    return by;
}
/* what is inside one, and its odds */
static int s_in_at;                                      /* the chest whose page is shown + 1: just opened, the focus goes to its button */
static void inside(void) {
    if (s_look >= 0) s_in_at = 0; else if (s_in_at != s_case + 1) s_in_at = s_case + 1, s_aim = 1;
    const Chest *c = &s_chest[s_case];
    const int theme = theme_of(c), coins = ses_int(s_got[SES_SHOP].head, 0), all = c->have >= c->n;
    if (s_reel.seeded != s_case) seed_reel(s_case);
    warm_reel();
    if (s_look >= 0 && s_look < c->n) {
        const Prize *p = &c->p[s_look];
        prize_near(c, p, X0 + 6, 116);
        prize_words(c, p, X0 + 548, 138);
        if (!spends(p)) text(X0 + 548, 300, T(p->own ? "It's yours!" : "You don't have it yet."), 18, p->own ? C_GREEN : C_SOFT, LEFT, 470);
        if (button(100, X0 + 548, 462, 230, 48, T("Back"), 0, 1)) s_look = -1, s_aim = 1;
        return;
    }
    /* on the left: the chest, its price */
    const Img *m = chest_img(theme, 0, 0);
    box(X0, TOP, 270, 490, 14, mix(RGB(26, 32, 52), k_theme_c[theme], 60), RGB(16, 20, 34), 255, k_theme_c[theme], 2);
    glow_at(X0 + 135, TOP + 130, 130, 110, k_theme_c[theme], 120);
    if (m) img(m, X0 + 135 - m->w / 2, TOP - 4 + (int)(3 * sinf((float)now_ms() * .0022f)), 255);
    text(X0 + 135, TOP + 250, T(c->name), 18, C_WHITE, MID, 250);
    if (own_odds(c)) wrap(X0 + 135, TOP + 278, c->way == 2 ? T("Only chest keys inside: one for sure!") : T("The other chests' keys come out of here, but rarely!"), 13, C_GOLD, 240, 17, MID);
    else if (s_a_day) text(X0 + 16, TOP + 272, fmt(T("%d of %d yours"), c->have, c->n), 13, all ? C_GREEN : C_SOFT, LEFT, 142), text(X0 + 254, TOP + 272, fmt(T("Today: %d/%d"), s_opened, s_a_day), 13, spent() ? C_RED : C_WHITE, RIGHT, 94);
    else text(X0 + 135, TOP + 272, fmt(T("%d of %d yours"), c->have, c->n), 14, all ? C_GREEN : C_SOFT, MID, 250);
    if (s_sure_at[1] && !own_odds(c)) {
        text(X0 + 16, TOP + 296, T("Epic or better in at most:"), 12, C_SOFT, LEFT, 196), text(X0 + 254, TOP + 296, fmt("%d", s_sure_at[0] - c->epic > 0 ? s_sure_at[0] - c->epic : 1), 15, k_rare_c[2], RIGHT, 40);
        text(X0 + 16, TOP + 316, T("Legendary in at most:"), 12, C_SOFT, LEFT, 196), text(X0 + 254, TOP + 316, fmt("%d", s_sure_at[1] - c->legend > 0 ? s_sure_at[1] - c->legend : 1), 15, k_rare_c[3], RIGHT, 40);
    }
    const int key = key_theme(c->key), shut = locked(c), can = !all && !shut && !spent() && coins >= c->price;
    static int could;                                    /* (a key bought: on to OPEN) */
    if (can != could) could = can, s_aim = 1;
    if (c->every) {                          /* (the free one: its clock) */
        const int left = free_left(c);
        box(X0 + 14, TOP + 332, 242, 62, 9, RGB(12, 16, 28), RGB(18, 24, 40), 230, left ? RGB(62, 80, 110) : C_GREEN, 1.5f);
        text(X0 + 135, TOP + 364, left ? clock_text(left) : T("Free"), 26, left ? C_WHITE : C_GREEN, MID, 220);
    } else if (key >= 0) {
        box(X0 + 14, TOP + 332, 242, 62, 9, RGB(12, 16, 28), RGB(18, 24, 40), 230, c->keys ? k_theme_c[theme] : RGB(62, 80, 110), 1.5f);
        key_picture(key, X0 + 18, TOP + 334, 58, 58, key_turn());
        text(X0 + 82, TOP + (c->price ? 352 : 364), T("Key"), 17, C_WHITE, LEFT, 110), text(X0 + 246, TOP + (c->price ? 352 : 364), fmt("x%d", c->keys), 18, c->keys ? C_GREEN : C_RED, RIGHT, 44);
        if (c->price) coin(X0 + 92, TOP + 376, 10), text(X0 + 108, TOP + 376, money(c->price), 16, coins >= c->price ? C_GOLD : C_RED, LEFT, 130);
    } else coin(X0 + 92, TOP + 370, 15), text(X0 + 116, TOP + 370, money(c->price), 22, coins >= c->price ? C_GOLD : C_RED, LEFT, 140);
    if (button(60, X0 + 14, TOP + 400, 242, 44, T(all ? "All yours!" : spent() ? "Come back tomorrow" : shut && c->every ? "Wait a little" : shut ? "You need the key" : coins >= c->price ? "OPEN" : "Not enough Zeni"), can, can)) { open_chest(s_case); return; }
    if (key >= 0 && c->key_price >= 0) {
        if (button(59, X0 + 14, TOP + 450, 242, 34, fmt(T("Buy a key: %s Zeni"), money(c->key_price)), shut && coins >= c->key_price, coins >= c->key_price && !all)) ses_ask("BUYKEY %s|%d", c->key, c->key_price);
    } else if (key >= 0) wrap(X0 + 135, TOP + 459, c->way == 2 ? T("Gather the 7 Dragon Balls on our Discord: this key is yours!") : !c->way ? T("Rare key: from the Free, Key and Dragon Ball chests.") : c->event > 0 ? fmt(T("Event key: play every day! %s left"), span(c->event)) : T("Only in events: it will be back!"), 12, C_GOLD, 240, 17, MID);
    if (c->every) text(X0 + 135, TOP + 468, fmt(T("Free every %s"), span(c->every)), 14, C_GOLD, MID, 240);
    /* the rarities, that choose what is shown */
    const int x0 = X0 + 290;
    while (!odds_of(c)[s_kind] && s_kind) s_kind--;             /* (a chest may not have all four) */
    for (int r = 0, k = 3; k >= 0; k--) {
        if (!odds_of(c)[k]) continue;
        const int x = x0 + r++ * 200, h = hot(61 + r, x, TOP, 190, 54, 0), on = s_kind == k;
        int n = 0, have = 0;
        for (int i = 0; i < c->n; i++) if (c->p[i].rarity == k) n++, have += c->p[i].own;
        box(x, TOP, 190, 54, 9, on ? k_rare_c[k] : RGB(34, 42, 62), on ? mix(k_rare_c[k], C_INK, 120) : RGB(20, 26, 40), 255, k_rare_c[k], on ? 2.5f : 1.5f);
        if (h & W_FOCUS) lit(x, TOP, 190, 54, 9);
        text((float)(x + 12), TOP + 19, T(k_rarity[k]), 16, C_WHITE, LEFT, 106), text((float)(x + 180), TOP + 19, odds_text(odds_of(c), k), 16, on ? C_WHITE : k_rare_c[k], RIGHT, 56);
        if (!own_odds(c)) text((float)(x + 12), TOP + 40, fmt("%d / %d", have, n), 12, on ? C_WHITE : C_SOFT, LEFT, 100);
        if (h & W_PRESS) s_kind = k, s_grid = 0;
    }
    int seen = 0, k = 0, near_ = -1;
    for (int i = 0; i < c->n; i++) seen += c->p[i].rarity == s_kind;
    const int pages = (seen + GRID - 1) / GRID;
    if (s_grid >= pages) s_grid = 0;
    if (seen <= 3) {                                            /* (few: large) */
        for (int i = 0; i < c->n; i++) {
            if (c->p[i].rarity != s_kind) continue;
            const int x = x0 + k * 264, r = hot(100 + k, x, TOP + 70, 254, 420, 0);
            const Prize *p = &c->p[i];
            k++;
            box(x, TOP + 70, 254, 420, 12, mix(RGB(34, 40, 60), k_rare_c[p->rarity], 50), k_rare_low[p->rarity], 255, k_rare_c[p->rarity], 2);
            beams((float)(x + 127), TOP + 228, 124, k_rare_c[p->rarity], 120);
            if (p->kind == 'S') prize_picture(p, x + 4, TOP + 78, 246, 296, 0);
            else prize_picture(p, x + 10, TOP + 110, 234, 236, mix(RGB(34, 40, 60), k_rare_low[p->rarity], 120));
            text((float)(x + 127), TOP + 400, prize_name(p), 20, C_WHITE, MID, 230);
            text((float)(x + 127), TOP + 430, p->chr < DEMONS ? thing_name(p->kind, p->num) : p->kind == 'S' ? k_whose[whose(p)] : "", 14, C_SOFT, MID, 230);
            text((float)(x + 127), TOP + 460, p->own ? T("Yours") : "", 15, C_GREEN, MID, 230);
            if (r & W_FOCUS) lit(x, TOP + 70, 254, 420, 12);
            if (r & W_PRESS) near_ = i;
        }
    } else for (int i = 0; i < c->n && k < (s_grid + 1) * GRID; i++) {
        if (c->p[i].rarity != s_kind || k++ < s_grid * GRID) continue;
        const int n = (k - 1) % GRID, x = x0 + n % 4 * 203, y = TOP + 70 + n / 4 * 214, r = hot(100 + n, x, y, 189, 202, 0);
        prize_card(&c->p[i], x, y, 189, 202, (r & W_FOCUS) != 0, !c->p[i].own && !spends(&c->p[i]));
        if (c->p[i].own) own_mark(x + 175, y + 14);
        if (r & W_PRESS) near_ = i;
    }
    if (near_ >= 0) s_look = near_, s_aim = 1;
    if (pages > 1) {
        s_grid = (s_grid + turner(X1 - 366, s_grid, pages)) % pages;
    }
}
static int s_shelf_at;                                   /* the place on the shelf the focus goes back to */
static float s_lid_dt;
static void flow_wake(uint32_t t, uint32_t ms);
static void chests(const SesBlock *b) {
    if (s_case < 0) s_in_at = 0;
    if (s_reel.on) { reel(); return; }
    if (!reachable(b)) return;
    if (s_case >= 0) { inside(); return; }
    s_look = -1;
    const int coins = ses_int(s_got[SES_SHOP].head, 0);
    /* four to a row, two rows to a page, with room between them */
    enum { W = 254, H = 232, DX = W + 24, DY = H + 24, mid = W / 2, w = W };
    static int page;
    static int last = -1;                                    /* (the one just left: its page is shown again) */
    if (last >= 0) page = last / SHELF, s_shelf_at = last % SHELF, last = -1;
    const int pages = s_chests > SHELF ? (s_chests + SHELF - 1) / SHELF : 1;
    if (page >= pages) page = 0;
    const int first = page * SHELF, shown = s_chests - first < SHELF ? s_chests - first : SHELF;
    for (int n = 0; n < shown; n++) {
        const int i = first + n;
        const Chest *c = &s_chest[i];
        const int x = X0 + n % 4 * DX, y = TOP - 4 + n / 4 * DY, r = hot(100 + n, x, y, w, H, 0), f = (r & W_FOCUS) != 0, theme = theme_of(c);
        const uint32_t col = k_theme_c[theme];
        static float lid[CHESTS];                               /* (the one looked at opens, the one left shuts) */
        static uint32_t lids;
        if (!n) { const uint32_t t = now_ms(); s_lid_dt = fminf((float)(t - lids) / 1000, .05f), lids = t; }
        lid[i] += ((f ? 1.f : 0.f) - lid[i]) * (1 - expf(-s_lid_dt * (f ? 13 : 17)));
        if (fabsf(lid[i] - (f ? 1.f : 0.f)) < .01f) lid[i] = f ? 1.f : 0.f; else flow_wake(now_ms(), 60);
        const Img *m = lid[i] > 0 && lid[i] < 1 ? lid_img(theme, lid[i]) : chest_img(theme, lid[i] > .5f, 1);
        box(x, y, w, H, 14, mix(RGB(30, 36, 58), col, f ? 110 : 56), RGB(14, 18, 30), 255, mix(C_INK, col, f ? 255 : 150), 2);
        glow_at((float)(x + mid), (float)(y + 96), (float)mid - 14, 82, col, f ? 190 : 90);
        if (c->fresh) beams((float)(x + mid), (float)(y + 96), 92, C_GOLD, 150);
        if (m) shrunk(m->px, m->w, m->h, x + mid - 96, y + 2 - (int)(lid[i] * (3 + 3 * sinf((float)now_ms() * .005f))), 192, 180, 0);
        text((float)(x + mid), (float)(y + 184), T(c->name), 17, C_WHITE, MID, w - 14);
        const int left = free_left(c), solo = !c->price || own_odds(c);      /* (one thing under its name: in the middle) */
        if (c->price) coin((float)(solo ? x + mid - 34 : x + 26), (float)(y + 210), 11), text((float)(solo ? x + mid - 17 : x + 43), (float)(y + 210), money(c->price), 16, coins >= c->price ? C_GOLD : C_RED, LEFT, 80);
        if (c->every) text((float)(x + mid), (float)(y + 210), left ? clock_text(left) : T("Free"), 17, left ? C_SOFT : C_GREEN, MID, w - 14);
        if (c->way == 2) text((float)(x + mid), (float)(y + 210), c->keys ? T("Open it!") : T("On our Discord"), 14, c->keys ? C_GREEN : C_SOFT, MID, w - 14);
        if (key_theme(c->key) >= 0) {                           /* (how many keys to it he has) */
            box(x + w - 64, y + 8, 56, 34, 9, RGB(12, 16, 28), RGB(18, 24, 40), 225, c->keys ? C_GREEN : RGB(62, 80, 110), 1.3f);
            key_picture(key_theme(c->key), x + w - 63, y + 9, 30, 32, .3f), text((float)(x + w - 23), (float)(y + 25), fmt("%d", c->keys), 15, c->keys ? C_WHITE : C_DIM, MID, 24);
            if (c->way == 1 && !c->fresh) box(x + 8, y + 10, 74, 24, 7, RGB(226, 48, 60), RGB(150, 16, 34), 255, C_WHITE, 1.2f), text((float)(x + 45), (float)(y + 22), T("Event"), 12, C_WHITE, MID, 68);
        }
        if (!own_odds(c) && solo && c->keys > 0 && c->have < c->n && key_theme(c->key) >= 0) text((float)(x + mid), (float)(y + 210), T("Open it!"), 16, C_GREEN, MID, w - 14);      /* (he has a key to it) */
        else if (!own_odds(c)) text((float)(solo ? x + mid : x + w - 16), (float)(y + 210), c->have >= c->n ? T("All yours!") : fmt("%d / %d", c->have, c->n), 13, c->have >= c->n ? C_GREEN : C_SOFT, solo ? MID : RIGHT, 84);
        if (c->fresh) {                                     /* (just come, or an event's: a frame of gold and a sign that beats) */
            box(x, y, w, H, 14, 0, 0, 0, C_GOLD, 3);
            const int up = (int)(1.5f + 1.5f * sinf((float)now_ms() * .005f));
            const int ev = c->way == 1, sw = ev ? 96 : 82;
            box(x + 10, y + 12 - up, sw, 30, 8, ev ? RGB(240, 60, 70) : RGB(255, 206, 64), ev ? RGB(164, 18, 38) : RGB(240, 120, 12), 255, C_WHITE, 1.6f), text((float)(x + 10 + sw / 2), (float)(y + 27 - up), T(ev ? "Event" : "New"), 16, C_WHITE, MID, sw - 8);
        }
        if (f) lit(x, y, w, H, 14);
        if (r & W_PRESS) last = s_case = i, s_kind = own_odds(c) ? 2 : 3, s_grid = 0, s_look = -1, s_aim = 1;
    }
    if (page == pages - 1 && shown < SHELF) {                 /* the last place, if it is free: the odds */
        const int x = X0 + 3 * DX, y = TOP - 4 + DY;
        box(x, y, W, H, 14, RGB(30, 36, 58), RGB(14, 18, 30), 255, RGB(62, 80, 110), 1.5f);
        text((float)(x + mid), (float)(y + 22), T("Chances"), 16, C_GOLD, MID, 220);
        for (int k = 0; k < 4; k++) {
            const int q = 3 - k, h = y + 52 + k * 26;
            box(x + 14, h - 9, 18, 18, 5, k_rare_c[q], mix(k_rare_c[q], C_INK, 110), 255, 0, 0);
            text((float)(x + 42), (float)h, T(k_rarity[q]), 14, C_WHITE, LEFT, 104), text((float)(x + W - 16), (float)h, odds_text(s_odds, q), 15, k_rare_c[q], RIGHT, 50);
        }
        wrap((float)(x + mid), (float)(y + (s_a_day ? 162 : 176)), T("One you already have becomes one more copy."), 13, C_SOFT, 224, 17, MID);
        if (s_a_day) text((float)(x + mid), (float)(y + 210), fmt(T("Today: %d/%d"), s_opened, s_a_day), 16, spent() ? C_RED : C_WHITE, MID, 220);
    }
    if (pages > 1) { const int by = turner(X1 - 366, page, pages); if (by) page = (page + by) % pages, s_shelf_at = 0, s_aim = 1; }
}
