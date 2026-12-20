package io.github.metalzinhooo.infiniteworld;

import android.content.SharedPreferences;
import android.view.Gravity;
import android.view.View;
import android.widget.FrameLayout;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;
import java.io.File;

/** The launcher, before the game: the same pages as the PC's, for a finger. A new option is one more row() in its page;
 *  the game's own are read and written by Options. */
final class Home extends FrameLayout {
    private static final String[] NAMES = {"Jogar", "Controles", "V\u00eddeo", "Arquivos"};
    private static final int[] ICONS = {Look.Art.PLAY, Look.Art.PAD, Look.Art.SCREEN, Look.Art.FILES};
    private final MainActivity a;
    private final Look k;
    private final SharedPreferences p;
    private final FrameLayout page;
    private final LinearLayout[] tabs = new LinearLayout[NAMES.length];
    private int now = -1;
    private String trouble;
    private TextView server, players;

    Home(MainActivity a) {
        super(a);
        this.a = a;
        k = new Look(a);
        p = a.prefs();
        setBackgroundColor(Look.BACK);
        LinearLayout all = k.box(true), side = k.box(false);
        side.setBackgroundColor(Look.SIDE);
        side.setGravity(Gravity.CENTER_HORIZONTAL);
        side.setPadding(k.px(6), k.px(12), k.px(6), k.px(8));
        side.addView(new Look.Art(a, Look.Art.BALL, 0), k.at(k.px(44), k.px(44), 0, 0, 0));
        for (int i = 0; i < NAMES.length; i++) {
            final int n = i;
            LinearLayout t = tabs[i] = k.box(false);
            t.setGravity(Gravity.CENTER);
            t.addView(new Look.Art(a, ICONS[i], Look.DIM), k.at(k.px(22), k.px(22), 0, 0, 0));
            t.addView(k.text(NAMES[i], 11.5f, Look.DIM, true), k.at(-2, -2, 0, 0, 3));
            t.setContentDescription(NAMES[i]);
            t.setOnClickListener(v -> show(n));
            side.addView(t, k.at(k.px(76), 0, 1, 0, 6));
        }
        page = new FrameLayout(a);
        all.addView(side, k.at(k.px(88), -1, 0, 0, 0));
        all.addView(page, k.at(0, -1, 1, 0, 0));
        addView(all, Look.whole());
        show(0);
    }
    /** what went wrong with the disc, said on the first page */
    void say(String t) { trouble = t; show(0); }
    void show(int n) {
        now = n;
        for (int i = 0; i < tabs.length; i++) {
            boolean on = i == n;
            tabs[i].setBackground(on ? Look.shape(0xFF1B2450, k.px(12), 0xFF34427F, k.px(1)) : Look.shape(0, k.px(12), 0, 0));
            ((Look.Art) tabs[i].getChildAt(0)).tint(on ? Look.HOT : Look.DIM);
            ((TextView) tabs[i].getChildAt(1)).setTextColor(on ? Look.TEXT : Look.DIM);
        }
        page.removeAllViews();
        server = players = null;
        page.addView(n == 0 ? first() : scroll(n == 1 ? controls() : n == 2 ? video() : files()), Look.whole());
    }
    private View scroll(View v) {
        ScrollView s = new ScrollView(a);
        s.setVerticalScrollBarEnabled(false);
        s.addView(v);
        return s;
    }
    private LinearLayout titled(String title, String what) {
        LinearLayout l = k.box(false);
        l.setPadding(k.px(26), k.px(16), k.px(26), k.px(18));
        l.addView(k.text(title, 25, Look.TEXT, true));
        l.addView(k.text(what, 13, Look.DIM, false), k.at(-1, -2, 0, 0, 2));
        return l;
    }

