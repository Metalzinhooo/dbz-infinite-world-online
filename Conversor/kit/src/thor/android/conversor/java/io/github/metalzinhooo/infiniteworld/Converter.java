package io.github.metalzinhooo.infiniteworld;

import android.app.Activity;
import android.app.ActivityManager;
import android.app.PendingIntent;
import android.content.Intent;
import android.content.SharedPreferences;
import android.content.pm.PackageInfo;
import android.content.pm.PackageInstaller;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.os.ParcelFileDescriptor;
import android.system.Os;
import android.view.Gravity;
import android.view.WindowManager;
import android.widget.FrameLayout;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;
import java.io.BufferedReader;
import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.InputStream;
import java.io.InputStreamReader;
import java.io.OutputStream;
import java.io.RandomAccessFile;
import java.util.Map;
import java.util.zip.CRC32;
import java.util.zip.ZipEntry;
import java.util.zip.ZipInputStream;

/** The other app: makes the game's own .apk on the phone, from the player's .iso, and installs it. No part of the game is in it.
 *  (After the converter for Android of aynthor-recomps, AGPL-3.0; the work is done by celular.py and the PC's builder.py.) */
public class Converter extends Activity {
    private static final String GAME = "io.github.metalzinhooo.infiniteworld", INSTALLED = "installed", DISC = "disc", UPDATING = "atualizando",
        STOPPED = "Parado. O que j\u00e1 foi montado est\u00e1 guardado.",
        CANCELLED = "A instala\u00e7\u00e3o foi cancelada. O jogo j\u00e1 est\u00e1 pronto.";
    private static final int PICK = 1, ALLOW = 2;
    private final Handler ui = new Handler(Looper.getMainLooper());
    private Look k;
    private LinearLayout page, body;
    private TextView line;
    private Look.Bar bar;
    private volatile Process at;
    private volatile boolean busy, stop;
    private FrameLayout root;
    private News news;                       /* the window of a new version, when it is up */
    private Update.Info found;               /* a version newer than this */
    private Update load;                     /* its download, when it goes on */
    private long got, seen, since;           /* what has come; and what had, and when, to tell the speed */
    private File fresh;                      /* its .apk, here and checked */
    private boolean now;                     /* the game's window sent the player here: no need to ask again */
    private int asked;                       /* 1: Android is asking the player; 2: the question was seen */

    @Override protected void onCreate(Bundle b) {
        super.onCreate(b);
        k = new Look(this);
        root = new FrameLayout(this);
        root.addView(new Look.Frame(k, 44), Look.whole());
        LinearLayout all = k.box(false), top = k.box(true);
        all.setPadding(k.px(6), 0, k.px(6), k.px(6));
        top.setPadding(k.px(8), 0, k.px(8), 0);
        top.addView(new Look.Art(this, Look.Art.BALL, 0), k.at(k.px(32), k.px(32), 0, 0, 0));
        top.addView(k.title("INFINITE WORLD", 18, Look.TEXT), k.at(-2, -2, 0, 9, 0));
        top.addView(k.title("ONLINE", 18, Look.HOT), k.at(-2, -2, 0, 7, 0));
        page = k.box(false);
        page.setBackground(Look.shape(new int[] {Look.BACK, Look.BACK2}, k.px(13), 0xFF60220A, k.px(2)));
        page.setPadding(k.px(10), k.px(10), k.px(10), k.px(10));
        all.addView(top, k.at(-1, k.px(44), 0, 0, 0));
        all.addView(page, k.at(-1, 0, 1, 0, 0));
        root.addView(all, Look.whole());
        setContentView(root);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        first(null);
        String was = prefs().getString(UPDATING, null);
        prefs().edit().putString(UPDATING, null).apply();
        if (version().equals(was)) {         /* (the first time after the change: the game follows, by itself) */
            Update.tidy(updates());
            Uri disc = saved();
            if (disc != null && game(0) != null) { chosen(disc); return; }
            android.widget.Toast.makeText(this, "Pronto: instalador na vers\u00e3o " + was + ".", android.widget.Toast.LENGTH_LONG).show();
        }
        now = Update.ASK.equals(getIntent().getAction());
        look();
    }

