package io.github.metalzinhooo.infiniteworld;

import android.app.Activity;
import android.app.AlertDialog;
import android.content.Context;
import android.content.DialogInterface;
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
import android.widget.Button;
import android.widget.FrameLayout;
import android.widget.LinearLayout;
import android.widget.TextView;
import java.io.File;

/** The game, its buttons on the glass (Pad) and the keyboard for names, passwords and chat. The rest is in app_android.c. */
public class MainActivity extends Activity {
    static { System.loadLibrary("infinite-world"); }
    static native void start(String data, int disc);
    static native void top(Surface s);
    static native void pad(int buttons, int sticks);
    static native void pause(boolean on);
    static native boolean typing();          /* a text is being written in the game */
    static native void type(String s);       /* letters, "\b", "\n" (done) or "\u001b" (never mind) */
    static native String hud();              /* what an online match has to say, "": nothing */

    /* (called by app_android.c, from the game's threads) */
    static int wss(String host) { return Net.wss(host); }
    static String seal(String t) { return Net.seal(t); }
    static String unseal(String t) { return Net.unseal(t); }
    static void trouble(final String t) {
        final MainActivity a = self;
        if (a != null) a.ui.post(new Runnable() { @Override public void run() { a.stopped(t); } });
    }

    private static final int PICK = 1;
    private static final float[] SEEN = {.78f, .45f, 0};
    private static boolean started;
    private static MainActivity self;
    private final Handler ui = new Handler(Looper.getMainLooper());
    private FrameLayout root;
    private Game game;
    private Pad glass;
    private TextView line;
    private boolean writing;
    private int keys, axes, touched, seen, sticks = 0x80808080;

    @Override protected void onCreate(Bundle b) {
        super.onCreate(b);
        self = this;
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        getWindow().getAttributes().layoutInDisplayCutoutMode = 1 /* LAYOUT_IN_DISPLAY_CUTOUT_MODE_SHORT_EDGES */;
        getWindow().setSoftInputMode(0x30 /* SOFT_INPUT_ADJUST_NOTHING */);
        seen = getPreferences(MODE_PRIVATE).getInt("buttons", 0) % SEEN.length;
        root = new FrameLayout(this);
        root.setBackgroundColor(0xFF000000);
        setContentView(root);
        String saved = getPreferences(MODE_PRIVATE).getString("disc", null);
        if (new File(getExternalFilesDir(null), "disc.iso").exists()) play(-1);
        else if (saved == null || !open(Uri.parse(saved))) ask(null);
    }

    /* ---- the disc */
    private void ask(String problem) {
        LinearLayout l = new LinearLayout(this);
        l.setOrientation(LinearLayout.VERTICAL);
        l.setGravity(Gravity.CENTER);
        TextView t = new TextView(this);
        t.setTextSize(20);
        t.setTextColor(0xFFFFFFFF);
        t.setGravity(Gravity.CENTER);
        t.setPadding(40, 0, 40, 40);
        t.setText(problem != null ? problem : "Escolha a sua c\u00f3pia do jogo em .iso\n(Infinite World, vers\u00e3o USA), na pasta Downloads");
        Button k = new Button(this);
        k.setText("Escolher o .iso");
        k.setOnClickListener(new View.OnClickListener() {
            @Override public void onClick(View v) { startActivityForResult(new Intent("android.intent.action.OPEN_DOCUMENT").addCategory("android.intent.category.OPENABLE").setType("*/*")
                .putExtra("android.provider.extra.INITIAL_URI", Uri.parse("content://com.android.externalstorage.documents/document/primary%3ADownload")), PICK); }
        });
        l.addView(t);
        l.addView(k, new LinearLayout.LayoutParams(-2, -2));
        root.removeAllViews();
        root.addView(l, new FrameLayout.LayoutParams(-1, -1));
    }
    @Override protected void onActivityResult(int req, int res, Intent d) {
        if (req != PICK || res != RESULT_OK || d == null || d.getData() == null || started) return;
        Uri u = d.getData();
        try { getContentResolver().takePersistableUriPermission(u, 1 /* read */); } catch (SecurityException e) { /* this time only */ }
        if (open(u)) getPreferences(MODE_PRIVATE).edit().putString("disc", u.toString()).apply();
        else ask("Este arquivo n\u00e3o \u00e9 o Infinite World USA (SLUS-21842).\nEscolha outro .iso");
    }
    private boolean open(Uri u) {
        try {
            ParcelFileDescriptor f = getContentResolver().openFileDescriptor(u, "r");
            if (f == null) return false;
            if (!isGame(f)) { f.close(); return false; }
            play(f.detachFd());
            return true;
        } catch (Exception e) { return false; }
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
        glass = new Pad(this, new Pad.Out() { @Override public void pad(int b) { touched = b; send(); } });
        glass.see(SEEN[seen]);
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
        start(getExternalFilesDir(null).getPath(), disc);
    }
    /* the keyboard comes and goes as the game asks; the line of the match */
    private void look() {
        boolean on = started && typing();
        if (on != writing) {
            writing = on;
            if (on) release();
            glass.setVisibility(on ? View.INVISIBLE : View.VISIBLE);
            InputMethodManager k = (InputMethodManager) getSystemService(Context.INPUT_METHOD_SERVICE);
            if (on) { game.requestFocus(); k.restartInput(game); k.showSoftInput(game, 0); }
            else { k.hideSoftInputFromWindow(game.getWindowToken(), 0); hide(getWindow().getDecorView()); }
        }
        if (started) {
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

    /* ---- Back: the app's own menu (it does not close a fight) */
    private void menu() {
        new AlertDialog.Builder(this).setTitle("Infinite World Online")
            .setItems(new CharSequence[] {"Bot\u00f5es: " + (seen == 0 ? "normais" : seen == 1 ? "transparentes" : "escondidos"), "Fechar o jogo"}, new DialogInterface.OnClickListener() {
                @Override public void onClick(DialogInterface d, int i) {
                    if (i == 1) { finish(); return; }
                    seen = (seen + 1) % SEEN.length;
                    getPreferences(MODE_PRIVATE).edit().putInt("buttons", seen).apply();
                    glass.see(SEEN[seen]);
                    menu();
                }
            }).setNegativeButton("Voltar ao jogo", null).show();
    }
    private void stopped(String t) {
        new AlertDialog.Builder(this).setTitle("O jogo parou").setMessage(t).setCancelable(false).setPositiveButton("Fechar", new DialogInterface.OnClickListener() {
            @Override public void onClick(DialogInterface d, int i) { finish(); }
        }).show();
    }

    /* ---- the buttons, as the PS2's */
    private void send() { if (started) pad(keys | axes | touched, sticks); }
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
            if (down && e.getRepeatCount() == 0) { if (writing) type("\u001b"); else menu(); }
            return true;
        }
        if (b != 0) { keys = down ? keys | b : keys & ~b; send(); return true; }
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
