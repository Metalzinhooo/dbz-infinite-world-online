package io.github.metalzinhooo.infiniteworld;

import android.app.Activity;
import android.content.Context;
import android.content.SharedPreferences;
import android.content.Intent;
import android.net.Uri;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.os.ParcelFileDescriptor;
import android.system.Os;
import android.text.InputType;
import android.view.Gravity;
import android.view.InputDevice;
import android.view.KeyEvent;
import android.view.MotionEvent;
import android.view.Surface;
import android.view.SurfaceHolder;
import android.view.SurfaceView;
import android.view.View;
import android.view.WindowManager;
import android.view.inputmethod.BaseInputConnection;
import android.view.inputmethod.EditorInfo;
import android.view.inputmethod.InputConnection;
import android.view.inputmethod.InputMethodManager;
import android.widget.FrameLayout;
import android.widget.LinearLayout;
import android.widget.TextView;
import java.io.BufferedReader;
import java.io.File;
import java.io.FileReader;

/** The game, its buttons on the glass (Pad) and the keyboard for names, passwords and chat. The rest is in app_android.c. */
public class MainActivity extends Activity {
    static { System.loadLibrary("infinite-world"); }
    static native void start(String data, int disc);
    static native void top(Surface s);
    static native void pad(int glass, int keys, int sticks);
    static native void touch(float x, float y, int down);   /* over the picture, 0 to 1 */
    static native int screen();              /* 1 a screen of the port's is up, 2 a fight is being fought */
    static volatile int now;                 /* (screen(), ten times a second) */
    static native void pause(boolean on);
    static native boolean typing();          /* a text is being written in the game */
    static native void type(String s);       /* letters, "\b", "\n" (done) or "\u001b" (never mind) */
    static native String about();            /* the online protocol and the usual server: "6 wss://..." */
    static native String hud();              /* what an online match has to say, "": nothing */

    /* (called by app_android.c, from the game's threads) */
    static int wss(String host) { return Net.wss(host); }
    static String seal(String t) { return Net.seal(t); }
    static String unseal(String t) { return Net.unseal(t); }
    static void open(final String url) {     /* in the browser, or the app it belongs to */
        final MainActivity a = self;
        if (a != null) a.ui.post(new Runnable() { @Override public void run() {
            if (url.equals(Update.PAGE)) { a.update(); return; }       /* (the game's own window of a new version: runtime/ui.c) */
            try { a.startActivity(new android.content.Intent("android.intent.action.VIEW", android.net.Uri.parse(url))); }
            catch (Exception e) { android.widget.Toast.makeText(a, url, android.widget.Toast.LENGTH_LONG).show(); }
        } });
    }
    static void trouble(final String t) {
        final MainActivity a = self;
        if (a != null) a.ui.post(new Runnable() { @Override public void run() { a.stopped(t); } });
    }

    private static final int PICK = 1;
    private static boolean started;
    private static MainActivity self;
    private final Handler ui = new Handler(Looper.getMainLooper());
    private FrameLayout root;
    private Game game;
    private Pad glass;
    private TextView line;
    private boolean writing;
    private Home home;
    private Editor editor;
    private View menu;
    private News news;
    private int keys, axes, touched, sticks = 0x80808080;

    @Override protected void onCreate(Bundle b) {
        super.onCreate(b);
        self = this;
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        getWindow().getAttributes().layoutInDisplayCutoutMode = 1 /* LAYOUT_IN_DISPLAY_CUTOUT_MODE_SHORT_EDGES */;
        getWindow().setSoftInputMode(0x30 /* SOFT_INPUT_ADJUST_NOTHING */);
        root = new FrameLayout(this);
        root.setBackgroundColor(0xFF000000);
        setContentView(root);
        home();
        if ("play".equals(getIntent().getStringExtra("do"))) go();      /* (tests) */
    }