    /* ---- a new version of this app (Update, News): it brings the new game with it */
    private File updates() { return new File(getFilesDir(), "atualizacao"); }
    private void look() {
        new Thread(() -> {
            try {
                final Update.Info i = Update.look(version());
                on(() -> {
                    if (load != null || fresh != null) return;
                    found = i != null && !i.url.isEmpty() ? i : null;
                    boolean start = now;
                    now = false;
                    if (busy || found == null) return;
                    first(null);
                    offer();
                    if (start) fetch();
                });
            } catch (Exception e) { on(() -> { if (now && !busy) first("Sem internet para procurar a vers\u00e3o nova. Tente de novo."); now = false; }); }
        }, "version").start();
    }
    private void offer() {
        if (found == null || news != null) return;
        news = new News(k, found, version(), new News.Host() {
            @Override public void main(int st) { if (st == News.DOWN) hide(); else if (st == News.READY) change(); else fetch(); }
            @Override public void other(int st) {
                if (st == News.DOWN && load != null) { load.stop = true; load = null; news.to(News.OFFER, ""); }
                else if (st == News.WRONG) page();
                else hide();
            }
            @Override public void hide() { shut(); }
        });
        root.addView(news, Look.whole());
        if (load != null) news.to(News.DOWN, ""); else if (fresh != null) news.to(News.READY, "");
    }
    private void shut() { if (news != null) root.removeView(news); news = null; if (!busy) first(null); }
    private void page() { try { startActivity(new Intent("android.intent.action.VIEW", Uri.parse(Update.PAGE))); } catch (Exception e) { android.widget.Toast.makeText(this, Update.PAGE, android.widget.Toast.LENGTH_LONG).show(); } }
    private void fetch() {
        if (load != null || found == null) return;
        final Update u = load = new Update();
        final Update.Info i = found;
        got = seen = since = 0;
        if (news != null) news.to(News.DOWN, "");
        new Thread(() -> {
            try {
                final File f = u.fetch(i, updates(), n -> got = n);
                on(() -> {
                    if (load != u) return;
                    load = null;
                    fresh = f;
                    if (busy) return;
                    boolean here = news != null && hasWindowFocus();
                    if (news == null) offer(); else news.to(News.READY, "");
                    if (here) ui.postDelayed(() -> { if (news != null && news.state() == News.READY && hasWindowFocus()) change(); }, 900);
                });
            } catch (Update.Stopped e) { /* the player's wish */
            } catch (Exception e) {
                final String t = e instanceof java.io.IOException && e.getMessage() != null ? e.getMessage() : "N\u00e3o consegui baixar: " + e;
                on(() -> { if (load != u) return; load = null; if (busy) return; if (news == null) offer(); if (news != null) news.to(News.WRONG, t); });
            }
        }, "update").start();
        tick(u);
    }
    private void tick(final Update u) {
        if (load != u || isDestroyed()) return;
        long t = System.currentTimeMillis(), n = got;
        if (since == 0 && n > 0) { since = t; seen = n; }
        if (news != null) {
            String s = n == 0 ? "Conectando\u2026" : n >= found.size ? "Conferindo o arquivo\u2026" : Update.size(n) + " de " + Update.size(found.size);
            if (n < found.size && t - since > 1500 && n > seen && since > 0) {
                long left = (found.size - n) * (t - since) / (n - seen) / 1000 + 1;
                s += left < 60 ? "\nfalta " + left + " s" : "\nfaltam " + (left / 60 + 1) + " min";
            }
            news.progress(n, s);
        }
        ui.postDelayed(() -> tick(u), 300);
    }
    /** Android's own question; it closes this app, and its last screen opens the new one */
    private void change() {
        prefs().edit().putString(UPDATING, found.v).apply();
        for (String how : new String[] {"INSTALL_PACKAGE", "VIEW"})      /* (the first is the system's alone: other apps may open an .apk too) */
            try { startActivity(new Intent("android.intent.action." + how).setDataAndType(Files.of(fresh), "application/vnd.android.package-archive").addFlags(1 /* GRANT_READ_URI_PERMISSION */)); return; }
            catch (Exception e) { android.util.Log.w("InfiniteWorld", "update: " + how + ": " + e); }
        news.to(News.WRONG, "O Android n\u00e3o abriu a instala\u00e7\u00e3o. Baixe pela p\u00e1gina.");
    }

