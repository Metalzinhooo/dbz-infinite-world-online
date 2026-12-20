package io.github.metalzinhooo.infiniteworld;

import android.graphics.Canvas;
import android.graphics.Paint;
import android.view.Gravity;
import android.view.View;
import android.widget.FrameLayout;
import android.widget.LinearLayout;
import android.widget.TextView;

/** Moves the buttons: over the game itself, or over the picture's outline from the launcher. */
final class Editor extends FrameLayout {
    private final Pad pad;
    private final Look k;
    private final LinearLayout panel;
    private final TextView name, size, hide;

    Editor(MainActivity a, Pad pad, boolean alone, Runnable done) {
        super(a);
        this.pad = pad;
        k = new Look(a);
        if (alone) addView(new Outline(a), Look.whole());
        addView(pad, Look.whole());
        panel = k.box(false);
        panel.setBackground(Look.shape(0xF2131A38, k.px(16), 0xFF3A488A, k.px(1)));
        panel.setPadding(k.px(16), k.px(12), k.px(16), k.px(14));
        name = k.text("", 16, Look.TEXT, true);
        name.setGravity(Gravity.CENTER);
        panel.addView(name, k.at(-1, -2, 0, 0, 0));
        LinearLayout r = k.box(true);
        r.addView(k.button("\u2212", false, () -> { pad.grow(-.1f); tell(); }), k.at(k.px(52), k.px(44), 0, 0, 0));
        size = k.text("", 14, Look.DIM, true);
        size.setGravity(Gravity.CENTER);
        r.addView(size, k.at(k.px(62), -2, 0, 0, 0));
        r.addView(k.button("+", false, () -> { pad.grow(.1f); tell(); }), k.at(k.px(52), k.px(44), 0, 0, 0));
        hide = k.button("Esconder", false, () -> { pad.hideIt(); tell(); });
        r.addView(hide, k.at(0, k.px(44), 1, 10, 0));
        panel.addView(r, k.at(-1, -2, 0, 0, 8));
        LinearLayout e = k.box(true);
        e.addView(k.button("Restaurar", false, () -> { pad.reset(); tell(); }), k.at(0, k.px(44), 1, 0, 0));
        e.addView(k.button("Cancelar", false, () -> { pad.load(); done.run(); }), k.at(0, k.px(44), 1, 8, 0));
        e.addView(k.button("Salvar", true, () -> { pad.save(); done.run(); }), k.at(0, k.px(44), 1, 8, 0));
        for (int i = 0; i < 3; i++) e.getChildAt(i).setPadding(0, 0, 0, 0);
        panel.addView(e, k.at(-1, -2, 0, 0, 10));
        addView(panel, place(Gravity.CENTER_VERTICAL));
        pad.edit(new Pad.Edit() {
            @Override public void picked() { tell(); }
            @Override public void moving(boolean on) { 
                panel.setAlpha(on ? .12f : 1);
                if (!on) panel.setLayoutParams(place(pad.low() ? Gravity.TOP : Gravity.BOTTOM));      /* never over the button */
            }
        });
        tell();
    }
    private FrameLayout.LayoutParams place(int side) {
        FrameLayout.LayoutParams p = new FrameLayout.LayoutParams(k.px(350), -2, Gravity.CENTER_HORIZONTAL | side);
        p.setMargins(0, k.px(12), 0, k.px(12));
        return p;
    }
    /** gives the buttons back to the game */
    void end() { pad.edit(null); removeView(pad); }
    private void tell() {
        String n = pad.picked();
        name.setText(n == null ? "Toque num bot\u00e3o e arraste" : n);
        size.setText(n == null ? "\u2014" : pad.percent() + "%");
        hide.setText(n != null && pad.hidden() ? "Mostrar" : "Esconder");
    }
    private static final class Outline extends View {
        private final Paint p = new Paint(Paint.ANTI_ALIAS_FLAG);
        Outline(android.content.Context c) { super(c); setBackgroundColor(0xFF05070F); }
        @Override protected void onDraw(Canvas c) {
            float w = getWidth(), h = getHeight(), v = Math.min(w, h * 16 / 9), l = (w - v) / 2;
            p.setStyle(Paint.Style.FILL);
            p.setColor(0xFF18224A);
            c.drawRect(l, 0, l + v, h, p);
            p.setColor(0xFF111938);
            c.drawRect(l, h * .72f, l + v, h, p);
            p.setColor(0xFF2E3C78);                    /* (where the bars of a fight are) */
            c.drawRoundRect(l + v * .04f, h * .06f, l + v * .42f, h * .12f, h * .02f, h * .02f, p);
            c.drawRoundRect(l + v * .58f, h * .06f, l + v * .96f, h * .12f, h * .02f, h * .02f, p);
            c.drawCircle(w / 2, h * .1f, h * .06f, p);
        }
    }
}