    /* ---- the launcher (Home), and what it asks */
    private void home() {
        root.removeAllViews();
        home = new Home(this);
        root.addView(home, Look.whole());
    }
    SharedPreferences prefs() { return getPreferences(MODE_PRIVATE); }
    File data() { return getExternalFilesDir(null); }
    boolean hasDisc() { return new File(data(), "disc.iso").exists() || prefs().getString("disc", null) != null; }
    String discName() {
        String s = prefs().getString("disc", null);
        if (new File(data(), "disc.iso").exists()) return "disc.iso, na pasta de dados do app.";
        if (s == null) return "Nenhum escolhido ainda. Vers\u00e3o USA, SLUS-21842.";
        s = Uri.decode(s);
        return s.substring(Math.max(s.lastIndexOf('/'), s.lastIndexOf(':')) + 1);
    }
    String version() { try { return getPackageManager().getPackageInfo(getPackageName(), 0).versionName; } catch (Exception e) { return "?"; } }
    int proto() { return Integer.parseInt(about().split(" ")[0]); }
    int count(String folder) { String[] l = new File(data(), folder).list(); return l == null ? 0 : l.length; }
    private String setting(String key) {     /* (online.txt: the ONLINE pages' own file) */
        try (BufferedReader r = new BufferedReader(new FileReader(new File(data(), "online.txt")))) {
            for (String l; (l = r.readLine()) != null;) if (l.startsWith(key + "=") && l.length() > key.length() + 1) return l.substring(key.length() + 1).trim();
        } catch (Exception e) { /* none yet */ }
        return null;
    }
    String account() {
        if (new File(data(), "online-id.txt").length() < 8) return "nenhuma";
        String n = setting("name");
        return n == null ? "entrou" : n;
    }
    interface Heard { void said(long[] r); }
    /** the server's STATUS: protocol, (its kind), players, rooms, lobbies, matches, season, its end; null: not there */
    String wanted = "";                      /* (a version newer than this, that the server asks for) */
    void askVersion(final Runnable found) {
        String s = setting("server");
        final String at = s != null ? s : about().split(" ")[1], mine = version();
        new Thread(() -> { final String v = Net.wanted(at, mine); ui.post(() -> { boolean other = !v.equals(wanted); wanted = v; if (other) found.run();
            if (other && !v.isEmpty() && !started && !v.equals(prefs().getString("told", ""))) { prefs().edit().putString("told", v).apply(); update(); } }); }, "version").start();
    }
    /** the window of the new version. The installer, the other app, brings it and makes the game again over this one */
    void update() {
        if (news != null) return;
        final String mine = version();
        new Thread(() -> {
            Update.Info i = null;
            try { i = Update.look(mine); } catch (Exception e) { android.util.Log.w("InfiniteWorld", "update: " + e); }
            final Update.Info up = i != null ? i : new Update.Info(wanted);
            ui.post(() -> { if (news != null || isDestroyed()) return; if (up.v.isEmpty()) page(); else show(up, mine); });
        }, "update").start();
    }
    private void show(Update.Info up, String mine) {
        shut();
        if (glass != null) release();
        up.size = 0;                         /* (the installer tells its own) */
        news = new News(new Look(this), up, mine, new News.Host() {
            @Override public void main(int st) {
                if (st != News.OFFER) { hide(); return; }
                try { startActivity(new Intent(Update.ASK).setClassName(Update.INSTALLER, "io.github.metalzinhooo.infiniteworld.Converter")); hide(); }
                catch (Exception e) { news.to(News.WRONG, "O Instalador Infinite World n\u00e3o est\u00e1 neste celular. Se voc\u00ea fez o jogo no PC, atualize pelo launcher de l\u00e1 e instale o .apk novo por cima.", "ENTENDI"); }
            }
            @Override public void other(int st) { if (st == News.WRONG) page(); hide(); }
            @Override public void hide() { if (news != null) leave(); }
        });
        root.addView(news, Look.whole());
    }
    private void leave() { root.removeView(news); news = null; if (game != null) game.requestFocus(); }
    void askServer(final Heard h) {
        String s = setting("server");
        final String at = s != null ? s : about().split(" ")[1];
        new Thread(() -> { final long[] r = Net.status(at); ui.post(() -> h.said(r)); }, "server").start();
    }
    void page() {
        try { startActivity(new Intent("android.intent.action.VIEW", Uri.parse(Update.PAGE))); } catch (Exception e) { tell("Sem navegador", "github.com/Metalzinhooo/dbz-infinite-world-online"); }
    }
    void pick() {
        try {
            startActivityForResult(new Intent("android.intent.action.OPEN_DOCUMENT").addCategory("android.intent.category.OPENABLE").setType("*/*")
                .putExtra("android.provider.extra.INITIAL_URI", Uri.parse("content://com.android.externalstorage.documents/document/primary%3ADownload")), PICK);
        } catch (Exception e) { tell("Sem seletor de arquivos", "Copie o .iso para " + data().getPath() + "/disc.iso"); }
    }
    void go() {
        String saved = prefs().getString("disc", null);
        if (new File(data(), "disc.iso").exists()) play(-1);
        else if (saved == null) pick();
        else {
            int f = open(Uri.parse(saved));
            if (f >= 0) play(f); else home.say("O .iso n\u00e3o est\u00e1 mais l\u00e1. Escolha de novo em Arquivos.");
        }
    }
    /** a message of the app's own */
    void tell(String title, String t) {
        Look k = new Look(this);
        LinearLayout l = k.box(false);
        l.addView(k.title(title, 18, Look.HOT));
        l.addView(k.text(t, 14, Look.DIM, false), k.at(-1, -2, 0, 0, 8));
        TextView b = k.button("Fechar", true, this::shut);
        l.addView(b, k.at(-1, k.px(46), 0, 0, 16));
        over(k, l, 420);
    }
    private void over(Look k, LinearLayout l, int w) {
        shut();
        l.setPadding(k.px(20), k.px(18), k.px(20), k.px(18));
        l.setBackground(Look.shape(0xFA1E2C3E, k.px(14), Look.FRAME, k.px(2.5f)));
        l.setClickable(true);
        FrameLayout f = new FrameLayout(this);
        f.setBackgroundColor(0xA0000000);
        f.setOnClickListener(v -> shut());
        f.addView(l, new FrameLayout.LayoutParams(k.px(w), -2, Gravity.CENTER));
        root.addView(menu = f, Look.whole());
    }
    private void shut() { if (menu != null) root.removeView(menu); menu = null; }

