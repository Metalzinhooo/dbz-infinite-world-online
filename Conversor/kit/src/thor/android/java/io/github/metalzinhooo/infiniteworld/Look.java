package io.github.metalzinhooo.infiniteworld;

import android.content.Context;
import android.content.res.ColorStateList;
import android.graphics.Canvas;
import android.graphics.LinearGradient;
import android.graphics.Paint;
import android.graphics.Path;
import android.graphics.Shader;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.graphics.drawable.RippleDrawable;
import android.view.Gravity;
import android.view.View;
import android.widget.FrameLayout;
import android.widget.LinearLayout;
import android.widget.TextView;

/** The launcher's look (the PC one's: launcher.py) and the few pieces its pages are made of. */
final class Look {
    static final int BACK = 0xFF1E2C3E, BACK2 = 0xFF141E2C, SIDE = 0xFF0D141E, CARD = 0xFF24354C, LOW = 0xFF172231, CELL = 0xFF111A26, EDGE = 0xFF4A5C7A, TEXT = 0xFFFFFFFF,
        SOFT = 0xFFCFDAEC, DIM = 0xFFA3B4CE, MUTED = 0xFF7E92B2, FRAME = 0xFFEC5C14, HOT = 0xFFFFCE3C, INK = 0xFF2A1400, GREEN = 0xFF6BE57A, RED = 0xFFFF8478;
    static final int[] BLUE = {0xFF1A76EC, 0xFF084AB0}, GOLD = {0xFFFFE07A, 0xFFF2900A}, GREY = {0xFF3A4A64, 0xFF28364C}, HEAD = {0xFF2F4666, 0xFF1B2A3F}, PANEL = {CARD, LOW};
    final Context c;
    final float k;
    Look(Context c) { this.c = c; k = c.getResources().getDisplayMetrics().density; }
    int px(float dp) { return Math.round(dp * k); }

