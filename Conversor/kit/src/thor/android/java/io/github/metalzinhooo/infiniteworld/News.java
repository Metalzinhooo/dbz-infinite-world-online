package io.github.metalzinhooo.infiniteworld;

import android.view.Gravity;
import android.view.View;
import android.widget.FrameLayout;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;

/** The window of a new version, over the page darkened: the PC launcher's (UpdateWindow in launcher.py), for a phone held either way. */
final class News extends FrameLayout {
    static final int OFFER = 0, DOWN = 1, READY = 2, WRONG = 3;
    /** main: the golden button; other: the one beside it; hide: the X, or Back */
    interface Host { void main(int state); void other(int state); void hide(); }
    private static final String[] TITLE = {"Nova vers\u00e3o dispon\u00edvel", "Baixando a atualiza\u00e7\u00e3o", "Tudo pronto", "A atualiza\u00e7\u00e3o parou"},
        MAIN = {"ATUALIZAR AGORA", "Esconder", "INSTALAR AGORA", "TENTAR DE NOVO"}, OTHER = {"Agora n\u00e3o", "Cancelar", "Depois", "Abrir a p\u00e1gina"};
    private static final int[] COLOR = {Look.HOT, Look.HOT, Look.GREEN, Look.RED};
    private final Look k;
    private final Update.Info up;
    private final String mine;
    private final Host host;
    private int state;
    private String why = "", main;
    private boolean wide;
    private Look.Bar bar;
    private TextView line;

