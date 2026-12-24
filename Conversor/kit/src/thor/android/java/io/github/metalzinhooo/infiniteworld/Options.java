package io.github.metalzinhooo.infiniteworld;

import java.io.BufferedReader;
import java.io.File;
import java.io.FileReader;
import java.io.FileWriter;
import java.util.ArrayList;
import java.util.List;

/** The game's options kept outside it: a line of config.txt (runtime/config.c, the game's own settings screen changes the
 *  same ones) or of settings.txt (runtime/ux.c). To add one, add it to ALL. */
final class Options {
    private final String file, key, old;     /* old: where it was before config.txt, in the app's preferences */
    final String title, what;
    final String[] names;
    private final String[] values;       /* the first one is the game's own */
    private Options(String file, String key, String old, String title, String what, String[] names, String[] values) {
        this.file = file; this.key = key; this.old = old; this.title = title; this.what = what; this.names = names; this.values = values;
    }
    private static final String C = "config.txt", S = "settings.txt";
    static final Options[] ALL = {
        new Options(C, "language", null, "Idioma", "Os menus novos, as configura\u00e7\u00f5es e o online. A hist\u00f3ria fica em ingl\u00eas, como no disco.", new String[] {"Do celular", "Portugu\u00eas", "English", "Espa\u00f1ol", "Fran\u00e7ais", "Deutsch", "Italiano"}, new String[] {"", "pt", "en", "es", "fr", "de", "it"}),
        new Options(C, "resolution", null, "Resolu\u00e7\u00e3o", "Menos de 100% deixa o jogo mais leve em celulares fracos.", new String[] {"100%", "90%", "80%", "70%"}, new String[] {"4", "3", "2", "1"}),
        new Options(S, "auto_perf", null, "Desempenho autom\u00e1tico", "Online: se o celular n\u00e3o der conta, a imagem fica mais leve.", new String[] {"Ligado", "Desligado"}, new String[] {"1", "0"}),
        new Options(C, "wide", "IW_WIDE", "Formato da tela", "16:9 mostra mais cen\u00e1rio. 4:3 \u00e9 o do PS2.", new String[] {"16:9", "4:3"}, new String[] {"1", "0"}),
        new Options(S, "menus", null, "Menus em 16:9", "Esticados at\u00e9 as bordas ou no formato original.", new String[] {"Esticados", "Moldura", "Barras"}, new String[] {"stretched", "border", "black"}),
        new Options(S, "hud", null, "Barras de vida em 16:9", "Onde ficam vida, ki e tempo na luta.", new String[] {"Nas bordas", "No centro", "Esticadas"}, new String[] {"edges", "middle", "stretched"}),
        new Options(C, "colours", "IW_GRADE", "Cores", "Real\u00e7adas: mais contraste que no PS2.", new String[] {"Real\u00e7adas", "Originais"}, new String[] {"1", "0"}),
    };
    int now(MainActivity a) {
        String v = null;
        for (String l : lines(a, file)) if (l.startsWith(key + "=")) v = l.substring(key.length() + 1).trim();
        if (v == null && old != null) v = a.prefs().getString(old, null);
        for (int i = 0; i < values.length; i++) if (values[i].equals(v)) return i;
        return 0;
    }
    void set(MainActivity a, int i) {
        List<String> l = lines(a, file);
        for (int n = l.size() - 1; n >= 0; n--) if (l.get(n).startsWith(key + "=")) l.remove(n);
        if (values[i].length() > 0) l.add(key + "=" + values[i]);
        File f = new File(a.data(), file), t = new File(a.data(), "options.new");
        try (FileWriter w = new FileWriter(t)) { for (String s : l) w.write(s + "\n"); } catch (Exception e) { a.tell("N\u00e3o salvou", String.valueOf(e.getMessage())); return; }
        if (!t.renameTo(f)) a.tell("N\u00e3o salvou", f.getPath());
    }
    /** (before the game starts) what config.txt has not got yet, as the app had it; the phone's language */
    static void apply(MainActivity a) {
        try {
            for (Options o : ALL) if (o.old != null && o.now(a) != 0) android.system.Os.setenv(o.old, o.values[o.now(a)], true);
            android.system.Os.setenv("IW_LANG", java.util.Locale.getDefault().getLanguage(), true);
        } catch (Exception e) { /* the game's own, then */ }
    }
    private static List<String> lines(MainActivity a, String file) {
        List<String> l = new ArrayList<>();
        try (BufferedReader r = new BufferedReader(new FileReader(new File(a.data(), file)))) { for (String s; (s = r.readLine()) != null;) l.add(s); } catch (Exception e) { /* none yet */ }
        return l;
    }
}