    /* ---- the pages */
    private void show(String title, String what, int color) {
        page.removeAllViews();
        bar = null;
        page.addView(k.head(title, what, color, null), k.at(-1, -2, 0, 0, 0));
        body = k.box(false);
        ScrollView s = new ScrollView(this);
        s.setVerticalScrollBarEnabled(false);
        s.addView(body);
        page.addView(s, k.at(-1, 0, 1, 0, 9));
    }
    private void button(String t, boolean main, Runnable go) {
        TextView v = k.button(t, main, go);
        if (main) v.setTextSize(17);
        page.addView(v, k.at(-1, k.px(main ? 56 : 46), 0, 0, 8));
        if (main) v.requestFocus();
    }
    private void step(int n, String title, String what) {
        LinearLayout l = k.box(true), t = k.box(false);
        l.setBackground(Look.shape(Look.CELL, k.px(9), 0, 0));
        l.setPadding(k.px(12), k.px(10), k.px(12), k.px(10));
        l.addView(new Look.Art(this, Look.Art.ONE + n - 1, 0), k.at(k.px(30), k.px(30), 0, 0, 0));
        t.addView(k.text(title, 15.5f, Look.TEXT, true));
        t.addView(k.text(what, 13, Look.DIM, false), k.at(-1, -2, 0, 0, 2));
        l.addView(t, k.at(0, -2, 1, 12, 0));
        body.addView(l, k.at(-1, -2, 0, 0, 6));
    }
    private void note(String t) { body.addView(k.text(t, 13.5f, Look.SOFT, false), k.at(-1, -2, 0, 4, 8)); }

    private void first(String trouble) {
        busy = false;
        PackageInfo g = game(0);
        show(g == null ? "Instalar o jogo" : "Atualizar o jogo", trouble != null ? trouble : g == null ? "Feito aqui mesmo, a partir do seu .iso. N\u00e3o precisa de PC."
            : "No celular: vers\u00e3o " + g.versionName + ". Este instalador faz a " + version() + ".", trouble != null ? Look.RED : Look.SOFT);
        step(1, "Escolha o seu .iso", "Dragon Ball Z: Infinite World, vers\u00e3o USA (SLUS-21842).");
        step(2, "Espere o jogo ficar pronto", "Alguns minutos num celular r\u00e1pido, bem mais num simples. Deixe carregando.");
        step(3, "Toque em Instalar", "O Android pergunta antes. Depois \u00e9 s\u00f3 jogar.");
        final Uri old = saved();
        if (found != null) button(load != null ? "VER O DOWNLOAD DA " + found.v : fresh != null ? "INSTALAR A " + found.v : "ATUALIZAR PARA A " + found.v, true, this::offer);
        if (old != null) {
            button(g == null ? "CONTINUAR COM O MEU .ISO" : "ATUALIZAR COM O MEU .ISO", found == null, () -> chosen(old));
            button("Escolher outro .iso", false, this::choose);
        } else button("ESCOLHER O .ISO", found == null, this::choose);
        if (g != null) button("Abrir o jogo", false, this::play);
    }
    private Uri saved() { String s = prefs().getString(DISC, null); return s == null ? null : Uri.parse(s); }
    private SharedPreferences prefs() { return getPreferences(MODE_PRIVATE); }
    private String version() { try { return getPackageManager().getPackageInfo(getPackageName(), 0).versionName; } catch (Exception e) { return "?"; } }
    private PackageInfo game(int flags) { try { return getPackageManager().getPackageInfo(GAME, flags); } catch (Exception e) { return null; } }
    private void play() { Intent i = getPackageManager().getLaunchIntentForPackage(GAME); if (i != null) startActivity(i); }
    /** the installed game was signed with another key than this phone's (apk.py makes it, once): Android would refuse the new one */
    private boolean foreign() {
        PackageInfo g = game(0x08000000 /* GET_SIGNING_CERTIFICATES */);
        if (g == null || g.signingInfo == null) return false;
        try (BufferedReader r = new BufferedReader(new InputStreamReader(new FileInputStream(new File(getFilesDir(), "work/key.json"))))) {
            java.security.cert.Certificate c = java.security.cert.CertificateFactory.getInstance("X.509")
                .generateCertificate(new java.io.ByteArrayInputStream(g.signingInfo.getApkContentsSigners()[0].toByteArray()));
            return !r.readLine().contains("\"n\": " + ((java.security.interfaces.RSAPublicKey) c.getPublicKey()).getModulus() + ",");
        } catch (Exception e) { return true; }
    }