    /* ---- the buttons' editor, over the launcher or the game */
    void edit() {
        shut();
        if (editor != null) return;
        if (started) root.removeView(glass);
        Pad p = started ? glass : new Pad(this, prefs(), b -> {});
        release();
        editor = new Editor(this, p, !started, this::edited);
        root.addView(editor, Look.whole());
    }
    private void edited() {
        if (editor == null) return;
        editor.end();
        root.removeView(editor);
        editor = null;
        if (started) root.addView(glass, root.indexOfChild(line), Look.whole());
    }
    private void cancelEdit() { if (started) glass.load(); edited(); }

    /* ---- the disc */
    @Override protected void onActivityResult(int req, int res, Intent d) {
        if (req != PICK || res != RESULT_OK || d == null || d.getData() == null || started) return;
        Uri u = d.getData();
        try { getContentResolver().takePersistableUriPermission(u, 1 /* read */); } catch (SecurityException e) { /* this time only */ }
        int f = open(u);
        if (f < 0) { home.say("Este arquivo n\u00e3o \u00e9 o Infinite World USA (SLUS-21842). Escolha outro."); return; }
        try { ParcelFileDescriptor.adoptFd(f).close(); } catch (Exception e) { /* only a look */ }
        prefs().edit().putString("disc", u.toString()).apply();
        home.say(null);
    }
    private int open(Uri u) {                /* the game's disc to read, -1: it is not one */
        try {
            ParcelFileDescriptor f = getContentResolver().openFileDescriptor(u, "r");
            if (f != null && isGame(f)) return f.detachFd();
            if (f != null) f.close();
        } catch (Exception e) { /* gone, or not allowed any more */ }
        return -1;
    }
    private static boolean isGame(ParcelFileDescriptor f) throws Exception {   /* the disc's first folder names the program */
        byte[] b = new byte[2048], d = new byte[2048];
        if (Os.pread(f.getFileDescriptor(), b, 0, 2048, 16 * 2048L) != 2048 || b[1] != 'C' || b[2] != 'D') return false;
        long at = ((b[158] & 255) | (b[159] & 255) << 8 | (b[160] & 255) << 16 | (long) (b[161] & 255) << 24) * 2048;
        Os.pread(f.getFileDescriptor(), d, 0, 2048, at);
        return new String(d, "ISO-8859-1").contains("SLUS_218.42");
    }

