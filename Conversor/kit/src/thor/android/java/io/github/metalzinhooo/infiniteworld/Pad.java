package io.github.metalzinhooo.infiniteworld;

import android.content.Context;
import android.content.SharedPreferences;
import android.graphics.Canvas;
import android.graphics.LinearGradient;
import android.graphics.Paint;
import android.graphics.Path;
import android.graphics.RadialGradient;
import android.graphics.Shader;
import android.view.HapticFeedbackConstants;
import android.view.MotionEvent;
import android.view.View;

/** The buttons on the glass. Each shows what it does in a fight: a fist, a foot, a ball of ki, a dodge. A finger may
 *  slide from one to another, and between two of the four presses both. */
final class Pad extends View {
    interface Out { void pad(int buttons); }
    /** (Editor) a button was chosen; one is being dragged */
    interface Edit { void picked(); void moving(boolean on); }
    static final String PLACES = "places", SIZE = "size", SEEN = "seen", WORDS = "words", BUZZ = "buzz", AWAY = "away";      /* the preferences */
    private static final float[] SIZES = {.85f, 1, 1.15f, 1.3f}, ALPHAS = {1, .78f, .45f, 0};
    static final int L2 = 1, R2 = 2, L1 = 4, R1 = 8, TRIANGLE = 0x10, CIRCLE = 0x20, CROSS = 0x40, SQUARE = 0x80, SELECT = 0x100, START = 0x800,
        UP = 0x1000, RIGHT = 0x2000, DOWN = 0x4000, LEFT = 0x8000;
    private static final int[] FACE = {SQUARE, TRIANGLE, CIRCLE, CROSS};

    private static final class Key {
        final int bit, color;
        final String name, what;
        float x, y, r;                       /* on the screen, now */
        float px, py, size = 1;              /* where the player put it (in the screen's heights, from its nearer side: the width may
                                                change with the phone's bars), how big against the others */
        boolean own, off;                    /* it was moved; it is not shown */
        Key(int bit, int color, String name, String what) { this.bit = bit; this.color = color; this.name = name; this.what = what; }
    }
    private final Key[] keys = {
        new Key(SQUARE, 0xFFF08CC8, "", "SOCO"), new Key(TRIANGLE, 0xFF4FD9A0, "", "CHUTE"), new Key(CIRCLE, 0xFFFF6A5E, "", "KI"), new Key(CROSS, 0xFF78B4FF, "", "ESQUIVA"),
        new Key(L1, 0xFFFFC43D, "L1", ""), new Key(R1, 0xFFFFC43D, "R1", ""), new Key(R2, 0xFFFFC43D, "R2", ""),
        new Key(SELECT, 0xFFD5DCE8, "SELECT", ""), new Key(START, 0xFFD5DCE8, "START", "")};
    private static final String[] CALLED = {"Soco (quadrado)", "Chute (tri\u00e2ngulo)", "Ki (c\u00edrculo)", "Esquiva (X)", "L1", "R1", "R2", "SELECT", "START", "Direcional"};
    private final Key ball = new Key(0, 0xFFFFC43D, "", "");
    private final Key[] all = {keys[0], keys[1], keys[2], keys[3], keys[4], keys[5], keys[6], keys[7], keys[8], ball};
    private final SharedPreferences prefs;
    private Edit edit;
    private Key chosen;
    private float grabX, grabY;
    private boolean words, buzz, away, quiet;
    private final Out out;
    private final Paint p = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Path path = new Path();
    private int held, stickId = -1;
    private float cx, cy, cr, dx, dy;        /* the stick: its place, which never changes, and how far its ball is pushed */
    private int way = -1;                    /* the one of the eight it points to (0 right, then upwards), -1: none */
    private float alpha;

    Pad(Context c, SharedPreferences prefs, Out out) { super(c); this.out = out; this.prefs = prefs; load(); }

