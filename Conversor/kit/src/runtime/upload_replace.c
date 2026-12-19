/* Pictures of the game's changed as they are uploaded to GS memory (gs_core.c's transfer_finish): the game's
   messages are pictures, and its memory-card ones name the "memory card (PS2)" (the warning at start-up too, and the
   Options' Save / Load help lines), its slot, a controller to unplug and the console's reset, the controller one the
   "DUALSHOCK(R)2": tools/replace/messages.py found where those words are in each picture and wrote
   upload_replace_data.h (by the hash of the game's upload: rows, the columns to take out, how far to move the line
   after to centre it again). Done here to the game's own bytes: its own lettering, closed up; nothing of the game's
   is part of the port. IW_NO_REPLACE=1: the pictures as they were. */
#include <stdlib.h>
#include <string.h>
#include "rt.h"

/* a cut: rows y0..y1, columns x0..x1 out (the rest closed up, bg after), then the rows moved right by shift; shift
   REP_ERASE: those rows and columns cleared to bg; REP_COPY: they are copied to the next cut's y0, x0 (its shift
   REP_COPY_TO); x0 -1: the rows moved down shift rows (those they leave bg) */
typedef struct { int16_t y0, y1, x0, x1, shift; } RepCut;
#define REP_ERASE (-32768)
#define REP_COPY (-32767)
#define REP_COPY_TO (-32766)
typedef struct { uint64_t hash; uint32_t len; uint16_t w, h; uint8_t bg; uint64_t new_hash; uint8_t ncuts; const RepCut *cuts; } Rep;
#include "upload_replace_data.h"
/* pictures with rows painted over (tools/replace/paints.py: our own drawing, in the picture's palette indices) */
typedef struct { uint64_t hash; uint32_t len; uint64_t new_hash; uint16_t w, y0, rows; const uint8_t *pix; } Paint;
#include "upload_replace_paint.h"
/* pictures with a rectangle of ours and rows moved across, 8-bit or 4-bit (tools/replace/controls.py: "Controller" as
   "Controls" in the Options and on the Controller page), and more of the 4-bit cuts (the Options' help line) */
typedef struct {
    uint64_t hash; uint32_t len; uint16_t w, h, bits; uint64_t new_hash;
    uint16_t px0, py0, pw, ph; const uint8_t *pix;   /* (ours: pw x ph indices at px0, py0, an index a byte) */
    uint16_t sy0, sy1, shift; uint8_t fill;          /* (then rows sy0..sy1 moved right by shift, fill from the left) */
} Edit;
#include "upload_replace_ctl.h"

static inline int px_get(const uint8_t *b, uint32_t i) { return (b[i >> 1] >> ((i & 1) * 4)) & 15; }
static inline void px_set(uint8_t *b, uint32_t i, int v) {
    uint8_t *p = &b[i >> 1];
    *p = (i & 1) ? (uint8_t)((*p & 0x0F) | (v << 4)) : (uint8_t)((*p & 0xF0) | v);
}

static void edit_apply(const Edit *e, uint8_t *ebuf) {
    const uint32_t w = e->w;
    if (e->bits == 8) {
        for (uint32_t y = 0; y < e->ph; y++)
            memcpy(ebuf + (e->py0 + y) * w + e->px0, e->pix + y * e->pw, e->pw);
        for (uint32_t y = e->sy0; y < e->sy1 && e->shift; y++) {
            uint8_t *row = ebuf + y * w;
            memmove(row + e->shift, row, (size_t)(w - e->shift));
            memset(row, e->fill, e->shift);
        }
    } else {
        for (uint32_t y = 0; y < e->ph; y++)
            for (uint32_t x = 0; x < e->pw; x++)
                px_set(ebuf, (e->py0 + y) * w + e->px0 + x, e->pix[y * e->pw + x]);
        for (uint32_t y = e->sy0; y < e->sy1 && e->shift; y++) {
            for (uint32_t x = w - 1; x >= e->shift; x--)
                px_set(ebuf, y * w + x, px_get(ebuf, y * w + x - e->shift));
            for (uint32_t x = 0; x < e->shift; x++)
                px_set(ebuf, y * w + x, e->fill);
        }
    }
}

