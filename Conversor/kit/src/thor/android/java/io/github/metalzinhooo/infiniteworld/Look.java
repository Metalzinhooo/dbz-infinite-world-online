package io.github.metalzinhooo.infiniteworld;

import android.content.Context;
import android.content.res.ColorStateList;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.Path;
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
    static final int BACK = 0xFF0A0F24, SIDE = 0xFF070A19, CARD = 0xFF131A38, EDGE = 0xFF26315E, TEXT = 0xFFFFFFFF, DIM = 0xFFB4BFE6, MUTED = 0xFF7F8CC2,
        HOT = 0xFFFFA62B, HOT2 = 0xFFF28C13, INK = 0xFF1B1204, GREEN = 0xFF3BDD93, RED = 0xFFFF7A85;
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
    /** main: the page's one orange button */
    TextView button(String t, boolean main, Runnable go) {
        TextView v = text(t, 14, main ? INK : TEXT, true);
        v.setGravity(Gravity.CENTER);
        v.setPadding(px(18), 0, px(18), 0);
        v.setMinHeight(px(44));
        dress(v, main ? HOT : 0xFF1C2550, main ? HOT : 0xFF3A488A, go);
        return v;
    }
    void dress(View v, int color, int edge, Runnable go) {
        v.setBackground(new RippleDrawable(ColorStateList.valueOf(0x40FFFFFF), shape(color, px(11), edge, px(1)), null));
        v.setFocusable(true);
        v.setOnClickListener(x -> go.run());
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
    View row(String title, String what, View control) {
        LinearLayout l = box(true), t = box(false);
        l.setPadding(px(18), px(9), px(14), px(9));
        l.setMinimumHeight(px(62));
        t.addView(text(title, 15, TEXT, true));
        t.addView(text(what, 12.5f, DIM, false), at(-1, -2, 0, 0, 2));
        l.addView(t, at(0, -2, 1, 0, 0));
        if (control != null) l.addView(control, at(-2, -2, 0, 14, 0));
        return l;
    }
    interface Pick { void at(int i); }
    View choice(String[] names, int now, Pick go) {
        LinearLayout l = box(true);
        l.setBackground(shape(BACK, px(11), EDGE, px(1)));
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
            all[i].setTextColor(i == now ? INK : DIM);
            all[i].setBackground(i == now ? shape(HOT, px(8), 0, 0) : shape(0, px(8), 0, 0));
            all[i].setSelected(i == now);
        }
    }
    interface Flip { void to(boolean on); }
    View toggle(boolean on, Flip go) { return choice(new String[] {"N\u00e3o", "Sim"}, on ? 1 : 0, i -> go.to(i == 1)); }
    /** rows in a card, a line between them */
    View card(View... rows) {
        LinearLayout l = box(false);
        l.setBackground(shape(CARD, px(16), EDGE, px(1)));
        l.setPadding(0, px(4), 0, px(4));
        for (int i = 0; i < rows.length; i++) {
            if (i > 0) {
                View r = new View(c);
                r.setBackgroundColor(0xFF222C57);
                LinearLayout.LayoutParams p = new LinearLayout.LayoutParams(-1, Math.max(1, px(1)));
                p.setMargins(px(18), 0, px(18), 0);
                l.addView(r, p);
            }
            l.addView(rows[i], at(-1, -2, 0, 0, 0));
        }
        return l;
    }

    /** the pictures of the side bar and the first page's ball */
    static final class Art extends View {
        static final int BALL = 0, PLAY = 1, PAD = 2, SCREEN = 3, FILES = 4;
        private final int what;
        private int color;
        private final Paint p = new Paint(Paint.ANTI_ALIAS_FLAG);
        private final Path q = new Path();
        Art(Context c, int what, int color) { super(c); this.what = what; this.color = color; }
        void tint(int c) { color = c; invalidate(); }
        @Override protected void onDraw(Canvas c) {
            float w = getWidth(), h = getHeight(), x = w / 2, y = h / 2, s = Math.min(w, h) / 2;
            if (what == BALL) { Pad.ball(c, p, q, x, y, s * .97f, 1); return; }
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
    static FrameLayout.LayoutParams whole() { return new FrameLayout.LayoutParams(-1, -1); }
}