    /* ---- the screen */
    private void play(int disc) {
        root.removeAllViews();
        game = new Game(this);
        root.addView(new Wide(this, game), new FrameLayout.LayoutParams(-1, -1));
        home = null;
        glass = new Pad(this, prefs(), b -> { touched = b; send(); });
        root.addView(glass, new FrameLayout.LayoutParams(-1, -1));
        line = new TextView(this);
        line.setTextSize(11);
        line.setTextColor(0xFFFFFFFF);
        line.setShadowLayer(3, 0, 1, 0xFF000000);
        root.addView(line, new FrameLayout.LayoutParams(-2, -2, Gravity.BOTTOM | Gravity.CENTER_HORIZONTAL));
        game.requestFocus();
        look();
        if (started) return;
        started = true;
        Options.apply(this);
        start(getExternalFilesDir(null).getPath(), disc);
    }
    /* the keyboard comes and goes as the game asks; the line of the match */
    private void look() {
        boolean on = started && typing();
        if (on != writing) {
            writing = on;
            if (on) release();
            InputMethodManager k = (InputMethodManager) getSystemService(Context.INPUT_METHOD_SERVICE);
            if (on) { game.requestFocus(); k.restartInput(game); k.showSoftInput(game, 0); }
            else { k.hideSoftInputFromWindow(game.getWindowToken(), 0); hide(getWindow().getDecorView()); }
        }
        if (started) {
            now = screen();
            int see = on || (now & 1) != 0 ? View.INVISIBLE : View.VISIBLE;     /* (the port's screens take the finger themselves) */
            if (glass.getVisibility() != see) { touched = 0; glass.release(); send(); glass.setVisibility(see); }
            String t = hud();
            if (!t.contentEquals(line.getText())) line.setText(t);
        }
        ui.postDelayed(new Runnable() { @Override public void run() { look(); } }, 100);
    }
    private static final class Game extends SurfaceView implements SurfaceHolder.Callback {
        Game(Context c) {
            super(c);
            android.util.DisplayMetrics d = c.getResources().getDisplayMetrics();
            int h = Math.min(1080, Math.min(d.widthPixels, d.heightPixels)) & ~7;      /* (the game draws at this size) */
            getHolder().setFixedSize(h * 16 / 9, h);
            getHolder().addCallback(this);
            setFocusableInTouchMode(true);
        }
        @Override public void surfaceCreated(SurfaceHolder h) {}
        @Override public void surfaceChanged(SurfaceHolder h, int f, int w, int hh) { top(h.getSurface()); }
        @Override public void surfaceDestroyed(SurfaceHolder h) { top(null); }
        @Override public boolean onTouchEvent(MotionEvent e) {
            int a = e.getActionMasked();
            touch(e.getX(0) / Math.max(1, getWidth()), e.getY(0) / Math.max(1, getHeight()), a == MotionEvent.ACTION_UP || a == MotionEvent.ACTION_CANCEL ? 0 : 1);
            return true;
        }
        @Override public boolean onKeyPreIme(int k, KeyEvent e) {       /* (Back would only put the keyboard away, the text still open) */
            if (k != KeyEvent.KEYCODE_BACK || !typing()) return super.onKeyPreIme(k, e);
            if (e.getAction() == KeyEvent.ACTION_DOWN && e.getRepeatCount() == 0) type("\u001b");
            return true;
        }
        @Override public boolean onCheckIsTextEditor() { return true; }
        @Override public InputConnection onCreateInputConnection(EditorInfo e) {
            e.inputType = InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_VARIATION_VISIBLE_PASSWORD | InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS;
            e.imeOptions = EditorInfo.IME_ACTION_DONE | EditorInfo.IME_FLAG_NO_FULLSCREEN | EditorInfo.IME_FLAG_NO_EXTRACT_UI;
            return new BaseInputConnection(this, false) {
                @Override public boolean commitText(CharSequence t, int at) { type(t.toString()); return true; }
                @Override public boolean setComposingText(CharSequence t, int at) { return true; }
                @Override public boolean finishComposingText() { return true; }
                @Override public boolean deleteSurroundingText(int before, int after) { for (int i = 0; i < before; i++) type("\b"); return true; }
                @Override public boolean performEditorAction(int a) { type("\n"); return true; }
            };
        }
    }
    private static final class Wide extends FrameLayout {   /* 16:9, black round it */
        private final View v;
        Wide(Context c, View v) { super(c); this.v = v; addView(v, new FrameLayout.LayoutParams(-1, -1)); }
        @Override protected void onLayout(boolean ch, int l, int t, int r, int b) {
            int w = r - l, h = b - t, vw = Math.min(w, h * 16 / 9), vh = vw * 9 / 16;
            v.layout((w - vw) / 2, (h - vh) / 2, (w + vw) / 2, (h + vh) / 2);
        }
    }
    static void hide(View v) {
        v.setSystemUiVisibility(View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY | View.SYSTEM_UI_FLAG_FULLSCREEN | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION
            | View.SYSTEM_UI_FLAG_LAYOUT_STABLE | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN | View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION);
    }
    @Override public void onWindowFocusChanged(boolean on) {
        super.onWindowFocusChanged(on);
        if (on) hide(getWindow().getDecorView()); else release();
    }
    @Override protected void onStart() { super.onStart(); if (started) pause(false); }
    @Override protected void onStop() { super.onStop(); release(); if (started) pause(true); }
    @Override protected void onDestroy() { super.onDestroy(); if (started) System.exit(0); }   /* (the game's threads never end) */