    /** what is kept in the preferences, again */
    void load() {
        alpha = ALPHAS[prefs.getInt(SEEN, 1)];
        words = prefs.getBoolean(WORDS, true);
        buzz = prefs.getBoolean(BUZZ, true);
        away = prefs.getBoolean(AWAY, true);
        reset();
        String[] v = prefs.getString(PLACES, "").split(";");
        for (int i = 0; i < all.length && v.length == all.length; i++) {
            String[] f = v[i].split(",");
            if (f.length != 5) continue;
            Key k = all[i];
            k.own = f[0].equals("1");
            k.px = Float.parseFloat(f[1]); k.py = Float.parseFloat(f[2]); k.size = Float.parseFloat(f[3]);
            k.off = f[4].equals("1");
        }
        arrange();
    }
    void save() {
        StringBuilder b = new StringBuilder();
        for (Key k : all) b.append(k.own ? 1 : 0).append(',').append(k.px).append(',').append(k.py).append(',').append(k.size).append(',').append(k.off ? 1 : 0).append(';');
        prefs.edit().putString(PLACES, b.toString()).apply();
    }
    void reset() {
        for (Key k : all) { k.own = k.off = false; k.size = 1; }
        arrange();
    }

    /* ---- the editor */
    void edit(Edit e) { edit = e; chosen = null; release(); }
    String picked() { for (int i = 0; i < all.length; i++) if (all[i] == chosen) return CALLED[i]; return null; }
    int percent() { return Math.round(chosen.size * 100); }
    boolean low() { return chosen != null && chosen.y > getHeight() / 2f; }
    boolean hidden() { return chosen.off; }
    void hideIt() { if (chosen != null) { chosen.off = !chosen.off; invalidate(); } }
    void grow(float by) {
        if (chosen == null) return;
        chosen.size = Math.max(.6f, Math.min(1.8f, Math.round((chosen.size + by) * 10) / 10f));
        arrange();
    }
    private boolean drag(MotionEvent e) {
        float x = e.getX(0), y = e.getY(0);
        int act = e.getActionMasked();
        if (act == MotionEvent.ACTION_DOWN) {
            float best = 1e9f;
            Key was = chosen;
            chosen = null;
            for (Key k : all) {
                float d = (float) Math.hypot(x - k.x, y - k.y) / k.r;
                if (d < 1.2f && d < best) { best = d; chosen = k; }
            }
            if (chosen == null) { chosen = was; grabX = Float.NaN; }
            else { grabX = chosen.x - x; grabY = chosen.y - y; edit.moving(true); edit.picked(); }
        } else if (act == MotionEvent.ACTION_MOVE && chosen != null && !Float.isNaN(grabX)) {
            float u = getHeight(), w = getWidth();
            float nx = Math.max(chosen.r, Math.min(w - chosen.r, x + grabX)), ny = Math.max(chosen.r, Math.min(u - chosen.r, y + grabY));
            chosen.own = true;
            chosen.px = (nx < w / 2 ? nx : nx - w) / u;
            chosen.py = ny / u;
            arrange();
        } else if (act == MotionEvent.ACTION_UP || act == MotionEvent.ACTION_CANCEL) edit.moving(false);
        invalidate();
        return true;
    }
    /** a real controller is in use: the buttons go away until the next touch */
    void rest() { if (away && !quiet) { quiet = true; invalidate(); } }

    @Override protected void onSizeChanged(int w, int h, int ow, int oh) { arrange(); }
    private void arrange() {
        float w = getWidth(), h = getHeight(), big = SIZES[prefs.getInt(SIZE, 1)];
        if (h == 0) return;
        float u = h, right = w - .34f * u, low = h - .35f * u, d = .185f * u, r = .108f * u;
        place(0, right - d, low, r);
        place(1, right, low - d, r);
        place(2, right + d, low, r);
        place(3, right, low + d, r);
        place(4, .17f * u, .25f * u, .078f * u);
        place(5, w - .17f * u, .25f * u, .078f * u);
        place(6, w - .38f * u, .17f * u, .078f * u);
        place(7, .13f * u, .075f * u, .05f * u);
        place(8, w - .13f * u, .075f * u, .05f * u);
        place(9, .33f * u, h - .31f * u, .235f * u);
        for (Key k : all) {
            if (k.own) { k.x = k.px < 0 ? k.px * u + w : k.px * u; k.y = k.py * u; }
            k.r *= k.size * big;
            k.x = Math.max(k.r, Math.min(w - k.r, k.x));
            k.y = Math.max(k.r, Math.min(h - k.r, k.y));
        }
        cx = ball.x; cy = ball.y; cr = ball.r;
        invalidate();
    }
    private void place(int i, float x, float y, float r) { all[i].x = x; all[i].y = y; all[i].r = r; }