    /* ---- Jogar */
    private View first() {
        FrameLayout f = new FrameLayout(a);
        FrameLayout.LayoutParams bp = new FrameLayout.LayoutParams(k.px(250), k.px(250), Gravity.RIGHT | Gravity.TOP);
        bp.setMargins(0, -k.px(26), -k.px(34), 0);
        f.addView(new Look.Art(a, Look.Art.BALL, 0), bp);
        LinearLayout l = k.box(false);
        l.setPadding(k.px(26), k.px(20), k.px(26), k.px(18));
        l.addView(k.text("DRAGON BALL Z", 12, Look.HOT, true));
        TextView t = k.text("Infinite World Online", 32, Look.TEXT, true);
        t.setShadowLayer(k.px(6), 0, 0, Look.BACK);
        l.addView(t);
        boolean disc = a.hasDisc();
        TextView why = k.text(trouble != null ? trouble : disc ? "Vers\u00e3o " + a.version() + "." : "Falta a sua c\u00f3pia do jogo: um .iso da vers\u00e3o USA, na pasta Downloads.", 13.5f, trouble != null ? Look.RED : Look.DIM, false);
        why.setShadowLayer(k.px(4), 0, 0, Look.BACK);
        l.addView(why, k.at(-2, -2, 0, 0, 2));
        LinearLayout b = k.box(true);
        TextView go = k.button(disc ? "JOGAR" : "ESCOLHER O .ISO", true, disc ? a::go : a::pick);
        go.setTextSize(18);
        go.setPadding(k.px(40), 0, k.px(40), 0);
        go.setMinHeight(k.px(58));
        b.addView(go);
        b.addView(k.button("Editar bot\u00f5es", false, a::edit), k.at(-2, k.px(58), 0, 12, 0));
        l.addView(b, k.at(-2, -2, 0, 0, 18));
        l.addView(new View(a), k.at(1, 0, 1, 0, 0));
        LinearLayout s = k.box(true);
        server = cell(s, "SERVIDOR", "procurando\u2026", 0);
        players = cell(s, "JOGADORES ONLINE", "\u2014", 10);
        cell(s, "CONTA", a.account(), 10);
        cell(s, "REPLAYS", String.valueOf(a.count("replays")), 10);
        l.addView(s, k.at(-1, -2, 0, 0, 0));
        f.addView(l, Look.whole());
        a.askServer(r -> {                       /* (the page may have been left by then) */
            if (server == null) return;
            boolean up = r != null, fits = up && r[0] == a.proto();
            server.setText(!up ? "fora do ar" : fits ? "no ar" : r[0] > a.proto() ? "atualize o jogo" : "em outra vers\u00e3o");
            server.setTextColor(fits ? Look.GREEN : Look.RED);
            if (up) players.setText(String.valueOf(r[2]));
        });
        return f;
    }
    private TextView cell(LinearLayout to, String name, String value, int left) {
        LinearLayout c = k.box(false);
        c.setBackground(Look.shape(0xF0131A38, k.px(13), Look.EDGE, k.px(1)));
        c.setPadding(k.px(14), k.px(9), k.px(14), k.px(10));
        TextView v = k.text(value, 15, Look.TEXT, true);
        v.setSingleLine(true);
        c.addView(k.text(name, 10.5f, Look.MUTED, true));
        c.addView(v, k.at(-2, -2, 0, 0, 1));
        to.addView(c, k.at(0, -2, 1, left, 0));
        return v;
    }

    /* ---- Controles */
    private View controls() {
        LinearLayout l = titled("Controles", "Os bot\u00f5es na tela. Um controle bluetooth ou USB tamb\u00e9m funciona.");
        l.addView(k.card(
            k.row("Posi\u00e7\u00e3o e tamanho", "Arraste cada bot\u00e3o para onde quiser, mude o tamanho ou esconda.", k.button("Editar bot\u00f5es", true, a::edit)),
            k.row("Tamanho de todos", "Vale junto com o tamanho de cada um.", pick(Pad.SIZE, 1, new String[] {"P", "M", "G", "GG"})),
            k.row("Transpar\u00eancia", "Quanto do jogo aparece atr\u00e1s dos bot\u00f5es.", pick(Pad.SEEN, 1, new String[] {"Nenhuma", "Normal", "Forte", "Escondidos"})),
            k.row("Nomes nos bot\u00f5es", "SOCO, CHUTE, KI e ESQUIVA embaixo dos desenhos.", flip(Pad.WORDS, true)),
            k.row("Vibrar ao tocar", "Um toque curto a cada bot\u00e3o apertado.", flip(Pad.BUZZ, true)),
            k.row("Esconder ao usar um controle", "Os bot\u00f5es voltam quando voc\u00ea toca na tela.", flip(Pad.AWAY, true))), k.at(-1, -2, 0, 0, 14));
        return l;
    }
    private View pick(String key, int first, String[] names) { return k.choice(names, p.getInt(key, first), i -> p.edit().putInt(key, i).apply()); }
    private View flip(String key, boolean first) { return k.toggle(p.getBoolean(key, first), on -> p.edit().putBoolean(key, on).apply()); }

    /* ---- V\u00eddeo */
    private View video() {
        LinearLayout l = titled("V\u00eddeo", "Vale na pr\u00f3xima vez que o jogo abrir.");
        View[] rows = new View[Options.ALL.length];
        for (int i = 0; i < rows.length; i++) {
            final Options o = Options.ALL[i];
            rows[i] = k.row(o.title, o.what, k.choice(o.names, o.now(a), n -> o.set(a, n)));
        }
        l.addView(k.card(rows), k.at(-1, -2, 0, 0, 14));
        return l;
    }

    private static String many(int n, String one, String more) { return n == 0 ? "nenhum " + one : n + " " + (n == 1 ? one : more); }

    /* ---- Arquivos */
    private View files() {
        LinearLayout l = titled("Arquivos", "O jogo, os saves e os replays ficam neste celular.");
        l.addView(k.card(
            k.row("Seu .iso", a.discName(), k.button(a.hasDisc() ? "Trocar" : "Escolher", false, a::pick)),
            k.row("Saves e replays", many(a.count("mc0"), "save", "saves") + " e " + many(a.count("replays"), "replay", "replays") + ". Desinstalar o app apaga tudo isso.", k.button("Onde ficam", false, () -> a.tell("Pasta dos dados", a.data().getPath() + "\n\nPelo cabo USB, o PC abre essa pasta: copie mc0 (saves) e replays para guardar."))),
            k.row("Conta", a.account().equals("nenhuma") ? "Voc\u00ea entra ou cria uma dentro do jogo." : a.account() + ". Para sair dela: no jogo, ONLINE, PLAYER PROFILE, LOG OUT.", null),
            k.row("Novas vers\u00f5es", "Vers\u00e3o " + a.version() + ". O .apk novo \u00e9 gerado pelo launcher do PC.", k.button("Ver no GitHub", false, a::news))), k.at(-1, -2, 0, 0, 14));
        return l;
    }
}
