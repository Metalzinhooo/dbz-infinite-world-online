package io.github.metalzinhooo.infiniteworld;

import android.content.Context;
import android.graphics.Canvas;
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
    static final int L2 = 1, R2 = 2, L1 = 4, R1 = 8, TRIANGLE = 0x10, CIRCLE = 0x20, CROSS = 0x40, SQUARE = 0x80, SELECT = 0x100, START = 0x800,
        UP = 0x1000, RIGHT = 0x2000, DOWN = 0x4000, LEFT = 0x8000;
    private static final int[] FACE = {SQUARE, TRIANGLE, CIRCLE, CROSS};

    private static final class Key {
        final int bit, color;
        final String name, what;
        float x, y, r;
        Key(int bit, int color, String name, String what) { this.bit = bit; this.color = color; this.name = name; this.what = what; }
    }
    private final Key[] keys = {
        new Key(SQUARE, 0xFFF08CC8, "", "SOCO"), new Key(TRIANGLE, 0xFF4FD9A0, "", "CHUTE"), new Key(CIRCLE, 0xFFFF6A5E, "", "KI"), new Key(CROSS, 0xFF78B4FF, "", "ESQUIVA"),
        new Key(L1, 0xFFFFC43D, "L1", ""), new Key(R1, 0xFFFFC43D, "R1", ""), new Key(R2, 0xFFFFC43D, "R2", ""),
        new Key(SELECT, 0xFFD5DCE8, "SELECT", ""), new Key(START, 0xFFD5DCE8, "START", "")};
    private final Out out;
    private final Paint p = new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Path path = new Path();
    private int held, stickId = -1;
    private float cx, cy, cr, sx, sy, dx, dy;      /* the stick: its place at rest, where the finger put it, how far it is pushed */
    private float alpha = .78f;

    Pad(Context c, Out out) { super(c); this.out = out; }

    @Override protected void onSizeChanged(int w, int h, int ow, int oh) {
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
        cr = .2f * u;
        cx = sx = .34f * u;
        cy = sy = h - .33f * u;
    }
    private void place(int i, float x, float y, float r) { keys[i].x = x; keys[i].y = y; keys[i].r = r; }

    /* ---- the fingers */
    private int at(float x, float y) {
        int b = 0, near = 0;
        float best = 1e9f;
        for (Key k : keys) {
            float d = (float) Math.hypot(x - k.x, y - k.y);
            boolean face = (k.bit & 0xf0) != 0;
            if (face && d < k.r * 1.22f) b |= k.bit;
            float reach = k.r * (face ? 1.5f : 1.45f);
            if (d < reach && d / k.r < best) { best = d / k.r; near = k.bit; }
        }
        return b != 0 && (near & 0xf0) != 0 ? b | near : near;
    }
    private boolean stickArea(float x, float y) { return x < getWidth() * .42f && y > getHeight() * .36f; }
    @Override public boolean onTouchEvent(MotionEvent e) {
        int act = e.getActionMasked(), i = e.getActionIndex();
        if (act == MotionEvent.ACTION_DOWN || act == MotionEvent.ACTION_POINTER_DOWN) {
            float x = e.getX(i), y = e.getY(i);
            if (stickId < 0 && at(x, y) == 0 && stickArea(x, y)) {
                stickId = e.getPointerId(i);
                sx = Math.max(cr, x);
                sy = Math.min(getHeight() - cr, y);
            }
        }
        boolean gone = act == MotionEvent.ACTION_UP || act == MotionEvent.ACTION_CANCEL;
        int b = 0;
        boolean stick = false;
        for (int k = 0; !gone && k < e.getPointerCount(); k++) {
            if (act == MotionEvent.ACTION_POINTER_UP && k == i) continue;
            float x = e.getX(k), y = e.getY(k);
            if (e.getPointerId(k) != stickId) { b |= at(x, y); continue; }
            stick = true;
            dx = x - sx;
            dy = y - sy;
            float d = (float) Math.hypot(dx, dy);
            if (d > cr * 1.15f) {            /* (the stick follows a finger that goes too far) */
                float over = 1 - cr * 1.15f / d;
                sx += dx * over; sy += dy * over;
                dx -= dx * over; dy -= dy * over;
                d = cr * 1.15f;
            }
            if (d > cr * .3f) {
                int way = (int) Math.round(Math.atan2(-dy, dx) / (Math.PI / 4)) & 7;
                b |= new int[] {RIGHT, RIGHT | UP, UP, UP | LEFT, LEFT, LEFT | DOWN, DOWN, DOWN | RIGHT}[way];
            }
        }
        if (!stick) { stickId = -1; sx = cx; sy = cy; dx = dy = 0; }
        if (b != held) {
            if ((b & ~held & 0xfff) != 0) performHapticFeedback(HapticFeedbackConstants.KEYBOARD_TAP);
            held = b;
            out.pad(b);
        }
        invalidate();
        return true;
    }
    void release() { held = 0; stickId = -1; sx = cx; sy = cy; dx = dy = 0; invalidate(); }
    void see(float a) { alpha = a; invalidate(); }

    /* ---- the picture */
    private int tint(int color, float a) { return color & 0xFFFFFF | Math.round((color >>> 24) * a * alpha) << 24; }
    private void fill(int color, float a) { p.setShader(null); p.setStyle(Paint.Style.FILL); p.setColor(tint(color, a)); }
    private void line(int color, float a, float w) { p.setShader(null); p.setStyle(Paint.Style.STROKE); p.setStrokeWidth(w); p.setStrokeJoin(Paint.Join.ROUND); p.setStrokeCap(Paint.Cap.ROUND); p.setColor(tint(color, a)); }

    @Override protected void onDraw(Canvas c) {
        for (Key k : keys) {
            boolean on = (held & k.bit) != 0;
            boolean face = (k.bit & 0xf0) != 0;
            float r = on ? k.r * 1.08f : k.r;
            p.setStyle(Paint.Style.FILL);
            p.setColor(tint(0xFF000000, 1));
            p.setShader(new RadialGradient(k.x, k.y - r * .35f, r * 1.35f, on ? tint(k.color, .95f) : tint(0xFF2B3D66, .72f), on ? tint(k.color, .45f) : tint(0xFF0A1024, .72f), Shader.TileMode.CLAMP));
            c.drawCircle(k.x, k.y, r, p);
            line(k.color, 1, r * .07f);
            c.drawCircle(k.x, k.y, r * .95f, p);
            if (face) { icon(c, k, r * .58f, on); mark(c, k, r); }
            else text(c, k.name, k.x, k.y + r * (k.name.length() > 2 ? .13f : .25f), r * (k.name.length() > 2 ? .42f : .72f), 0xFFFFFFFF);
        }
        stick(c);
    }
    private void text(Canvas c, String t, float x, float y, float size, int color) {
        p.setTextSize(size);
        p.setTextAlign(Paint.Align.CENTER);
        p.setFakeBoldText(true);
        line(0xFF000000, .7f, size * .16f);
        c.drawText(t, x, y, p);
        fill(color, 1);
        c.drawText(t, x, y, p);
    }
    /* the PS2's own sign and the word, small, on the button's rim */
    private void mark(Canvas c, Key k, float r) {
        float ox = k.x + (k.bit == CIRCLE ? .78f : k.bit == SQUARE ? -.78f : .62f) * r, oy = k.y - (k.bit == TRIANGLE ? .74f : k.bit == CROSS ? -.74f : .7f) * r, s = r * .155f;
        fill(0xFF0A1024, 1);
        c.drawCircle(ox, oy, r * .27f, p);
        line(k.color, 1, r * .06f);
        c.drawCircle(ox, oy, r * .27f, p);
        path.reset();
        if (k.bit == SQUARE) c.drawRect(ox - s * .85f, oy - s * .85f, ox + s * .85f, oy + s * .85f, p);
        else if (k.bit == CIRCLE) c.drawCircle(ox, oy, s, p);
        else if (k.bit == TRIANGLE) { path.moveTo(ox, oy - s * 1.1f); path.lineTo(ox + s, oy + s * .65f); path.lineTo(ox - s, oy + s * .65f); path.close(); c.drawPath(path, p); }
        else { c.drawLine(ox - s * .8f, oy - s * .8f, ox + s * .8f, oy + s * .8f, p); c.drawLine(ox + s * .8f, oy - s * .8f, ox - s * .8f, oy + s * .8f, p); }
        text(c, k.what, k.x, k.y + r * .8f, r * .24f, 0xFFFFFFFF);
    }
    private void icon(Canvas c, Key k, float s, boolean on) {
        float x = k.x, y = k.y - s * .22f;
        int ink = 0xFF141A2E, skin = on ? 0xFFFFFFFF : 0xFFFFE2BD;
        c.save();
        c.translate(x, y);
        if (k.bit == SQUARE) fist(c, s, skin, ink);
        else if (k.bit == TRIANGLE) kick(c, s, skin, ink);
        else if (k.bit == CIRCLE) ki(c, s, on);
        else dodge(c, s, skin, ink);
        c.restore();
    }
    /* a fist coming, seen from the front */
    private void fist(Canvas c, float s, int skin, int ink) {
        line(0xFFFFE27A, .95f, s * .1f);                             /* the air it hits */
        for (int i = 0; i < 7; i++) {
            double a = Math.PI * (1.08 + i * .14);
            float x = (float) Math.cos(a), y = (float) Math.sin(a);
            c.drawLine(x * s * .98f, y * s * .88f, x * s * 1.2f, y * s * 1.1f, p);
        }
        for (int pass = 0; pass < 2; pass++) {
            if (pass == 0) fill(0xFF2F6BD8, 1); else line(ink, 1, s * .1f);
            c.drawRoundRect(-s * .42f, s * .4f, s * .46f, s * .84f, s * .1f, s * .1f, p);          /* the wrist band */
        }
        for (int pass = 0; pass < 2; pass++) {
            if (pass == 0) fill(skin, 1); else line(ink, 1, s * .1f);
            c.drawRoundRect(-s * .76f, -s * .2f, s * .74f, s * .56f, s * .24f, s * .24f, p);       /* the hand */
        }
        for (int i = 0; i < 4; i++)                                  /* the fingers */
            for (int pass = 0; pass < 2; pass++) {
                if (pass == 0) fill(skin, 1); else line(ink, 1, s * .1f);
                float x = -s * .8f + i * s * .4f, y = i == 1 || i == 2 ? -s * .62f : -s * .54f;
                c.drawRoundRect(x, y, x + s * .4f, s * .16f, s * .17f, s * .17f, p);
            }
        for (int pass = 0; pass < 2; pass++) {
            if (pass == 0) fill(skin, 1); else line(ink, 1, s * .1f);
            c.drawRoundRect(-s * .62f, s * .06f, s * .3f, s * .38f, s * .16f, s * .16f, p);        /* the thumb */
        }
    }
    /* somebody kicking, the leg straight out */
    private void kick(Canvas c, float s, int skin, int ink) {
        line(0xFFFFFFFF, .85f, s * .09f);
        path.reset(); path.moveTo(s * .2f, s * .92f); path.quadTo(s * .98f, s * .78f, s * 1.08f, s * .12f);
        c.drawPath(path, p);
        for (int pass = 0; pass < 2; pass++) {
            float w = s * (pass == 0 ? .46f : .28f);
            line(pass == 0 ? ink : skin, 1, w * .8f);                /* the arms */
            path.reset(); path.moveTo(-s * .5f, -s * .2f); path.lineTo(-s * .9f, s * .1f); path.moveTo(-s * .5f, -s * .2f); path.lineTo(-s * .12f, -s * .5f);
            c.drawPath(path, p);
            line(pass == 0 ? ink : 0xFFF2762E, 1, w);                /* the body, the legs */
            path.reset(); path.moveTo(-s * .48f, -s * .18f); path.lineTo(-s * .2f, s * .24f); path.lineTo(s * .52f, -s * .16f);
            path.moveTo(-s * .2f, s * .24f); path.lineTo(-s * .34f, s * .62f);
            c.drawPath(path, p);
        }
        for (int pass = 0; pass < 2; pass++) {
            line(pass == 0 ? ink : 0xFF2F6BD8, 1, s * (pass == 0 ? .5f : .32f));     /* the boots */
            path.reset(); path.moveTo(s * .6f, -s * .21f); path.lineTo(s * .88f, -s * .37f); path.lineTo(s * .84f, -s * .62f);
            path.moveTo(-s * .36f, s * .74f); path.lineTo(-s * .4f, s * .9f); path.lineTo(-s * .16f, s * .92f);
            c.drawPath(path, p);
            fill(pass == 0 ? ink : skin, 1);
            c.drawCircle(-s * .66f, -s * .62f, s * (pass == 0 ? .33f : .25f), p);
        }
    }
    private void ki(Canvas c, float s, boolean on) {
        p.setStyle(Paint.Style.FILL);
        p.setColor(tint(0xFF000000, 1));
        p.setShader(new RadialGradient(0, 0, s * 1.15f, new int[] {tint(0xFFFFFFFF, 1), tint(0xFFBFF4FF, 1), tint(0xFF3CB4FF, .9f), tint(0xFF2468FF, 0)}, new float[] {0, .35f, .68f, 1}, Shader.TileMode.CLAMP));
        c.drawCircle(0, 0, s * 1.15f, p);
        line(0xFFDFF8FF, 1, s * .08f);
        for (int i = 0; i < 8; i++) {
            float a = (float) (i * Math.PI / 4 + (on ? .2 : 0)), q = i % 2 == 0 ? 1.14f : .98f;
            c.drawLine((float) Math.cos(a) * s * .82f, (float) Math.sin(a) * s * .82f, (float) Math.cos(a) * s * q, (float) Math.sin(a) * s * q, p);
        }
    }
    /* somebody leaning out of the way, two pale images of them left behind */
    private void dodge(Canvas c, float s, int skin, int ink) {
        for (int i = 2; i >= 0; i--) {
            float o = -s * .42f * i + s * .3f, a = i == 0 ? 1 : i == 1 ? .5f : .26f;
            int col = i == 0 ? 0xFFF2762E : 0xFF9CC8FF;
            for (int pass = i == 0 ? 0 : 1; pass < 2; pass++) {
                line(pass == 0 ? ink : col, a, s * (pass == 0 ? .42f : .26f));
                path.reset();
                path.moveTo(o + s * .3f, -s * .22f); path.quadTo(o + s * .05f, s * .02f, o - s * .02f, s * .3f);      /* the body */
                path.lineTo(o + s * .3f, s * .56f); path.lineTo(o + s * .16f, s * .9f);
                path.moveTo(o - s * .02f, s * .3f); path.lineTo(o - s * .3f, s * .6f); path.lineTo(o - s * .56f, s * .84f);
                path.moveTo(o + s * .26f, -s * .14f); path.lineTo(o + s * .6f, s * .06f);
                c.drawPath(path, p);
                fill(pass == 0 ? ink : i == 0 ? skin : col, a);
                c.drawCircle(o + s * .5f, -s * .56f, s * (pass == 0 ? .31f : .23f), p);
            }
        }
    }
    private void stick(Canvas c) {
        p.setStyle(Paint.Style.FILL);
        p.setColor(tint(0xFF000000, 1));
        p.setShader(new RadialGradient(sx, sy, cr * 1.1f, tint(0xFF2B3D66, .5f), tint(0xFF0A1024, .6f), Shader.TileMode.CLAMP));
        c.drawCircle(sx, sy, cr, p);
        line(0xFFFFC43D, .9f, cr * .035f);
        c.drawCircle(sx, sy, cr, p);
        for (int i = 0; i < 4; i++) {
            int bit = new int[] {UP, RIGHT, DOWN, LEFT}[i];
            c.save();
            c.rotate(90 * i, sx, sy);
            path.reset();
            path.moveTo(sx, sy - cr * .86f); path.lineTo(sx + cr * .15f, sy - cr * .64f); path.lineTo(sx - cr * .15f, sy - cr * .64f); path.close();
            fill((held & bit) != 0 ? 0xFFFFFFFF : 0xFFFFC43D, (held & bit) != 0 ? 1 : .75f);
            c.drawPath(path, p);
            c.restore();
        }
        /* the knob: a four-star ball */
        float k = cr * .42f, x = sx + dx * .62f, y = sy + dy * .62f;
        p.setStyle(Paint.Style.FILL);
        p.setColor(tint(0xFF000000, 1));
        p.setShader(new RadialGradient(x - k * .35f, y - k * .4f, k * 1.5f, new int[] {tint(0xFFFFF3C4, 1), tint(0xFFFFB52E, 1), tint(0xFFD9620C, 1)}, new float[] {0, .45f, 1}, Shader.TileMode.CLAMP));
        c.drawCircle(x, y, k, p);
        line(0xFF7A3204, .9f, k * .06f);
        c.drawCircle(x, y, k, p);
        fill(0xFFC81E1E, 1);
        for (int i = 0; i < 4; i++) star(c, x + (i % 2 == 0 ? -.26f : .26f) * k, y + (i < 2 ? -.24f : .28f) * k, k * .21f);
    }
    private void star(Canvas c, float x, float y, float r) {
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