static const uint8_t *upload_replacement_make(uint64_t h, const uint8_t *src, uint32_t len, uint64_t *new_hash);

/* src: the upload's bytes (len). The changed picture (a buffer of ours, until the next call), or NULL. */
const uint8_t *upload_replacement(uint64_t h, const uint8_t *src, uint32_t len, uint64_t *new_hash) {
    static int off = -1;
    if (off < 0) {
        off = getenv("IW_NO_REPLACE") != NULL;
        rt_log("pictures: %d of the game's messages without the PS2's name%s", (int)(sizeof k_rep / sizeof k_rep[0]) - 1,
               off ? " (not: IW_NO_REPLACE)" : "");
    }
    if (off)
        return NULL;
    /* (the last eight pictures changed, again: menus upload their help lines every picture, ~60 times a second, and
       the Options' panel and the Controller page upload their help line, title, header and buttons by turns: one
       remembered was made anew each time. Each kept in a copy of its own: the makers' buffers are shared.) */
    static struct { uint64_t in, out; uint32_t len, cap; uint8_t *buf; } kept[8];
    static unsigned next;
    for (int k = 0; k < 8; k++)
            if (kept[k].buf && kept[k].in == h && kept[k].len == len) {
                *new_hash = kept[k].out;
                return kept[k].buf;
            }
    const uint8_t *res = upload_replacement_make(h, src, len, new_hash);
    if (res) {
        unsigned k = next++ & 7;
        if (kept[k].cap < len) {
            free(kept[k].buf);
            kept[k].buf = malloc(len);
            kept[k].cap = kept[k].buf ? len : 0;
        }
        if (kept[k].buf) {
            memcpy(kept[k].buf, res, len);
            kept[k].in = h;
            kept[k].len = len;
            kept[k].out = *new_hash;
            return kept[k].buf;
        }
        kept[k].len = 0;
    }
    return res;
}

extern uint64_t Gs_BytesHash(const uint8_t *p, uint32_t n);