    News(Look k, Update.Info up, String mine, Host host) {
        super(k.c);
        this.k = k;
        this.up = up;
        this.mine = mine;
        this.host = host;
        setBackgroundColor(0xB405080D);
        setClickable(true);
        setPadding(k.px(12), k.px(12), k.px(12), k.px(12));
        android.util.DisplayMetrics d = k.c.getResources().getDisplayMetrics();
        wide = d.widthPixels > d.heightPixels;
        to(OFFER, "");
    }
    int state() { return state; }
    void to(int state, String why) { to(state, why, MAIN[state]); }
    void to(int state, String why, String main) {
        this.state = state;
        this.why = why;
        this.main = main;
        draw();
    }
    void progress(long got, String text) {
        if (state != DOWN) return;
        bar.to(up.size > 0 ? (float) got / up.size : 0);
        line.setText(text);
    }
    @Override protected void onSizeChanged(int w, int h, int a, int b) {
        super.onSizeChanged(w, h, a, b);
        if (w > h != wide) { wide = w > h; post(this::draw); }
    }
    private TextView pill(String t, boolean gold) {
        TextView v = k.text(t, 17, gold ? Look.INK : Look.DIM, true);
        v.setBackground(gold ? Look.shape(Look.GOLD, k.px(9), 0xFFFFF0B0, k.px(1.5f)) : Look.shape(Look.CELL, k.px(9), Look.EDGE, k.px(1.5f)));
        v.setPadding(k.px(14), k.px(3), k.px(14), k.px(4));
        return v;
    }
    private void draw() {
        removeAllViews();
        LinearLayout all = k.box(false), top = k.box(true), in = k.box(false), mid = k.box(wide), left = k.box(false), card = k.box(false), foot = k.box(true);
        all.setBackground(Look.shape(new int[] {0xFFFF9A48, 0xFFEC5C14}, k.px(13), 0xFF4A1602, k.px(1)));
        all.setPadding(k.px(5), 0, k.px(5), k.px(5));
        all.setClickable(true);
        top.setPadding(k.px(8), 0, k.px(2), 0);
        top.addView(new Look.Art(k.c, Look.Art.BALL, 0), k.at(k.px(26), k.px(26), 0, 0, 0));
        top.addView(k.title("ATUALIZA\u00c7\u00c3O", 16, Look.TEXT), k.at(0, -2, 1, 8, 0));
        TextView x = k.text("\u2715", 15, Look.TEXT, true);
        x.setGravity(Gravity.CENTER);
        x.setBackground(Look.shape(new int[] {0xFFD8323A, 0xFF9A1420}, k.px(8), 0xFF4A0A08, k.px(1)));
        x.setContentDescription("Fechar");
        x.setFocusable(true);
        x.setOnClickListener(v -> host.hide());
        top.addView(x, k.at(k.px(40), k.px(32), 0, 0, 0));
        in.setBackground(Look.shape(new int[] {Look.BACK, Look.BACK2}, k.px(11), 0xFF60220A, k.px(2)));
        in.setPadding(k.px(14), k.px(10), k.px(14), k.px(12));

        TextView t = k.title(TITLE[state], 21, COLOR[state]);
        t.setGravity(Gravity.CENTER);
        left.addView(t, k.at(-1, -2, 0, 0, 0));
        LinearLayout ver = k.box(true);
        ver.setGravity(Gravity.CENTER);
        ver.addView(pill(mine, false));
        ver.addView(new Look.Art(k.c, Look.Art.PLAY, 0xFFFF9A3C), k.at(k.px(15), k.px(15), 0, 12, 0));
        ver.addView(pill(up.v, true), k.at(-2, -2, 0, 12, 0));
        left.addView(ver, k.at(-1, -2, 0, 0, 7));
        LinearLayout balls = k.box(false);
        balls.setBackground(Look.shape(Look.SIDE, k.px(11), Look.EDGE, k.px(1.5f)));
        balls.setPadding(k.px(10), k.px(10), k.px(10), k.px(8));
        balls.addView(bar = new Look.Bar(k), k.at(-1, k.px(state == DOWN || state == READY ? 92 : 48), 0, 0, 0));
        bar.to(state == READY ? 1 : 0);
        left.addView(balls, k.at(-1, -2, 0, 0, 10));

        card.setBackground(Look.shape(Look.PANEL, k.px(11), Look.EDGE, k.px(1.5f)));
        card.setPadding(k.px(14), k.px(10), k.px(14), k.px(12));
        if (state == DOWN) {
            card.addView(line = k.text("Conectando\u2026", 15, Look.TEXT, true));
            card.addView(k.text("Quando terminar, o Android pergunta se pode atualizar. Se a internet cair, continua de onde parou.", 13.5f, Look.DIM, false), k.at(-1, -2, 0, 0, 6));
        } else if (state == READY) {
            card.addView(k.text("BAIXADA E CONFERIDA", 12.5f, Look.GREEN, true));
            card.addView(k.text("O Android vai perguntar: toque em Atualizar e, no fim, em Abrir.", 15, Look.TEXT, true), k.at(-1, -2, 0, 0, 4));
            card.addView(k.text("Ao abrir, o jogo \u00e9 feito de novo sozinho, a partir do seu .iso.", 13.5f, Look.DIM, false), k.at(-1, -2, 0, 0, 6));
        } else if (state == WRONG) {
            card.addView(k.text("O QUE ACONTECEU", 12.5f, Look.RED, true));
            card.addView(k.text(why, 15, Look.TEXT, true), k.at(-1, -2, 0, 0, 4));
            card.addView(k.text("A vers\u00e3o que voc\u00ea tem continua funcionando.", 13.5f, Look.DIM, false), k.at(-1, -2, 0, 0, 6));
        } else {
            LinearLayout h = k.box(true);
            h.addView(k.text("O QUE MUDA", 12.5f, Look.HOT, true), k.at(0, -2, 1, 0, 0));
            if (up.size > 0) h.addView(k.text(Update.size(up.size), 12, Look.DIM, false));
            card.addView(h);
            if (!up.title.isEmpty()) card.addView(k.text(big(up.title), 15, Look.TEXT, true), k.at(-1, -2, 0, 0, 4));
            for (String i : up.items) {
                LinearLayout r = k.box(true);
                View dot = new View(k.c);
                dot.setBackground(Look.shape(0xFFFF9A3C, k.px(3), 0, 0));
                r.addView(dot, k.at(k.px(6), k.px(6), 0, 2, 0));
                r.addView(k.text(big(i), 14, Look.SOFT, false), k.at(0, -2, 1, 10, 0));
                card.addView(r, k.at(-1, -2, 0, 0, 6));
            }
            if (up.title.isEmpty() && up.items.isEmpty()) card.addView(k.text("Quem est\u00e1 numa vers\u00e3o mais antiga n\u00e3o joga online.", 14, Look.SOFT, false), k.at(-1, -2, 0, 0, 5));
        }
        mid.addView(left, wide ? k.at(0, -2, 1, 0, 0) : k.at(-1, -2, 0, 0, 0));
        mid.addView(card, wide ? k.at(0, -2, 1, 12, 0) : k.at(-1, -2, 0, 0, 10));
        ScrollView s = new ScrollView(k.c);
        s.setVerticalScrollBarEnabled(false);
        s.addView(mid);
        TextView safe = k.text("Saves, conta, .iso e configura\u00e7\u00f5es continuam como est\u00e3o.", 12.5f, state == WRONG ? Look.DIM : Look.GREEN, false);
        safe.setGravity(Gravity.CENTER);
        TextView go = k.button(main, state != DOWN, () -> host.main(state)), no = k.button(OTHER[state], false, () -> host.other(state));
        go.setPadding(k.px(6), 0, k.px(6), 0);
        no.setPadding(k.px(6), 0, k.px(6), 0);
        foot.addView(go, k.at(0, k.px(48), 3, 0, 0));
        foot.addView(no, k.at(0, k.px(48), 2, 9, 0));
        in.addView(s, k.at(-1, -2, 1, 0, 0));
        in.addView(safe, k.at(-1, -2, 0, 0, 8));
        in.addView(foot, k.at(-1, -2, 0, 0, 8));
        all.addView(top, k.at(-1, k.px(40), 0, 0, 0));
        all.addView(in, k.at(-1, -2, 1, 0, 0));
        android.util.DisplayMetrics d = k.c.getResources().getDisplayMetrics();
        addView(all, new FrameLayout.LayoutParams(Math.min(d.widthPixels - k.px(24), k.px(wide ? 700 : 440)), -2, Gravity.CENTER));
        go.requestFocus();
    }
    private static String big(String t) { return t.isEmpty() ? t : Character.toUpperCase(t.charAt(0)) + t.substring(1); }
}