    /* ---- the disc */
    private void choose() {
        try {
            startActivityForResult(new Intent("android.intent.action.OPEN_DOCUMENT").addCategory("android.intent.category.OPENABLE").setType("*/*")
                .putExtra("android.provider.extra.INITIAL_URI", Uri.parse("content://com.android.externalstorage.documents/document/primary%3ADownload")), PICK);
        } catch (Exception e) { first("Este celular n\u00e3o tem um seletor de arquivos."); }
    }
    @Override protected void onActivityResult(int req, int res, Intent d) {
        if (busy) return;
        if (req == ALLOW) { ready(); return; }
        if (req != PICK || res != RESULT_OK || d == null || d.getData() == null) return;
        try { getContentResolver().takePersistableUriPermission(d.getData(), 1 /* read */); } catch (Exception e) { /* this time only */ }
        chosen(d.getData());
    }
    private void chosen(Uri u) {
        try {
            if (!copy(u)) { first("Este arquivo n\u00e3o \u00e9 o Infinite World USA (SLUS-21842). Escolha outro."); return; }
        } catch (Exception e) {
            prefs().edit().putString(DISC, null).apply();
            first("N\u00e3o consegui ler esse arquivo. Escolha de novo.");
            return;
        }
        prefs().edit().putString(DISC, u.toString()).apply();
        ready();
    }
    private static long le(byte[] b, int at) { return (b[at] & 255) | (b[at + 1] & 255) << 8 | (b[at + 2] & 255) << 16 | (long) (b[at + 3] & 255) << 24; }
    /** Python cannot open what the player chose: the parts of the disc the translation reads are copied, each in its place, to disc.iso */
    private boolean copy(Uri u) throws Exception {
        try (ParcelFileDescriptor f = getContentResolver().openFileDescriptor(u, "r"); RandomAccessFile out = new RandomAccessFile(new File(getFilesDir(), "disc.iso"), "rw")) {
            out.setLength(0);
            byte[] v = part(f, out, 16 * 2048L, 2048);
            if (v[1] != 'C' || v[2] != 'D' || v[3] != '0') return false;
            byte[] d = part(f, out, le(v, 158) * 2048, (int) Math.min(le(v, 166), 1 << 18));
            for (int i = 0; i + 33 < d.length;) {
                int n = d[i] & 255;
                if (n == 0) { i = (i / 2048 + 1) * 2048; continue; }
                if (new String(d, i + 33, Math.min(d[i + 32] & 255, d.length - i - 33), "ISO-8859-1").startsWith("SLUS_218.42")) {
                    part(f, out, le(d, i + 2) * 2048, (int) Math.min(le(d, i + 10), 1 << 24));
                    return true;
                }
                i += n;
            }
        }
        return false;
    }
    private static byte[] part(ParcelFileDescriptor f, RandomAccessFile out, long at, int n) throws Exception {
        byte[] b = new byte[n];
        for (int i = 0; i < n;) {
            int r = Os.pread(f.getFileDescriptor(), b, i, n - i, at + i);
            if (r <= 0) throw new Exception("short");
            i += r;
        }
        out.seek(at);
        out.write(b);
        return b;
    }

