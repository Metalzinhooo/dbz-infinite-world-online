package io.github.metalzinhooo.infiniteworld;

import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.net.HttpURLConnection;
import java.net.URL;
import java.security.MessageDigest;
import java.util.ArrayList;
import java.util.List;
import org.json.JSONArray;
import org.json.JSONObject;

/** The newest version on GitHub: what it is, what changed, and its .apk, brought safely (launcher.py does the same on the PC). */
final class Update {
    static final String REPO = "Metalzinhooo/dbz-infinite-world-online", PAGE = "https://github.com/" + REPO + "/releases/latest", ASK = "atualizar",
        INSTALLER = "io.github.metalzinhooo.instalador";
    static final class Info {
        final String v;
        String url = "", sha = "", title = "";
        long size;
        final List<String> items = new ArrayList<>();
        Info(String v) { this.v = v; }
    }
    interface Tell { void at(long got); }
    static final class Stopped extends Exception { }
    volatile boolean stop;

    static long number(String v) {
        long n = 0;
        String[] p = v.split("\\.");
        try { for (int i = 0; i < 3; i++) n = n * 1000 + (i < p.length ? Integer.parseInt(p[i]) : 0); } catch (NumberFormatException e) { return 0; }
        return n;
    }
    private static HttpURLConnection open(String url) throws IOException {
        HttpURLConnection c = (HttpURLConnection) new URL(url).openConnection();
        c.setConnectTimeout(10000);
        c.setReadTimeout(20000);
        c.setRequestProperty("User-Agent", "InfiniteWorld");
        return c;
    }
    /** null: mine is the newest */
    static Info look(String mine) throws Exception {
        HttpURLConnection c = open("https://api.github.com/repos/" + REPO + "/releases/latest");
        ByteArrayOutputStream all = new ByteArrayOutputStream();
        try (InputStream in = c.getInputStream()) {
            byte[] b = new byte[1 << 14];
            for (int n; (n = in.read(b)) > 0 && all.size() < 1 << 20;) all.write(b, 0, n);
        } finally { c.disconnect(); }
        JSONObject d = new JSONObject(all.toString("UTF-8"));
        String v = d.getString("tag_name").replaceFirst("^v", "");
        if (!v.matches("[0-9.]{1,15}") || number(v) <= number(mine)) return null;
        Info i = new Info(v);
        news(i, d.optString("body", ""));
        JSONArray a = d.getJSONArray("assets");
        for (int n = 0; n < a.length(); n++) {
            JSONObject f = a.getJSONObject(n);
            String url = f.optString("browser_download_url", ""), sha = f.optString("digest", "");
            if (!url.endsWith("-android-arm64.apk") || !url.startsWith("https://github.com/" + REPO + "/releases/download/") || !sha.matches("sha256:[0-9a-f]{64}")) continue;
            i.url = url;
            i.sha = sha.substring(7);
            i.size = f.getLong("size");
        }
        return i;
    }
    private static String plain(String t) {
        return t.replaceAll("!\\[[^\\]]*\\]\\([^)]*\\)", "").replaceAll("\\[([^\\]]*)\\]\\([^)]*\\)", "$1").replaceAll("[*`]|<[^>]+>", "").replaceAll("\\s+", " ").replaceAll("^[ .]+|[ .]+$", "");
    }
    /** the page's text: its title after "v1.7: ", and up to four things of the sections that say what is new */
    static void news(Info i, String body) {
        String first = null;
        boolean on = false;
        for (String l : body.replaceAll("(?s)```.*?```", "").split("\r?\n")) {
            l = l.trim();
            if (l.isEmpty()) continue;
            String item = "";
            if (l.startsWith("#")) on = l.matches("(?i).*(nov|mud|corrig|melhor).*");
            else if (first == null && !l.startsWith("!")) first = plain(l);
            else if (on && l.matches("[-*] .*")) item = plain(l.substring(2));
            else if (on && l.startsWith("|") && !l.matches("[|:\\- ]+")) {
                String[] cells = l.split("\\|");
                item = plain(cells[cells.length - 1]);
                if (i.items.isEmpty() && item.matches("Na [0-9].*")) item = "";      /* (the head of a before / after table) */
            }
            if (!item.isEmpty() && i.items.size() < 4) i.items.add(item);
        }
        if (first != null && first.matches(".{0,60}v?[0-9]+\\.[0-9]+[0-9.]*: .*")) i.title = first.substring(first.indexOf(": ") + 2);
    }

    private static boolean good(File f, String sha) throws Exception {
        MessageDigest m = MessageDigest.getInstance("SHA-256");
        byte[] b = new byte[1 << 16];
        try (InputStream in = new FileInputStream(f)) { for (int n; (n = in.read(b)) > 0;) m.update(b, 0, n); }
        StringBuilder s = new StringBuilder();
        for (byte v : m.digest()) s.append(Character.forDigit(v >> 4 & 15, 16)).append(Character.forDigit(v & 15, 16));
        return s.toString().equals(sha);
    }
    /** goes on from where it stopped, and is what GitHub says it is; an IOException tells the player why not */
    File fetch(Info i, File dir, Tell tell) throws Exception {
        File to = new File(dir, "v" + i.v + ".apk"), part = new File(dir, "v" + i.v + ".parte");
        dir.mkdirs();
        if (to.exists() && good(to, i.sha)) return to;
        if (dir.getUsableSpace() < i.size + (200L << 20)) throw new IOException("Falta espa\u00e7o: deixe 300 MB livres e tente de novo.");
        if (part.length() > i.size) part.delete();
        byte[] b = new byte[1 << 16];
        for (int tries = 0; part.length() < i.size;) {
            long have = part.length();
            HttpURLConnection c = null;
            try {
                c = open(i.url);
                if (have > 0) c.setRequestProperty("Range", "bytes=" + have + "-");
                int code = c.getResponseCode();
                if (code != 200 && code != 206) throw new IOException("HTTP " + code);
                if (code == 200) have = 0;
                try (InputStream in = c.getInputStream(); FileOutputStream out = new FileOutputStream(part, have > 0)) {
                    for (int n; have < i.size && (n = in.read(b)) > 0;) {
                        if (stop) throw new Stopped();
                        out.write(b, 0, n);
                        tell.at(have += n);
                        tries = 0;
                    }
                }
            } catch (IOException e) { android.util.Log.w("InfiniteWorld", "update: " + e); }
            finally { if (c != null) c.disconnect(); }
            if (part.length() >= i.size) break;
            if (++tries > 5) throw new IOException("A internet caiu durante o download. O que j\u00e1 baixou ficou guardado: tente de novo.");
            for (int w = 0; w < 10 * Math.min(tries, 3); w++) { if (stop) throw new Stopped(); Thread.sleep(100); }
        }
        if (!good(part, i.sha)) { part.delete(); throw new IOException("O arquivo chegou com defeito e foi apagado. Nada mudou aqui: tente de novo."); }
        if (!part.renameTo(to)) throw new IOException("N\u00e3o consegui guardar a atualiza\u00e7\u00e3o neste celular.");
        return to;
    }
    static void tidy(File dir) { File[] l = dir.listFiles(); if (l != null) for (File f : l) f.delete(); dir.delete(); }
    static String size(long n) { return String.format(new java.util.Locale("pt", "BR"), "%.1f MB", n / 1048576f); }
}