    /* ---- Back, during the game: the app's own menu (it does not close a fight) */
    private void menu() {
        Look k = new Look(this);
        LinearLayout l = k.box(false);
        l.addView(k.title("Infinite World Online", 18, Look.HOT));
        l.addView(k.button("Voltar ao jogo", true, this::shut), k.at(-1, k.px(48), 0, 0, 14));
        l.addView(k.button("Editar bot\u00f5es", false, this::edit), k.at(-1, k.px(48), 0, 0, 9));
        l.addView(k.text("Transpar\u00eancia dos bot\u00f5es", 12.5f, Look.DIM, false), k.at(-2, -2, 0, 0, 12));
        l.addView(k.choice(new String[] {"Nenhuma", "Normal", "Forte", "Escondidos"}, prefs().getInt(Pad.SEEN, 1), i -> { prefs().edit().putInt(Pad.SEEN, i).apply(); glass.load(); }), k.at(-2, -2, 0, 0, 5));
        l.addView(k.button("Fechar o jogo", false, this::finish), k.at(-1, k.px(48), 0, 0, 14));
        over(k, l, 340);
    }
    @Override public void onBackPressed() {  /* (the launcher's) */
        if (news != null) leave(); else if (menu != null) shut(); else if (editor != null) cancelEdit(); else super.onBackPressed();
    }
    private void stopped(String t) {
        tell("O jogo parou", t);
    }