    /* ---- the fingers */
    private int at(float x, float y) {
        int b = 0, near = 0;
        float best = 1e9f;
        for (Key k : keys) {
            if (k.off) continue;
            float d = (float) Math.hypot(x - k.x, y - k.y);
            boolean face = (k.bit & 0xf0) != 0;
            if (face && d < k.r * 1.22f) b |= k.bit;
            float reach = k.r * (face ? 1.5f : 1.45f);
            if (d < reach && d / k.r < best) { best = d / k.r; near = k.bit; }
        }
        return b != 0 && (near & 0xf0) != 0 ? b | near : near;
    }
    private static final int[] WAYS = {RIGHT, RIGHT | UP, UP, UP | LEFT, LEFT, LEFT | DOWN, DOWN, DOWN | RIGHT};
    /* The finger, from the stick's middle: any distance will do, only the side counts. Straight ways are wider than the
       slanting ones (a run must not become a jump), and the one held is let go a little late, so that it does not shake. */
    private void push(float x, float y) {
        float d = (float) Math.hypot(x, y), far = cr * .62f;
        dx = d > far ? x * far / d : x;
        dy = d > far ? y * far / d : y;
        if (d < cr * (way < 0 ? .2f : .14f)) { way = -1; return; }
        double a = Math.toDegrees(Math.atan2(-y, x));
        if (way >= 0 && Math.abs(apart(a, way * 45)) < (way % 2 == 0 ? 28 : 17) + 7) return;
        way = (int) Math.round(a / 90) * 2 & 7;
        double off = apart(a, way * 45);
        if (Math.abs(off) > 28) way = way + (off > 0 ? 1 : -1) & 7;
    }
    private static double apart(double a, double b) { return ((a - b) % 360 + 540) % 360 - 180; }
    private boolean stickArea(float x, float y) { return !ball.off && Math.hypot(x - cx, y - cy) < cr * 1.7f; }
    @Override public boolean onTouchEvent(MotionEvent e) {
        if (edit != null) return drag(e);
        quiet = false;
        int act = e.getActionMasked(), i = e.getActionIndex();
        if (act == MotionEvent.ACTION_DOWN || act == MotionEvent.ACTION_POINTER_DOWN) {
            float x = e.getX(i), y = e.getY(i);
            boolean none = at(x, y) == 0, st = stickArea(x, y);
            if (act == MotionEvent.ACTION_DOWN && none && !st && (MainActivity.now & 2) == 0) return false;    /* (a menu's row, under the glass) */
            if (stickId < 0 && none && st) stickId = e.getPointerId(i);
        }
        boolean gone = act == MotionEvent.ACTION_UP || act == MotionEvent.ACTION_CANCEL;
        int b = 0;
        boolean stick = false;
        for (int k = 0; !gone && k < e.getPointerCount(); k++) {
            if (act == MotionEvent.ACTION_POINTER_UP && k == i) continue;
            float x = e.getX(k), y = e.getY(k);
            if (e.getPointerId(k) != stickId) { b |= at(x, y); continue; }
            stick = true;
            push(x - cx, y - cy);
            if (way >= 0) b |= WAYS[way];
        }
        if (!stick) { stickId = -1; way = -1; dx = dy = 0; }
        if (b != held) {
            if (buzz && (b & ~held & 0xfff) != 0) performHapticFeedback(HapticFeedbackConstants.KEYBOARD_TAP);
            held = b;
            out.pad(b);
        }
        invalidate();
        return true;
    }
    void release() { held = 0; stickId = way = -1; dx = dy = 0; invalidate(); }