    /* ---- before the long part: whatever would stop the installation at its end */
    private void ready() {
        if (foreign()) {
            show("O jogo j\u00e1 est\u00e1 instalado", "Ele foi feito em outro aparelho (no PC, por exemplo).", Look.HOT);
            note("O Android n\u00e3o deixa este instalador atualizar um jogo feito em outro lugar. Voc\u00ea pode:");
            step(1, "Continuar atualizando pelo PC", "Nada muda e nada se perde.");
            step(2, "Trocar para este instalador", "Desinstale o jogo e volte aqui. Isso apaga os saves e os replays deste celular: copie antes a pasta mc0 (no jogo, em Arquivos, Onde ficam). "
                + "Tenha o usu\u00e1rio e a senha da sua conta para entrar de novo.");
            button("J\u00c1 DESINSTALEI", true, this::ready);
            button("Voltar", false, () -> first(null));
            return;
        }
        if (getFilesDir().getUsableSpace() < 2000L << 20) { first("Falta espa\u00e7o: deixe 2 GB livres no celular e tente de novo."); return; }
        if (!getPackageManager().canRequestPackageInstalls()) {
            show("Uma permiss\u00e3o antes", "O Android precisa deixar este app instalar o jogo.", Look.SOFT);
            step(1, "Toque em Abrir ajuste", "Ligue \u201cPermitir desta fonte\u201d.");
            step(2, "Volte para c\u00e1", "O jogo come\u00e7a a ser feito.");
            button("ABRIR AJUSTE", true, () -> startActivityForResult(new Intent("android.settings.MANAGE_UNKNOWN_APP_SOURCES", Uri.parse("package:" + getPackageName())), ALLOW));
            button("Voltar", false, () -> first(null));
            return;
        }
        busy = true;
        stop = false;
        show("Fazendo o jogo", "Deixe esta tela aberta e o celular carregando.", Look.SOFT);
        LinearLayout c = k.box(false);
        c.setBackground(Look.shape(Look.CELL, k.px(12), 0, 0));
        c.setPadding(k.px(14), k.px(20), k.px(14), k.px(18));
        c.addView(bar = new Look.Bar(k), k.at(-1, k.px(100), 0, 0, 0));
        line = k.text("Preparando", 15.5f, Look.TEXT, true);
        line.setGravity(Gravity.CENTER);
        c.addView(line, k.at(-1, -2, 0, 0, 12));
        body.addView(c, k.at(-1, -2, 0, 0, 0));
        note("O celular esquenta um pouco: \u00e9 normal. Se precisar parar, da pr\u00f3xima vez continua de onde estava.");
        button("Parar", false, () -> { stop = true; Process p = at; if (p != null) p.destroy(); });
        new Thread(this::convert, "convert").start();
    }