    /* ---- the buttons, as the PS2's */
    private void send() { if (started) pad(touched, keys | axes, sticks); }
    private static int bit(int k) {
        switch (k) {
            case KeyEvent.KEYCODE_DPAD_UP: return Pad.UP;
            case KeyEvent.KEYCODE_DPAD_RIGHT: return Pad.RIGHT;
            case KeyEvent.KEYCODE_DPAD_DOWN: return Pad.DOWN;
            case KeyEvent.KEYCODE_DPAD_LEFT: return Pad.LEFT;
            case KeyEvent.KEYCODE_BUTTON_Y: return Pad.TRIANGLE;
            case KeyEvent.KEYCODE_BUTTON_B: return Pad.CIRCLE;
            case KeyEvent.KEYCODE_BUTTON_A: return Pad.CROSS;
            case KeyEvent.KEYCODE_BUTTON_X: return Pad.SQUARE;
            case KeyEvent.KEYCODE_BUTTON_L1: return Pad.L1;
            case KeyEvent.KEYCODE_BUTTON_R1: return Pad.R1;
            case KeyEvent.KEYCODE_BUTTON_L2: return Pad.L2;
            case KeyEvent.KEYCODE_BUTTON_R2: return Pad.R2;
            case KeyEvent.KEYCODE_BUTTON_THUMBL: return 0x200;     // (L3 e R3: so o convite de um amigo os usa)
            case KeyEvent.KEYCODE_BUTTON_THUMBR: return 0x400;
            case KeyEvent.KEYCODE_BUTTON_START: return Pad.START;
            case KeyEvent.KEYCODE_BUTTON_SELECT: return Pad.SELECT;
            default: return 0;
        }
    }
    @Override public boolean dispatchKeyEvent(KeyEvent e) {
        int b = bit(e.getKeyCode());
        boolean down = e.getAction() == KeyEvent.ACTION_DOWN;
        if (!started) return super.dispatchKeyEvent(e);
        if (e.getKeyCode() == KeyEvent.KEYCODE_BACK) {
            if (down && e.getRepeatCount() == 0) { if (writing) type("\u001b"); else if (news != null) leave(); else if ((now & 1) != 0) type("\u001b"); else if (menu != null) shut(); else if (editor != null) cancelEdit(); else menu(); }
            return true;
        }
        if (b != 0) { glass.rest(); keys = down ? keys | b : keys & ~b; send(); return true; }
        if (!writing) return super.dispatchKeyEvent(e);
        if (down) {                          /* (a keyboard plugged in, or one on the glass that sends keys) */
            int c = e.getUnicodeChar();
            if (e.getKeyCode() == KeyEvent.KEYCODE_DEL) type("\b");
            else if (e.getKeyCode() == KeyEvent.KEYCODE_ENTER) type("\n");
            else if (c >= ' ') type(String.valueOf((char) c));
        }
        return true;
    }
    /* a stick's axis, -1..1, with its dead zone (the device's own "flat", at least 0.15) */
    private static float stick(MotionEvent e, InputDevice d, int a) {
        InputDevice.MotionRange r = d == null ? null : d.getMotionRange(a, e.getSource());
        if (r == null) return 0;
        float v = e.getAxisValue(a);
        return Math.abs(v) < Math.max(0.15f, r.getFlat()) ? 0 : v;
    }
    private static int byte8(float v) { return Math.max(0, Math.min(255, Math.round(128 + v * 128))); }
    /* a trigger, 0..1: on LTRIGGER / BRAKE (0..1) or, on pads with no such axes, on Z / RZ (-1 at rest) */
    private static float trigger(MotionEvent e, InputDevice d, int a, int b, int z) {
        float v = Math.max(e.getAxisValue(a), e.getAxisValue(b));
        if (d != null && d.getMotionRange(a) == null && d.getMotionRange(b) == null && d.getMotionRange(z) != null) {
            InputDevice.MotionRange r = d.getMotionRange(z);
            v = (e.getAxisValue(z) - r.getMin()) / Math.max(1e-6f, r.getRange());
        }
        return v;
    }
    @Override public boolean dispatchGenericMotionEvent(MotionEvent e) {
        if (!started || (e.getSource() & InputDevice.SOURCE_JOYSTICK) != InputDevice.SOURCE_JOYSTICK) return super.dispatchGenericMotionEvent(e);
        InputDevice d = e.getDevice();
        float x = e.getAxisValue(MotionEvent.AXIS_HAT_X), y = e.getAxisValue(MotionEvent.AXIS_HAT_Y);
        axes = (y < -0.5f ? Pad.UP : 0) | (x > 0.5f ? Pad.RIGHT : 0) | (y > 0.5f ? Pad.DOWN : 0) | (x < -0.5f ? Pad.LEFT : 0);
        if (trigger(e, d, MotionEvent.AXIS_LTRIGGER, MotionEvent.AXIS_BRAKE, MotionEvent.AXIS_Z) > 0.3f) axes |= Pad.L2;
        if (trigger(e, d, MotionEvent.AXIS_RTRIGGER, MotionEvent.AXIS_GAS, MotionEvent.AXIS_RZ) > 0.3f) axes |= Pad.R2;
        /* the right stick: Z / RZ on pads whose triggers have their own axes, else RX / RY (Z / RZ are then the triggers) */
        boolean own = d == null || d.getMotionRange(MotionEvent.AXIS_LTRIGGER) != null || d.getMotionRange(MotionEvent.AXIS_BRAKE) != null
            || d.getMotionRange(MotionEvent.AXIS_RX) == null;
        int rx = own ? MotionEvent.AXIS_Z : MotionEvent.AXIS_RX, ry = own ? MotionEvent.AXIS_RZ : MotionEvent.AXIS_RY;
        sticks = byte8(stick(e, d, rx)) | byte8(stick(e, d, ry)) << 8 | byte8(stick(e, d, MotionEvent.AXIS_X)) << 16 | byte8(stick(e, d, MotionEvent.AXIS_Y)) << 24;
        if (axes != 0 || sticks != 0x80808080) glass.rest();
        send();
        return true;
    }
    /* nothing stays held when the game's window loses the buttons (a system panel, a call) */
    private void release() {
        keys = axes = touched = 0;
        sticks = 0x80808080;
        if (glass != null) glass.release();
        send();
    }
}
