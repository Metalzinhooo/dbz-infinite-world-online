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
        addView(new Look.Frame(k, 44), Look.whole());
        LinearLayout all = k.box(false), bar = k.box(true), in = k.box(false), strip = k.box(true);
        all.setPadding(k.px(6), 0, k.px(6), k.px(6));
        bar.setPadding(k.px(8), 0, k.px(8), 0);
        bar.addView(new Look.Art(a, Look.Art.BALL, 0), k.at(k.px(32), k.px(32), 0, 0, 0));
        bar.addView(k.title("INFINITE WORLD", 19, Look.TEXT), k.at(-2, -2, 0, 9, 0));
        bar.addView(k.title("ONLINE", 19, Look.HOT), k.at(-2, -2, 0, 7, 0));
        in.setBackground(Look.shape(new int[] {Look.BACK, Look.BACK2}, k.px(13), 0xFF60220A, k.px(2)));
        in.setPadding(k.px(10), k.px(8), k.px(10), k.px(2));
        LinearLayout to = k.box(true);
        to.setBackground(Look.shape(Look.SIDE, k.px(11), Look.EDGE, k.px(1.5f)));
        to.setPadding(k.px(3), k.px(3), k.px(3), k.px(3));
        for (int i = 0; i < NAMES.length; i++) {
            final int n = i;
            LinearLayout t = tabs[i] = k.box(true);
            t.setGravity(Gravity.CENTER);
            t.setPadding(k.px(13), 0, k.px(14), 0);
            t.setMinimumHeight(k.px(38));
            t.addView(new Look.Art(a, ICONS[i], Look.DIM), k.at(k.px(18), k.px(18), 0, 0, 0));
            t.addView(k.text(NAMES[i], 14, Look.DIM, true), k.at(-2, -2, 0, 7, 0));
            t.setContentDescription(NAMES[i]);
            t.setFocusable(true);
            t.setOnClickListener(v -> show(n));
            to.addView(t, k.at(-2, -2, 0, i > 0 ? 3 : 0, 0));
        }
        strip.addView(to);
        strip.addView(new View(a), k.at(0, 1, 1, 0, 0));
        strip.addView(k.seven(20), k.at(-2, -2, 0, 10, 0));
        page = new FrameLayout(a);
        in.addView(strip, k.at(-1, -2, 0, 0, 0));
        in.addView(page, k.at(-1, 0, 1, 0, 7));
        all.addView(bar, k.at(-1, k.px(44), 0, 0, 0));
        all.addView(in, k.at(-1, 0, 1, 0, 0));
        addView(all, Look.whole());
        show(0);
    }
    /** what went wrong with the disc, said on the first page */
    void say(String t) { trouble = t; show(0); }
    void show(int n) {
        now = n;
        for (int i = 0; i < tabs.length; i++) {
            boolean on = i == n;
            tabs[i].setBackground(on ? Look.shape(Look.BLUE, k.px(8), Look.HOT, k.px(1.5f)) : Look.shape(0, k.px(8), 0, 0));
            tabs[i].setSelected(on);
            ((Look.Art) tabs[i].getChildAt(0)).tint(on ? Look.TEXT : Look.DIM);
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
        l.setPadding(0, 0, 0, k.px(10));
        l.addView(k.head(title, what, Look.SOFT, null), k.at(-1, -2, 0, 0, 0));
        return l;
    }

    /* ---- Jogar */
    private View first() {
        LinearLayout l = k.box(false);
        l.setPadding(0, 0, 0, k.px(8));
        boolean disc = a.hasDisc();
        final boolean old = !a.wanted.isEmpty();
        l.addView(k.head(old ? "Saiu a vers\u00e3o " + a.wanted : "Dragon Ball Z", trouble != null ? trouble : old ? "Atualize para jogar online. Sem atualizar, o resto do jogo continua funcionando." : disc ? "Tudo pronto para lutar. Vers\u00e3o " + a.version() + "." : "Falta a sua c\u00f3pia do jogo: um .iso da vers\u00e3o USA, na pasta Downloads.",
            trouble != null ? Look.RED : old ? Look.HOT : Look.SOFT, null), k.at(-1, -2, 0, 0, 0));
        l.addView(new View(a), k.at(1, 0, 1, 0, 0));
        LinearLayout b = k.box(true);
        b.addView(new Look.Art(a, Look.Art.BALL, 0), k.at(k.px(84), k.px(84), 0, 4, 0));
        TextView go = k.button(disc ? "JOGAR" : "ESCOLHER O .ISO", true, disc ? a::go : a::pick);
        go.setTextSize(22);
        b.addView(go, k.at(0, k.px(62), 1, 16, 0));
        b.addView(old ? k.button("Atualizar", false, a::update) : k.button("Editar bot\u00f5es", false, a::edit), k.at(-2, k.px(62), 0, 10, 0));
        l.addView(b, k.at(-1, -2, 0, 0, 0));
        l.addView(new View(a), k.at(1, 0, 1, 0, 0));
        LinearLayout s = k.box(true);
        s.setBackground(Look.shape(Look.PANEL, k.px(13), Look.EDGE, k.px(2)));
        s.setPadding(k.px(6), k.px(6), k.px(6), k.px(6));
        server = cell(s, "SERVIDOR", "procurando\u2026", 0);
        players = cell(s, "JOGADORES ONLINE", "\u2014", 5);
        cell(s, "CONTA", a.account(), 5);
        cell(s, "REPLAYS", String.valueOf(a.count("replays")), 5);
        l.addView(s, k.at(-1, -2, 0, 0, 0));
        a.askVersion(() -> { if (now == 0) show(0); });
        a.askServer(r -> {                       /* (the page may have been left by then) */
            if (server == null) return;
            boolean up = r != null, fits = up && r[0] == a.proto();
            server.setText(!up ? "fora do ar" : !a.wanted.isEmpty() ? "pede a " + a.wanted : fits ? "no ar" : r[0] > a.proto() ? "atualize o jogo" : "em outra vers\u00e3o");
            server.setTextColor(fits && a.wanted.isEmpty() ? Look.GREEN : Look.RED);
            if (up) players.setText(String.valueOf(r[2]));
        });
        return l;
    }
    private TextView cell(LinearLayout to, String name, String value, int left) {
        LinearLayout c = k.box(false);
        c.setBackground(Look.shape(Look.CELL, k.px(7), 0, 0));
        c.setPadding(k.px(12), k.px(6), k.px(10), k.px(7));
        TextView v = k.text(value, 15, Look.TEXT, true);
        v.setSingleLine(true);
        c.addView(k.text(name, 10.5f, Look.MUTED, true));
        c.addView(v, k.at(-2, -2, 0, 0, 0));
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
            k.row("Esconder ao usar um controle", "Os bot\u00f5es voltam quando voc\u00ea toca na tela.", flip(Pad.AWAY, true))), k.at(-1, -2, 0, 0, 7));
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
            rows[i] = k.row(o.title, o.what, k.choice(o.names, o.now(a), n -> o.set(a, n)), o.names.length > 5);
        }
        l.addView(k.card(rows), k.at(-1, -2, 0, 0, 7));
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
            k.row("Novas vers\u00f5es", "Vers\u00e3o " + a.version() + (a.wanted.isEmpty() ? "." : ". Saiu a " + a.wanted + "."), a.wanted.isEmpty() ? k.button("Ver no GitHub", false, a::page) : k.button("Atualizar", true, a::update))), k.at(-1, -2, 0, 0, 7));
        return l;
    }
}