    /* ---- the conversion (celular.py, in Python) */
    private void on(Runnable r) { ui.post(() -> { if (!isDestroyed()) r.run(); }); }
    private File made() { return new File(getFilesDir(), "jogo.apk"); }
    private void convert() {
        String last = "";
        try {
            File kit = new File(getFilesDir(), "kit"), done = new File(getFilesDir(), "kit.ok");
            String mine = String.valueOf(getPackageManager().getPackageInfo(getPackageName(), 0).lastUpdateTime), had = null;
            if (done.exists()) try (BufferedReader r = new BufferedReader(new InputStreamReader(new FileInputStream(done)))) { had = r.readLine(); }
            if (!mine.equals(had)) {
                unpack(kit);
                try (OutputStream o = new FileOutputStream(done)) { o.write(mine.getBytes()); }
            }
            String bin = getApplicationInfo().nativeLibraryDir;
            ActivityManager.MemoryInfo m = new ActivityManager.MemoryInfo();
            ((ActivityManager) getSystemService(ACTIVITY_SERVICE)).getMemoryInfo(m);
            long fit = (m.availMem - (300L << 20)) / (450L << 20);          /* (the compiler's biggest files take 420 MB) */
            ProcessBuilder p = new ProcessBuilder(bin + "/libpy.so", kit + "/celular.py", getFilesDir() + "/disc.iso", made().getPath());
            Map<String, String> e = p.environment();
            e.put("LD_LIBRARY_PATH", bin);
            e.put("PYTHONHOME", kit + "/python");
            e.put("PYTHONUTF8", "1");
            e.put("PYTHONDONTWRITEBYTECODE", "1");
            e.put("IW_PY", bin + "/libpy.so");
            e.put("IW_ZIG", bin + "/libzig.so");
            e.put("IW_KIT", kit + "/Conversor/kit");
            e.put("IW_WORK", getFilesDir() + "/work");
            e.put("IW_JOBS", String.valueOf(Math.max(1, Math.min(fit, Math.min(6, Runtime.getRuntime().availableProcessors() - 1)))));
            e.put("HOME", getFilesDir().getPath());
            e.put("TMPDIR", getCacheDir().getPath());
            Process q = at = p.redirectErrorStream(true).start();
            if (stop) q.destroy();
            try (BufferedReader r = new BufferedReader(new InputStreamReader(q.getInputStream(), "UTF-8"))) {
                for (String s; (s = r.readLine()) != null;) {
                    android.util.Log.w("conversor", s);
                    if (s.startsWith("0.") && s.length() > 6) {
                        final float f = Float.parseFloat(s.substring(0, 5));
                        final String t = s.substring(6);
                        on(() -> { if (bar != null) { bar.to(f); line.setText(t); } });
                    } else if (s.startsWith("erro ")) last = s.substring(5);
                }
            }
            if (q.waitFor() != 0) throw new Exception(last.isEmpty() ? "O Android fechou a convers\u00e3o. Feche outros apps e continue: o que j\u00e1 foi feito est\u00e1 guardado." : last);
            on(() -> { if (bar != null) { bar.to(1); line.setText("Instalando"); } });
            install();
        } catch (Exception e) {
            final String t = stop ? STOPPED : e.getMessage() == null ? e.toString() : e.getMessage();
            on(() -> first(t));
        }
        at = null;
    }
    /** a file that did not change stays as it is: what was compiled from it still counts */
    private void unpack(File kit) throws Exception {
        String root = kit.getCanonicalPath() + "/";
        byte[] b = new byte[1 << 16];
        try (ZipInputStream z = new ZipInputStream(getAssets().open("kit.zip"))) {
            for (ZipEntry e; (e = z.getNextEntry()) != null;) {
                File f = new File(kit, e.getName());
                if (e.isDirectory() || !f.getCanonicalPath().startsWith(root)) continue;
                ByteArrayOutputStream a = new ByteArrayOutputStream();
                for (int n; (n = z.read(b)) > 0;) a.write(b, 0, n);
                byte[] d = a.toByteArray();
                if (f.exists() && f.length() == d.length && crc(f, b) == crc(d)) continue;
                f.getParentFile().mkdirs();
                try (OutputStream o = new FileOutputStream(f)) { o.write(d); }
            }
        }
    }
    private static long crc(byte[] d) { CRC32 c = new CRC32(); c.update(d, 0, d.length); return c.getValue(); }
    private static long crc(File f, byte[] b) throws Exception {
        CRC32 c = new CRC32();
        try (InputStream in = new FileInputStream(f)) { for (int n; (n = in.read(b)) > 0;) c.update(b, 0, n); }
        return c.getValue();
    }

