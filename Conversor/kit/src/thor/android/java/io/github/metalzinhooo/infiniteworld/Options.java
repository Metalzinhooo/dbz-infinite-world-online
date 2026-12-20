package io.github.metalzinhooo.infiniteworld;

import java.io.BufferedReader;
import java.io.File;
import java.io.FileReader;
import java.io.FileWriter;
import java.util.ArrayList;
import java.util.List;

/** The game's options kept outside it: a line of settings.txt (runtime/ux.c), or an IW_... variable (kept in the app's
 *  preferences and set before the game starts). To add one, add it to ALL. */
final class Options {
    private final String key;
    private final boolean env;
    final String title, what;
    final String[] names;
    private final String[] values;       /* the first one is the game's own */
    private Options(boolean env, String key, String title, String what, String[] names, String[] values) {
        this.env = env; this.key = key; this.title = title; this.what = what; this.names = names; this.values = values;
    }
    static final Options[] ALL = {
        new Options(false, "resolution", "Resolu\u00e7\u00e3o", "Menos de 100% deixa o jogo mais leve em celulares fracos.", new String[] {"100%", "90%", "80%", "70%"}, new String[] {"100", "90", "80", "70"}),
        new Options(true, "IW_WIDE", "Formato da tela", "16:9 mostra mais cen\u00e1rio. 4:3 \u00e9 o do PS2.", new String[] {"16:9", "4:3"}, new String[] {"1", "0"}),
        new Options(false, "menus", "Menus em 16:9", "Esticados at\u00e9 as bordas ou no formato original.", new String[] {"Esticados", "Moldura", "Barras"}, new String[] {"stretched", "border", "black"}),
        new Options(false, "hud", "Barras de vida em 16:9", "Onde ficam vida, ki e tempo na luta.", new String[] {"Nas bordas", "No centro", "Esticadas"}, new String[] {"edges", "middle", "stretched"}),
        new Options(true, "IW_GRADE", "Cores", "Real\u00e7adas: mais contraste que no PS2.", new String[] {"Real\u00e7adas", "Originais"}, new String[] {"1", "0"}),
        new Options(true, "IW_SKIN", "Skin de teste", "A primeira roupa do Goku, s\u00f3 na forma normal. S\u00f3 voc\u00ea v\u00ea.", new String[] {"Nenhuma", "Preto e dourado", "Astronauta"}, new String[] {"0", "1", "2"}),
    };
    int now(MainActivity a) {
        String v = env ? a.prefs().getString(key, null) : null;
        if (!env) for (String l : lines(a)) if (l.startsWith(key + "=")) v = l.substring(key.length() + 1).trim();
        for (int i = 0; i < values.length; i++) if (values[i].equals(v)) return i;
        return 0;
    }
    void set(MainActivity a, int i) {
        if (env) { a.prefs().edit().putString(key, values[i]).apply(); return; }
        List<String> l = lines(a);
        boolean there = false;
        for (int n = 0; n < l.size(); n++) if (l.get(n).startsWith(key + "=")) { l.set(n, key + "=" + values[i]); there = true; }
        if (!there) l.add(key + "=" + values[i]);
        File f = new File(a.data(), "settings.txt"), t = new File(a.data(), "settings.new");
        try (FileWriter w = new FileWriter(t)) { for (String s : l) w.write(s + "\n"); } catch (Exception e) { a.tell("N\u00e3o salvou", String.valueOf(e.getMessage())); return; }
        if (!t.renameTo(f)) a.tell("N\u00e3o salvou", f.getPath());
    }
    /** (before the game starts) */
    static void apply(MainActivity a) {
        for (Options o : ALL) if (o.env && o.now(a) != 0) try { android.system.Os.setenv(o.key, o.values[o.now(a)], true); } catch (Exception e) { /* the game's own, then */ }
    }
    private static List<String> lines(MainActivity a) {
        List<String> l = new ArrayList<>();
        try (BufferedReader r = new BufferedReader(new FileReader(new File(a.data(), "settings.txt")))) { for (String s; (s = r.readLine()) != null;) l.add(s); } catch (Exception e) { /* none yet */ }
        return l;
    }
}