    /* ---- the picture */
    private int tint(int color, float a) { return color & 0xFFFFFF | Math.round((color >>> 24) * a * alpha) << 24; }
    private void fill(int color, float a) { p.setShader(null); p.setStyle(Paint.Style.FILL); p.setColor(tint(color, a)); }
    private void line(int color, float a, float w) { p.setShader(null); p.setStyle(Paint.Style.STROKE); p.setStrokeWidth(w); p.setStrokeJoin(Paint.Join.ROUND); p.setStrokeCap(Paint.Cap.ROUND); p.setColor(tint(color, a)); }
    /* a color on the way to another (both opaque) */
    private static int mix(int a, int b, float t) {
        int r = 0xFF000000;
        for (int at = 0; at <= 16; at += 8) r |= Math.round((a >> at & 255) * (1 - t) + (b >> at & 255) * t) << at;
        return r;
    }
    /* what is painted next comes from this gradient (its colors are tinted already) */
    private void paint(Shader sh) { p.setStyle(Paint.Style.FILL); p.setColor(0xFF000000); p.setShader(sh); }
    private void down(float top, float bottom, int c0, int c1) { paint(new LinearGradient(0, top, 0, bottom, c0, c1, Shader.TileMode.CLAMP)); }
    /* a soft round light or shadow: full up to "from" of the radius, gone at its edge */
    private void halo(Canvas c, float x, float y, float r, float from, int color, float a) {
        paint(new RadialGradient(x, y, r, new int[] {tint(color, a), tint(color, a), tint(color, 0)}, new float[] {0, from, 1}, Shader.TileMode.CLAMP));
        c.drawCircle(x, y, r, p);
    }
    private void pill(Canvas c, float x, float y, float w, float h) { c.drawRoundRect(x - w, y - h, x + w, y + h, h, h, p); }