    static GradientDrawable shape(int color, float r, int edge, int w) {
        GradientDrawable d = new GradientDrawable();
        d.setColor(color);
        d.setCornerRadius(r);
        if (w > 0) d.setStroke(w, edge);
        return d;
    }
    TextView text(String t, float size, int color, boolean bold) {
        TextView v = new TextView(c);
        v.setText(t);
        v.setTextSize(size);
        v.setTextColor(color);
        v.setTypeface(Typeface.create(bold ? "sans-serif-medium" : "sans-serif", Typeface.NORMAL));
        return v;
    }
    /** a page's name, a card's: the PC launcher's fat yellow or white letters with a dark line around */
    TextView title(String t, float size, int color) {
        TextView v = text(t, size, color, true);
        v.setTypeface(Typeface.create("sans-serif-black", Typeface.NORMAL));
        v.setShadowLayer(px(1.6f), 0, px(1), 0xFF0D141E);
        return v;
    }
    static GradientDrawable shape(int[] colors, float r, int edge, int w) {
        GradientDrawable d = new GradientDrawable(GradientDrawable.Orientation.TOP_BOTTOM, colors);
        d.setCornerRadius(r);
        if (w > 0) d.setStroke(w, edge);
        return d;
    }
    /** main: the page's one golden button */
    TextView button(String t, boolean main, Runnable go) {
        TextView v = text(t, 14, main ? INK : TEXT, true);
        if (main) v.setTypeface(Typeface.create("sans-serif-black", Typeface.NORMAL));
        v.setGravity(Gravity.CENTER);
        v.setPadding(px(18), 0, px(18), 0);
        v.setMinHeight(px(44));
        v.setBackground(new RippleDrawable(ColorStateList.valueOf(0x40FFFFFF), shape(main ? GOLD : GREY, px(10), main ? 0xFFFFF0B0 : EDGE, px(1.5f)), null));
        v.setFocusable(true);
        v.setOnClickListener(x -> go.run());
        return v;
    }
    LinearLayout box(boolean across) {
        LinearLayout l = new LinearLayout(c);
        l.setOrientation(across ? LinearLayout.HORIZONTAL : LinearLayout.VERTICAL);
        if (across) l.setGravity(Gravity.CENTER_VERTICAL);
        return l;
    }
    LinearLayout.LayoutParams at(int w, int h, float weight, int left, int top) {
        LinearLayout.LayoutParams p = new LinearLayout.LayoutParams(w, h, weight);
        p.setMargins(px(left), px(top), 0, 0);
        return p;
    }
    /** a title, what it means, and what changes it, at the right */
    View row(String title, String what, View control) { return row(title, what, control, false); }
    /** under: what changes it is too wide for the right side of a small phone */
    View row(String title, String what, View control, boolean under) {
        LinearLayout l = box(true), t = box(false);
        l.setBackground(shape(CELL, px(7), 0, 0));
        l.setPadding(px(12), px(8), px(12), px(8));
        l.setMinimumHeight(px(58));
        l.addView(new Art(c, Art.ONE, 0), at(px(22), px(22), 0, 0, 0));
        t.addView(text(title, 15, TEXT, true));
        t.addView(text(what, 12.5f, DIM, false), at(-1, -2, 0, 0, 2));
        l.addView(t, at(0, -2, 1, 11, 0));
        if (under) t.addView(control, at(-2, -2, 0, 0, 7));
        else if (control != null) l.addView(control, at(-2, -2, 0, 14, 0));
        return l;
    }
    interface Pick { void at(int i); }
    View choice(String[] names, int now, Pick go) {
        LinearLayout l = box(true);
        l.setBackground(shape(SIDE, px(10), EDGE, px(1.5f)));
        l.setPadding(px(3), px(3), px(3), px(3));
        TextView[] all = new TextView[names.length];
        for (int i = 0; i < names.length; i++) {
            final int n = i;
            TextView v = all[i] = text(names[i], 13, DIM, true);
            v.setGravity(Gravity.CENTER);
            v.setPadding(px(11), 0, px(11), 0);
            v.setMinHeight(px(38));
            v.setFocusable(true);
            v.setOnClickListener(x -> { mark(all, n); go.at(n); });
            l.addView(v, at(-2, -2, 0, 0, 0));
        }
        mark(all, now);
        return l;
    }
    private void mark(TextView[] all, int now) {
        for (int i = 0; i < all.length; i++) {
            all[i].setTextColor(i == now ? TEXT : DIM);
            all[i].setBackground(i == now ? shape(BLUE, px(7), HOT, px(1.5f)) : shape(0, px(7), 0, 0));
            all[i].setSelected(i == now);
        }
    }
    interface Flip { void to(boolean on); }
    View toggle(boolean on, Flip go) { return choice(new String[] {"N\u00e3o", "Sim"}, on ? 1 : 0, i -> go.to(i == 1)); }
    /** rows in a card, each one a dark cell */
    View card(View... rows) {
        LinearLayout l = box(false);
        l.setBackground(shape(PANEL, px(13), EDGE, px(2)));
        l.setPadding(px(7), px(7), px(7), px(7));
        for (int i = 0; i < rows.length; i++) l.addView(rows[i], at(-1, -2, 0, 0, i > 0 ? 5 : 0));
        return l;
    }
    /** what every page starts with: its name, what it is for and, at the right, something of its own */
    LinearLayout head(String title, String what, int color, View right) {
        LinearLayout l = box(true), t = box(false);
        l.setBackground(shape(HEAD, px(13), EDGE, px(2)));
        l.setPadding(px(16), px(8), px(12), px(9));
        t.addView(title(title, 21, HOT));
        t.addView(text(what, 13, color, false));
        l.addView(t, at(0, -2, 1, 0, 0));
        if (right != null) l.addView(right, at(-2, -2, 0, 12, 0));
        return l;
    }
    /** the seven dragon balls, in a line */
    View seven(float size) {
        LinearLayout l = box(true);
        for (int i = 0; i < 7; i++) l.addView(new Art(c, Art.ONE + i, 0), at(px(size), px(size), 0, i > 0 ? 3 : 0, 0));
        return l;
    }

    /** the window's orange frame, with the bar's light and its stripes */
    static final class Frame extends View {
        private final float k, bar;
        private final Paint p = new Paint(Paint.ANTI_ALIAS_FLAG);
        private final Path q = new Path();
        Frame(Look l, float bar) { super(l.c); k = l.k; this.bar = bar * l.k; }
        @Override protected void onDraw(Canvas c) {
            float w = getWidth(), h = getHeight();
            p.setStyle(Paint.Style.FILL);
            p.setColor(0xFF000000);
            p.setShader(new LinearGradient(0, bar, 0, h, FRAME, 0xFFB03C08, Shader.TileMode.CLAMP));
            c.drawRect(0, bar, w, h, p);
            p.setShader(new LinearGradient(0, 0, 0, bar, 0xFFFF9A48, 0xFFF0681C, Shader.TileMode.CLAMP));
            c.drawRect(0, 0, w, bar, p);
            p.setShader(null);
            p.setColor(0x4DFFC890);
            for (int i = 0; i < 9; i++) {
                float x = w * .42f + i * 34 * k, t = (i % 3 == 0 ? 16 : 7) * k, d = bar * .5f;
                q.reset(); q.moveTo(x + d, 0); q.lineTo(x + d + t, 0); q.lineTo(x + t, bar); q.lineTo(x, bar); q.close();
                c.drawPath(q, p);
            }
            p.setColor(0xFFFFC890);
            c.drawRect(0, 0, w, 1.5f * k, p);
        }
    }