static const uint8_t *upload_replacement_make(uint64_t h, const uint8_t *src, uint32_t len, uint64_t *new_hash) {
    for (unsigned i = 0; k_paint[i].len; i++) {
        const Paint *r = &k_paint[i];
        if (r->hash != h || r->len != len)
            continue;
        uint32_t rowb = r->w / 2u, at = r->y0 * rowb, n = r->rows * rowb;
        if (at + n > len)
            return NULL;
        static uint8_t *pbuf;
        static uint32_t pcap;
        if (pcap < len) {
            free(pbuf);
            pbuf = malloc(len);
            pcap = pbuf ? len : 0;
        }
        if (!pbuf)
            return NULL;
        memcpy(pbuf, src, len);
        memcpy(pbuf + at, r->pix, n);
        *new_hash = r->new_hash;
        return pbuf;
    }
    {   /* the edits: controls.py's (k_edit), each one whose picture this is applied in turn to the one copy; the hash given is the last one's (made over
           the whole result) */
        static uint8_t *ebuf;
        static uint32_t ecap;
        const Edit *last = NULL;
            for (unsigned i = 0; k_edit[i].len; i++) {
                const Edit *e = &k_edit[i];
                if (e->hash != h || e->len != len || (e->bits != 8 && e->bits != 4) || (uint32_t)e->w * e->h * e->bits / 8u != len ||
                    e->px0 + e->pw > e->w || e->py0 + e->ph > e->h || e->sy1 > e->h || e->shift >= e->w)
                    continue;
                if (!last) {
                    if (ecap < len) {
                        free(ebuf);
                        ebuf = malloc(len);
                        ecap = ebuf ? len : 0;
                    }
                    if (!ebuf)
                        return NULL;
                    memcpy(ebuf, src, len);
                }
                edit_apply(e, ebuf);
                last = e;
            }
        if (last) {
            *new_hash = last->new_hash;
            if (getenv("IW_REPLACE_CHECK")) {
                rt_log("pictures: %016llx changed: %s", (unsigned long long)h, Gs_BytesHash(ebuf, len) == last->new_hash ? "as made" : "DIFFERENT from the tools'");
            }
            return ebuf;
        }
    }
    for (unsigned t = 0; t < 2; t++)
    for (unsigned i = 0; (t ? k_rep_ctl : k_rep)[i].len; i++) {
        const Rep *r = &(t ? k_rep_ctl : k_rep)[i];
        if (r->hash != h || r->len != len || r->w > 1024)
            continue;
        static uint8_t *buf;
        static uint32_t cap;
        static uint8_t row[1024];
        if (cap < len) {
            free(buf);
            buf = malloc(len);
            cap = buf ? len : 0;
        }
        if (!buf)
            return NULL;
        memcpy(buf, src, len);
        for (unsigned c = 0; c < r->ncuts; c++) {
            const RepCut *k = &r->cuts[c];
            int w = r->w;
            if (k->shift == REP_ERASE) {   /* (rows y0..y1, columns x0..x1 cleared) */
                for (int y = k->y0; y < k->y1 && y < r->h; y++)
                    for (int x = k->x0; x < k->x1 && x < w; x++)
                        px_set(buf, (uint32_t)y * (uint32_t)w + (uint32_t)x, r->bg);
                continue;
            }
            if (k->shift == REP_COPY) {    /* (rows y0..y1, columns x0..x1 copied to the next cut's y0, x0) */
                if (c + 1 >= r->ncuts || r->cuts[c + 1].shift != REP_COPY_TO)
                    return NULL;
                const RepCut *d = &r->cuts[++c];
                for (int y = k->y0; y < k->y1; y++)
                    for (int x = k->x0; x < k->x1; x++) {
                        int ty = d->y0 + y - k->y0, tx = d->x0 + x - k->x0;
                        if (y < r->h && x < w && ty < r->h && tx < w)
                            px_set(buf, (uint32_t)ty * (uint32_t)w + (uint32_t)tx,
                                   px_get(buf, (uint32_t)y * (uint32_t)w + (uint32_t)x));
                    }
                continue;
            }
            if (k->x0 < 0) {               /* (rows y0..y1 moved down shift rows, those they leave cleared) */
                for (int y = k->y1 - 1; y >= k->y0; y--)
                    if (y + k->shift < r->h)
                        for (int x = 0; x < w; x++)
                            px_set(buf, (uint32_t)(y + k->shift) * (uint32_t)w + (uint32_t)x,
                                   px_get(buf, (uint32_t)y * (uint32_t)w + (uint32_t)x));
                for (int y = k->y0; y < k->y0 + k->shift && y < r->h; y++)
                    for (int x = 0; x < w; x++)
                        px_set(buf, (uint32_t)y * (uint32_t)w + (uint32_t)x, r->bg);
                continue;
            }
            for (int y = k->y0; y < k->y1 && y < r->h; y++) {
                uint32_t base = (uint32_t)y * (uint32_t)w;
                int n = 0;
                for (int x = 0; x < w; x++)
                    if (x < k->x0 || x >= k->x1)
                        row[n++] = (uint8_t)px_get(buf, base + (uint32_t)x);
                for (; n < w; n++)
                    row[n] = r->bg;
                for (int x = 0; x < w; x++) {
                    int sx = x - k->shift;
                    px_set(buf, base + (uint32_t)x, (sx >= 0 && sx < w) ? row[sx] : r->bg);
                }
            }
        }
        *new_hash = r->new_hash;
        if (getenv("IW_REPLACE_CHECK")) {   /* (PC: the same bytes as messages.py made) */
            uint64_t got = Gs_BytesHash(buf, len);
            rt_log("pictures: %016llx changed: %s", (unsigned long long)h, got == r->new_hash ? "as made" : "DIFFERENT from the tool's");
        }
        return buf;
    }
    return NULL;
}