    @Override protected void onDraw(Canvas c) {
        float was = alpha;
        if (quiet && edit == null) return;
        if (edit != null) alpha = Math.max(alpha, .45f);
        for (Key k : keys) {
            if (k.off && edit == null) continue;
            if (k.off) alpha = .22f;
            boolean on = (held & k.bit) != 0;
            if ((k.bit & 0xf0) != 0) orb(c, k, on); else cap(c, k, on);
            alpha = edit != null ? Math.max(was, .45f) : was;
        }
        if (ball.off) alpha = .22f;
        if (!ball.off || edit != null) stick(c);
        alpha = was;
        if (edit != null && chosen != null) {
            line(0xFFFFFFFF, 1 / Math.max(.01f, alpha), getHeight() * .006f);
            c.drawCircle(chosen.x, chosen.y, chosen.r * 1.12f, p);
        }
    }
    /* one of the four of the fight: a ball of colored glass in a ring of metal */
    private void orb(Canvas c, Key k, boolean on) {
        float x = k.x, y = k.y, r = on ? k.r * .96f : k.r;
        if (on) halo(c, x, y, r * 1.45f, .66f, k.color, .85f);
        else halo(c, x, y + r * .1f, r * 1.2f, .78f, 0xFF000000, .45f);
        down(y - r, y + r, tint(mix(k.color, 0xFFFFFFFF, .65f), 1), tint(mix(k.color, 0xFF000000, .45f), 1));
        c.drawCircle(x, y, r, p);
        fill(0xFF0A1024, .9f);
        c.drawCircle(x, y, r * .87f, p);
        int light = mix(k.color, 0xFFFFFFFF, on ? .55f : .05f), mid = mix(k.color, 0xFF0A1024, on ? 0 : .24f), deep = mix(k.color, 0xFF0A1024, on ? .35f : .62f);
        float a = on ? 1 : .94f;
        paint(new RadialGradient(x, y + r * .38f, r * 1.3f, new int[] {tint(light, a), tint(mid, a), tint(deep, a)}, new float[] {0, .5f, 1}, Shader.TileMode.CLAMP));
        c.drawCircle(x, y, r * .83f, p);
        down(y - r * .8f, y - r * .12f, tint(0xFFFFFFFF, .5f), tint(0xFFFFFFFF, .02f));      /* the shine on the glass */
        c.drawRoundRect(x - r * .56f, y - r * .78f, x + r * .56f, y - r * .12f, r * .56f, r * .33f, p);
        c.save();
        c.translate(x, words ? y - r * .12f : y);
        float s = r * (words ? .46f : .54f);
        if (k.bit == SQUARE) fist(c, s);
        else if (k.bit == TRIANGLE) kick(c, s);
        else if (k.bit == CIRCLE) ki(c, s, on);
        else dodge(c, s);
        c.restore();
        if (words) text(c, k.what, x, y + r * .62f, r * .23f, 0xFFFFFFFF);
        mark(c, k, r);
    }
    /* the others: a flat cap, longer than it is tall */
    private void cap(Canvas c, Key k, boolean on) {
        float x = k.x, y = k.y, r = on ? k.r * .95f : k.r;
        boolean small = k.name.length() > 2;
        float w = r * (small ? 1.3f : 1.12f), h = r * (small ? .66f : .76f);
        fill(0xFF000000, .28f);
        pill(c, x, y + r * .14f, w, h);
        if (on) { line(k.color, .45f, r * .22f); pill(c, x, y, w + r * .07f, h + r * .07f); p.setStyle(Paint.Style.STROKE); }
        down(y - h, y + h, tint(mix(k.color, 0xFFFFFFFF, .6f), 1), tint(mix(k.color, 0xFF000000, .45f), 1));
        pill(c, x, y, w, h);
        float in = r * .1f;
        down(y - h, y + h, tint(on ? mix(k.color, 0xFFFFFFFF, .3f) : 0xFF3A4668, .94f), tint(on ? mix(k.color, 0xFF000000, .25f) : 0xFF0C1226, .94f));
        pill(c, x, y, w - in, h - in);
        down(y - h + in, y, tint(0xFFFFFFFF, .3f), tint(0xFFFFFFFF, 0));
        pill(c, x, y - h * .38f, w - in * 2.6f, h * .36f);
        float size = r * (small ? .42f : .74f);
        text(c, k.name, x, y + size * .35f, size, on ? 0xFFFFFFFF : mix(k.color, 0xFFFFFFFF, .7f));
    }
    private void text(Canvas c, String t, float x, float y, float size, int color) {
        p.setTextSize(size);
        p.setTextAlign(Paint.Align.CENTER);
        p.setFakeBoldText(true);
        line(0xFF0A1024, .85f, size * .2f);
        c.drawText(t, x, y, p);
        fill(color, 1);
        c.drawText(t, x, y, p);
    }
    /* the PS2's own sign, small, on the button's ring */
    private void mark(Canvas c, Key k, float r) {
        float ox = k.x + (k.bit == SQUARE ? -.71f : .71f) * r, oy = k.y + (k.bit == CROSS ? .71f : -.71f) * r, s = r * .12f;
        fill(0xFF0A1024, 1);
        c.drawCircle(ox, oy, r * .23f, p);
        line(mix(k.color, 0xFFFFFFFF, .25f), 1, r * .055f);
        path.reset();
        if (k.bit == SQUARE) c.drawRect(ox - s * .85f, oy - s * .85f, ox + s * .85f, oy + s * .85f, p);
        else if (k.bit == CIRCLE) c.drawCircle(ox, oy, s, p);
        else if (k.bit == TRIANGLE) { path.moveTo(ox, oy - s * 1.1f); path.lineTo(ox + s, oy + s * .65f); path.lineTo(ox - s, oy + s * .65f); path.close(); c.drawPath(path, p); }
        else { c.drawLine(ox - s * .8f, oy - s * .8f, ox + s * .8f, oy + s * .8f, p); c.drawLine(ox + s * .8f, oy - s * .8f, ox - s * .8f, oy + s * .8f, p); }
    }
    /* The four drawings share one way: a white shape with a dark edge. The edge goes first, under all the parts. */
    private static final int INK = 0xFF0A1024, BONE = 0xFFFFF8EC;
    private void pass(int pass, float s) { if (pass == 0) line(INK, 1, s * .24f); else down(-s, s, tint(0xFFFFFFFF, 1), tint(0xFFFFDFAE, 1)); }
    /* a fist coming, seen from the front */
    private void fist(Canvas c, float s) {
        line(0xFFFFE27A, 1, s * .11f);                             /* the air it hits */
        for (int i = 0; i < 5; i++) {
            double a = Math.PI * (1.18 + i * .16);
            float x = (float) Math.cos(a), y = (float) Math.sin(a);
            c.drawLine(x * s * 1.02f, y * s * .98f, x * s * 1.3f, y * s * 1.24f, p);
        }
        for (int pass = 0; pass < 2; pass++) {
            pass(pass, s);
            for (int i = 0; i < 4; i++) {                          /* the fingers */
                float x = -s * .8f + i * s * .4f, y = i == 1 || i == 2 ? -s * .66f : -s * .56f;
                c.drawRoundRect(x, y, x + s * .4f, s * .16f, s * .19f, s * .19f, p);
            }
            c.drawRoundRect(-s * .78f, -s * .16f, s * .78f, s * .58f, s * .26f, s * .26f, p);      /* the hand */
            c.drawRoundRect(-s * .46f, s * .62f, s * .5f, s * .94f, s * .1f, s * .1f, p);          /* the wrist */
        }
        line(INK, .8f, s * .08f);
        for (int i = 1; i < 4; i++) c.drawLine(-s * .8f + i * s * .4f, -s * .46f, -s * .8f + i * s * .4f, -s * .04f, p);
        c.drawRoundRect(-s * .58f, s * .08f, s * .34f, s * .38f, s * .15f, s * .15f, p);           /* the thumb */
    }
    /* a boot, toe first, and the air behind it */
    private void kick(Canvas c, float s) {
        line(0xFFFFFFFF, .9f, s * .11f);
        c.drawLine(-s * 1.25f, -s * .2f, -s * .88f, -s * .2f, p);
        c.drawLine(-s * 1.3f, s * .2f, -s * .8f, s * .2f, p);
        c.drawLine(-s * 1.1f, s * .6f, -s * .78f, s * .6f, p);
        c.save();
        c.rotate(-22, 0, 0);
        for (int pass = 0; pass < 2; pass++) {
            pass(pass, s);
            path.reset();
            path.moveTo(-s * .56f, -s * .86f); path.lineTo(s * .2f, -s * .86f); path.lineTo(s * .18f, -s * .16f);
            path.quadTo(s * .3f, s * .08f, s * .7f, s * .14f); path.quadTo(s * 1.16f, s * .24f, s * 1.12f, s * .66f);
            path.lineTo(-s * .5f, s * .66f); path.quadTo(-s * .66f, s * .62f, -s * .62f, s * .34f); path.close();
            c.drawPath(path, p);
        }
        line(0xFF2F6BD8, 1, s * .17f);                              /* the boot's top and sole */
        c.drawLine(-s * .48f, -s * .66f, s * .12f, -s * .66f, p);
        c.drawLine(-s * .52f, s * .55f, s * 1.0f, s * .55f, p);
        c.restore();
    }
    /* a ball of ki, with its flames */
    private void ki(Canvas c, float s, boolean on) {
        halo(c, 0, 0, s * 1.35f, .35f, 0xFF7FE4FF, .9f);
        path.reset();
        for (int i = 0; i < 20; i++) {
            double a = i * Math.PI / 10 + (on ? .16 : 0);
            float q = s * (i % 2 == 0 ? i % 4 == 0 ? 1.2f : .98f : .68f), x = (float) Math.cos(a) * q, y = (float) Math.sin(a) * q;
            if (i == 0) path.moveTo(x, y); else path.lineTo(x, y);
        }
        path.close();
        line(INK, .8f, s * .2f);
        c.drawPath(path, p);
        paint(new RadialGradient(0, 0, s * 1.2f, new int[] {tint(0xFFFFFFFF, 1), tint(0xFFBFF4FF, 1), tint(0xFF2F8CFF, 1)}, new float[] {0, .5f, 1}, Shader.TileMode.CLAMP));
        c.drawPath(path, p);
        fill(0xFFFFFFFF, 1);
        c.drawCircle(0, 0, s * .42f, p);
    }
    /* gone in a step: two arrows, and the pale one left behind */
    private void dodge(Canvas c, float s) {
        for (int i = 0; i < 3; i++) {
            float o = -s * .92f + i * s * .62f;
            path.reset();
            path.moveTo(o, -s * .72f); path.lineTo(o + s * .34f, -s * .72f); path.lineTo(o + s * 1f, 0); path.lineTo(o + s * .34f, s * .72f);
            path.lineTo(o, s * .72f); path.lineTo(o + s * .62f, 0); path.close();
            if (i == 0) { fill(0xFFCFE4FF, .4f); c.drawPath(path, p); continue; }
            for (int pass = 0; pass < 2; pass++) {
                if (i == 1 && pass == 0) line(INK, 1, s * .2f); else if (pass == 0) line(INK, 1, s * .24f); else pass(1, s);
                c.drawPath(path, p);
            }
        }
    }
    private void stick(Canvas c) {
        halo(c, cx, cy + cr * .05f, cr * 1.14f, .84f, 0xFF000000, .4f);
        down(cy - cr, cy + cr, tint(0xFFFFE9A8, .95f), tint(0xFF9A6410, .95f));      /* the ring of gold */
        c.drawCircle(cx, cy, cr, p);
        fill(0xFF0A1024, .75f);
        c.drawCircle(cx, cy, cr * .93f, p);
        paint(new RadialGradient(cx, cy, cr * .9f, new int[] {tint(0xFF3A5590, .7f), tint(0xFF1B2A52, .7f), tint(0xFF0A1024, .7f)}, new float[] {0, .6f, 1}, Shader.TileMode.CLAMP));
        c.drawCircle(cx, cy, cr * .9f, p);
        line(0xFFFFC43D, .3f, cr * .018f);
        c.drawCircle(cx, cy, cr * .55f, p);
        for (int i = 0; i < 4; i++) {
            boolean on = (held & new int[] {UP, RIGHT, DOWN, LEFT}[i]) != 0;
            c.save();
            c.rotate(90 * i, cx, cy);
            if (on) halo(c, cx, cy - cr * .72f, cr * .3f, .2f, 0xFFFFC43D, .9f);
            path.reset();
            path.moveTo(cx - cr * .17f, cy - cr * .65f); path.lineTo(cx, cy - cr * .8f); path.lineTo(cx + cr * .17f, cy - cr * .65f);
            line(on ? 0xFFFFFFFF : 0xFFFFD46B, on ? 1 : .9f, cr * .07f);
            c.drawPath(path, p);
            c.restore();
        }
        float x = cx + dx, y = cy + dy, k = cr * .4f;
        halo(c, x, y + k * .18f, k * 1.3f, .7f, 0xFF000000, .55f);
        ball(c, p, path, x, y, k, alpha);
        down(y - k * .92f, y - k * .2f, tint(0xFFFFFFFF, .65f), tint(0xFFFFFFFF, 0));
        c.drawRoundRect(x - k * .58f, y - k * .9f, x + k * .58f, y - k * .22f, k * .58f, k * .34f, p);
    }
    /** the four-star ball */
    private static final float[][] STARS = {{0, 0}, {-.3f, .05f, .3f, -.05f}, {0, -.3f, -.3f, .22f, .3f, .22f}, {-.26f, -.24f, .26f, -.24f, -.26f, .28f, .26f, .28f},
        {0, -.42f, .42f, -.08f, .26f, .4f, -.26f, .4f, -.42f, -.08f}, {-.24f, -.42f, .24f, -.42f, -.5f, .02f, .5f, .02f, -.24f, .44f, .24f, .44f}, {-.24f, -.44f, .24f, -.44f, -.5f, 0, 0, 0, .5f, 0, -.24f, .44f, .24f, .44f}};
    static void ball(Canvas c, Paint p, Path path, float x, float y, float k, float a) { ball(c, p, path, x, y, k, a, 4); }
    static void ball(Canvas c, Paint p, Path path, float x, float y, float k, float a, int stars) {
        int full = Math.round(255 * a) << 24;
        p.setStyle(Paint.Style.FILL);
        p.setColor(full);
        p.setShader(new RadialGradient(x - k * .35f, y - k * .4f, k * 1.5f, new int[] {0xFFF3C4 | full, 0xFFB52E | full, 0xD9620C | full}, new float[] {0, .45f, 1}, Shader.TileMode.CLAMP));
        c.drawCircle(x, y, k, p);
        p.setShader(null);
        p.setStyle(Paint.Style.STROKE);
        p.setStrokeWidth(k * .06f);
        p.setColor(0x7A3204 | full);
        c.drawCircle(x, y, k * .97f, p);
        p.setStyle(Paint.Style.FILL);
        p.setColor(0xC81E1E | full);
        float[] at = STARS[stars - 1];
        for (int i = 0; i < stars; i++) star(c, p, path, x + at[2 * i] * k, y + at[2 * i + 1] * k, k * (stars == 1 ? .42f : stars < 4 ? .27f : stars == 4 ? .21f : .19f));
    }
    private static void star(Canvas c, Paint p, Path path, float x, float y, float r) {
        path.reset();
        for (int i = 0; i < 10; i++) {
            double a = -Math.PI / 2 + i * Math.PI / 5;
            float q = i % 2 == 0 ? r : r * .42f, px = x + (float) Math.cos(a) * q, py = y + (float) Math.sin(a) * q;
            if (i == 0) path.moveTo(px, py); else path.lineTo(px, py);
        }
        path.close();
        c.drawPath(path, p);
    }
}