    /* ---- the installation: Android asks the player */
    private void install() throws Exception {
        PackageInstaller pi = getPackageManager().getPackageInstaller();
        int id = pi.createSession(new PackageInstaller.SessionParams(1 /* MODE_FULL_INSTALL */));
        try (PackageInstaller.Session s = pi.openSession(id)) {
            try (OutputStream o = s.openWrite("game", 0, made().length()); InputStream in = new FileInputStream(made())) {
                byte[] b = new byte[1 << 16];
                for (int n; (n = in.read(b)) > 0;) o.write(b, 0, n);
                s.fsync(o);
            }
            Intent i = new Intent(this, Converter.class).setAction(INSTALLED);
            s.commit(PendingIntent.getActivity(this, 0, i, 0x08000000 /* UPDATE_CURRENT */ | (Build.VERSION.SDK_INT >= 31 ? 0x02000000 /* MUTABLE */ : 0)).getIntentSender());
        }
    }
    @Override protected void onNewIntent(Intent i) {
        super.onNewIntent(i);
        if (Update.ASK.equals(i.getAction()) && !busy) {
            if (found == null) { now = true; look(); }
            else { offer(); if (fresh == null) fetch(); }
            return;
        }
        if (!INSTALLED.equals(i.getAction())) return;
        int st = i.getIntExtra("android.content.pm.extra.STATUS", 1);
        if (st == -1) {                      /* STATUS_PENDING_USER_ACTION */
            Intent ask = i.getParcelableExtra("android.intent.extra.INTENT");
            if (ask != null) { asked = 1; startActivity(ask); }
            return;
        }
        asked = 0;
        busy = false;
        if (st == 0) {
            made().delete();
            show("Pronto para lutar!", "O jogo est\u00e1 instalado: vers\u00e3o " + version() + ".", Look.GREEN);
            step(1, "Abra o jogo e escolha o mesmo .iso", "Ele \u00e9 lido enquanto voc\u00ea joga: n\u00e3o apague.");
            step(2, "Guarde este instalador", "As pr\u00f3ximas vers\u00f5es se instalam por cima deste app. Se ele for desinstalado, o jogo ter\u00e1 de ser reinstalado do zero.");
            button("JOGAR", true, this::play);
            return;
        }
        waiting(st == 3 ? CANCELLED : st == 6 ? "Falta espa\u00e7o no celular. O jogo j\u00e1 est\u00e1 pronto."
            : "O Android n\u00e3o aceitou: " + i.getStringExtra("android.content.pm.extra.STATUS_MESSAGE"));
    }
    /** made, and not installed: nothing has to be made again */
    private void waiting(String why) {
        busy = false;
        show("O jogo ainda n\u00e3o foi instalado", why, Look.RED);
        note("Se o Android disser que esta fonte n\u00e3o tem permiss\u00e3o, toque em Configura\u00e7\u00f5es, ligue \u201cPermitir desta fonte\u201d e volte.");
        button("INSTALAR", true, () -> new Thread(() -> { try { install(); } catch (Exception e) { on(() -> first("N\u00e3o consegui instalar: " + e.getMessage())); } }).start());
        button("Voltar", false, () -> first(null));
    }
    /** some of Android's questions, when cancelled, tell nobody: back here with no answer in a while, the player can ask again */
    @Override protected void onPause() { super.onPause(); if (asked == 1) asked = 2; }
    @Override protected void onResume() {
        super.onResume();
        if (asked == 2) ui.postDelayed(() -> { if (asked == 2 && hasWindowFocus()) { asked = 0; waiting(CANCELLED); } }, 2500);
    }
    @Override public void onBackPressed() { if (news != null) shut(); else if (!busy) super.onBackPressed(); }
    @Override protected void onDestroy() { super.onDestroy(); if (load != null) load.stop = true; Process p = at; if (p != null) p.destroy(); }
}