    /** the pictures of the side bar and the first page's ball */
    static final class Art extends View {
        static final int BALL = 0, PLAY = 1, PAD = 2, SCREEN = 3, FILES = 4, ONE = 11;       /* ONE + n: the ball of n + 1 stars */
        private final int what;
        private int color;
        private final Paint p = new Paint(Paint.ANTI_ALIAS_FLAG);
        private final Path q = new Path();
        Art(Context c, int what, int color) { super(c); this.what = what; this.color = color; }
        void tint(int c) { color = c; invalidate(); }
        @Override protected void onDraw(Canvas c) {
            float w = getWidth(), h = getHeight(), x = w / 2, y = h / 2, s = Math.min(w, h) / 2;
            if (what == BALL) { Pad.ball(c, p, q, x, y, s * .97f, 1, 4); return; }
            if (what >= ONE) { Pad.ball(c, p, q, x, y, s * .97f, 1, what - ONE + 1); return; }
            p.setShader(null);
            p.setColor(color);
            p.setStyle(Paint.Style.STROKE);
            p.setStrokeWidth(s * .17f);
            p.setStrokeJoin(Paint.Join.ROUND);
            p.setStrokeCap(Paint.Cap.ROUND);
            if (what == PLAY) {
                p.setStyle(Paint.Style.FILL_AND_STROKE);
                q.reset(); q.moveTo(x - s * .42f, y - s * .62f); q.lineTo(x + s * .66f, y); q.lineTo(x - s * .42f, y + s * .62f); q.close();
                c.drawPath(q, p);
            } else if (what == PAD) {
                c.drawRoundRect(x - s * .88f, y - s * .5f, x + s * .88f, y + s * .5f, s * .5f, s * .5f, p);
                c.drawLine(x - s * .6f, y, x - s * .2f, y, p);
                c.drawLine(x - s * .4f, y - s * .2f, x - s * .4f, y + s * .2f, p);
                p.setStyle(Paint.Style.FILL);
                c.drawCircle(x + s * .28f, y + s * .13f, s * .12f, p);
                c.drawCircle(x + s * .56f, y - s * .13f, s * .12f, p);
            } else if (what == SCREEN) {
                c.drawRoundRect(x - s * .84f, y - s * .62f, x + s * .84f, y + s * .38f, s * .14f, s * .14f, p);
                c.drawLine(x - s * .36f, y + s * .74f, x + s * .36f, y + s * .74f, p);
            } else {
                q.reset(); q.moveTo(x - s * .8f, y - s * .5f); q.lineTo(x - s * .2f, y - s * .5f); q.lineTo(x, y - s * .25f); q.lineTo(x + s * .8f, y - s * .25f);
                q.lineTo(x + s * .8f, y + s * .6f); q.lineTo(x - s * .8f, y + s * .6f); q.close();
                c.drawPath(q, p);
            }
        }
    }
    /** the seven balls light up, and the bar under them */
    static final class Bar extends View {
        private final Look k;
        private final Paint p = new Paint(Paint.ANTI_ALIAS_FLAG);
        private final Path q = new Path();
        private float now;
        Bar(Look k) { super(k.c); this.k = k; }
        void to(float f) { now = f; invalidate(); }
        @Override protected void onDraw(Canvas c) {
            float w = getWidth(), h = getHeight(), step = Math.min(w / 7, k.px(54)), r = step * .42f, y = r + k.px(2), t = k.px(5), b = h - k.px(27);
            for (int i = 0; i < 7; i++) {
                float x = w / 2 + (i - 3) * step, on = Math.max(0, Math.min(1, now * 7 - i));
                Pad.ball(c, p, q, x, y, r, 1, i + 1);
                p.setShader(null);
                p.setStyle(Paint.Style.FILL);
                p.setColor((int) (205 * (1 - on)) << 24 | 0x111A26);
                c.drawCircle(x, y, r * 1.06f, p);
            }
            if (h < k.px(70)) return;        /* (only the balls) */
            p.setColor(0xFF24354C);
            c.drawRoundRect(0, b - t, w, b + t, t, t, p);
            if (now > 0) {
                p.setColor(0xFF000000);
                p.setShader(new LinearGradient(0, b - t, 0, b + t, GOLD[0], GOLD[1], Shader.TileMode.CLAMP));
                c.drawRoundRect(0, b - t, Math.max(2 * t, w * now), b + t, t, t, p);
                p.setShader(null);
            }
            p.setColor(HOT);
            p.setTextSize(k.px(14));
            p.setTextAlign(Paint.Align.CENTER);
            c.drawText(Math.round(now * 100) + "%", w / 2, h - k.px(1), p);
        }
    }
    static FrameLayout.LayoutParams whole() { return new FrameLayout.LayoutParams(-1, -1); }
}
