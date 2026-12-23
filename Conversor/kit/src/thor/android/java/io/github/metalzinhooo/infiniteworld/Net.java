package io.github.metalzinhooo.infiniteworld;

import android.os.ParcelFileDescriptor;
import android.security.keystore.KeyGenParameterSpec;
import android.system.Os;
import android.system.OsConstants;
import android.util.Base64;
import android.util.Log;
import java.io.BufferedInputStream;
import java.io.DataInputStream;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.OutputStream;
import java.net.InetSocketAddress;
import java.net.Socket;
import java.security.KeyStore;
import java.security.MessageDigest;
import java.security.SecureRandom;
import javax.crypto.Cipher;
import javax.crypto.KeyGenerator;
import javax.crypto.SecretKey;
import javax.crypto.spec.GCMParameterSpec;
import javax.net.ssl.HttpsURLConnection;
import javax.net.ssl.SSLParameters;
import javax.net.ssl.SSLSocket;
import javax.net.ssl.SSLSocketFactory;

/** What the game's C code (runtime/netplay.c) asks of Android: the server's connection (a WebSocket over TLS, handed to
 *  it as a plain socket) and the account's key ciphered by the phone (so that the file is of no use elsewhere). */
final class Net {
    private static final String TAG = "InfiniteWorld";
    private static final SecureRandom RANDOM = new SecureRandom();

    /** a socket joined to wss://host/, -1: it could not be made */
    static int wss(String host) {
        Socket plain = new Socket();
        try {
            plain.connect(new InetSocketAddress(host, 443), 5000);
            plain.setSoTimeout(5000);
            plain.setTcpNoDelay(true);
            SSLSocket s = (SSLSocket) ((SSLSocketFactory) SSLSocketFactory.getDefault()).createSocket(plain, host, 443, true);
            SSLParameters p = s.getSSLParameters();
            p.setEndpointIdentificationAlgorithm("HTTPS");
            s.setSSLParameters(p);
            s.startHandshake();
            if (!HttpsURLConnection.getDefaultHostnameVerifier().verify(host, s.getSession())) throw new Exception("not the server's certificate");
            byte[] k = new byte[16];
            RANDOM.nextBytes(k);
            String key = Base64.encodeToString(k, Base64.NO_WRAP);
            OutputStream out = s.getOutputStream();
            out.write(("GET / HTTP/1.1\r\nHost: " + host + "\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Version: 13\r\n"
                + "Sec-WebSocket-Key: " + key + "\r\nngrok-skip-browser-warning: 1\r\n\r\n").getBytes("ISO-8859-1"));
            DataInputStream in = new DataInputStream(new BufferedInputStream(s.getInputStream(), 65536));
            StringBuilder h = new StringBuilder();
            while (h.indexOf("\r\n\r\n") < 0) {
                if (h.length() > 16384) throw new Exception("that is not the server");
                h.append((char) in.readUnsignedByte());
            }
            String want = Base64.encodeToString(MessageDigest.getInstance("SHA-1").digest((key + "258EAFA5-E914-47DA-95CA-C5AB0DC85B11").getBytes("ISO-8859-1")), Base64.NO_WRAP);
            if (!h.toString().startsWith("HTTP/1.1 101") || h.indexOf(want) < 0) throw new Exception(h.substring(0, h.indexOf("\r\n")));
            plain.setSoTimeout(0);           /* (a room may wait for hours) */
            s.setSoTimeout(0);
            ParcelFileDescriptor[] pair = ParcelFileDescriptor.createSocketPair();
            new Bridge(s, in, out, pair[1]).go();
            return pair[0].detachFd();
        } catch (Exception e) {
            Log.w(TAG, "online: the rooms' server: " + e);
            close(plain);
            return -1;
        }
    }

    /** what a server says of itself (Servidor/salas.py: STATUS), null: it does not answer */
    static long[] status(String at) {
        String[] w = ask(at, "STATUS\n");
        if (w == null || !w[0].equals("STATUS") || w.length < 9) return null;
        long[] r = new long[w.length - 1];
        try { for (int i = 0; i < r.length; i++) r[i] = Long.parseLong(w[i + 1]); } catch (NumberFormatException e) { return null; }
        return r;
    }
    /** the version the server takes online, when it is not this one; "": this will do, or it does not say */
    static String wanted(String at, String mine) {
        String[] w = ask(at, "LATEST\n");
        return w != null && w.length > 2 && w[0].equals("LATEST") && w[2].equals("1") && number(w[1]) > number(mine) ? w[1] : "";
    }
    private static long number(String v) {
        long n = 0;
        String[] p = v.split("\\.");
        try { for (int i = 0; i < 3; i++) n = n * 1000 + (i < p.length ? Integer.parseInt(p[i]) : 0); } catch (NumberFormatException e) { return 0; }
        return n;
    }
    private static String[] ask(String at, String what) {
        try {
            ParcelFileDescriptor f = null;
            Socket plain = null;
            if (at.startsWith("wss://")) {
                int fd = wss(at.substring(6).split("/")[0]);
                if (fd < 0) return null;
                f = ParcelFileDescriptor.adoptFd(fd);
            } else {
                String[] h = at.split(":");
                plain = new Socket();
                plain.connect(new InetSocketAddress(h[0], h.length > 1 ? Integer.parseInt(h[1]) : 7780), 5000);
                plain.setSoTimeout(5000);
            }
            final java.io.Closeable end = f != null ? f : plain;
            Thread late = new Thread(() -> { try { Thread.sleep(8000); close(end); } catch (InterruptedException e) { /* it came */ } });
            late.start();
            OutputStream out = f != null ? new FileOutputStream(f.getFileDescriptor()) : plain.getOutputStream();
            java.io.InputStream in = f != null ? new FileInputStream(f.getFileDescriptor()) : plain.getInputStream();
            out.write(what.getBytes("US-ASCII"));
            StringBuilder b = new StringBuilder();
            for (int c; (c = in.read()) > 0 && c != '\n' && b.length() < 200;) b.append((char) c);
            late.interrupt();
            close(end);
            return b.toString().trim().split(" ");
        } catch (Exception e) { Log.w(TAG, "online: " + e); return null; }
    }

    private static final class Bridge {
        private final SSLSocket s;
        private final DataInputStream in;
        private final OutputStream out;
        private final ParcelFileDescriptor game;
        Bridge(SSLSocket s, DataInputStream in, OutputStream out, ParcelFileDescriptor game) { this.s = s; this.in = in; this.out = out; this.game = game; }
        void go() {
            final Thread down = new Thread("online down") { @Override public void run() { down(); hang(); } };
            new Thread("online up") {
                @Override public void run() {
                    up();
                    hang();
                    try { down.join(); } catch (InterruptedException e) { /* it ends by itself */ }
                    close(game);
                }
            }.start();
            down.start();
        }
        /* both ways end together */
        private void hang() {
            try { Os.shutdown(game.getFileDescriptor(), OsConstants.SHUT_RDWR); } catch (Exception e) { /* done already */ }
            close(s);
        }
        private synchronized void send(int kind, byte[] b, int n) throws Exception {
            byte[] f = new byte[n + 14], mask = new byte[4];
            int at = 2;
            RANDOM.nextBytes(mask);
            f[0] = (byte) (0x80 | kind);
            if (n < 126) f[1] = (byte) (0x80 | n);
            else if (n < 65536) { f[1] = (byte) (0x80 | 126); f[2] = (byte) (n >> 8); f[3] = (byte) n; at = 4; }
            else { f[1] = (byte) (0x80 | 127); for (int i = 0; i < 4; i++) f[6 + i] = (byte) (n >> 24 - 8 * i); at = 10; }
            System.arraycopy(mask, 0, f, at, 4);
            at += 4;
            for (int i = 0; i < n; i++) f[at + i] = (byte) (b[i] ^ mask[i & 3]);
            out.write(f, 0, at + n);
            out.flush();
        }
        private void up() {                  /* the game's bytes to the server */
            byte[] b = new byte[65536];
            FileInputStream from = new FileInputStream(game.getFileDescriptor());
            try {
                for (int n; (n = from.read(b)) > 0;) send(2, b, n);
                send(8, new byte[] {3, (byte) 0xe8}, 2);
            } catch (Exception e) { /* it fell: the game sees its end */ }
        }
        private void down() {                /* the server's bytes to the game */
            FileOutputStream to = new FileOutputStream(game.getFileDescriptor());
            try {
                for (;;) {
                    int kind = in.readUnsignedByte() & 15, n = in.readUnsignedByte();
                    long len = n & 127;
                    if (len == 126) len = in.readUnsignedShort();
                    else if (len == 127) len = in.readLong();
                    if ((n & 128) != 0 || len < 0 || len > 1 << 24) return;
                    byte[] b = new byte[(int) len];
                    in.readFully(b);
                    if (kind == 8) return;
                    if (kind == 9) send(10, b, b.length);
                    else if (kind < 3) to.write(b);
                }
            } catch (Exception e) { /* the same */ }
        }
    }
    private static void close(java.io.Closeable c) { try { if (c != null) c.close(); } catch (Exception e) { /* gone already */ } }

    /* ---- the account's key, ciphered by one that never leaves the phone's key store */
    private static SecretKey key() throws Exception {
        KeyStore k = KeyStore.getInstance("AndroidKeyStore");
        k.load(null);
        SecretKey s = (SecretKey) k.getKey("online", null);
        if (s != null) return s;
        KeyGenerator g = KeyGenerator.getInstance("AES", "AndroidKeyStore");
        g.init(new KeyGenParameterSpec.Builder("online", 3 /* encrypt, decrypt */).setBlockModes("GCM").setEncryptionPaddings("NoPadding").build());
        return g.generateKey();
    }
    static String seal(String t) {
        try {
            Cipher c = Cipher.getInstance("AES/GCM/NoPadding");
            c.init(Cipher.ENCRYPT_MODE, key());
            byte[] b = c.doFinal(t.getBytes("UTF-8"));
            return hex(c.getIV()) + hex(b);
        } catch (Exception e) { Log.w(TAG, "online: the key store: " + e); return null; }
    }
    static String unseal(String hex) {
        try {
            byte[] b = new byte[hex.length() / 2];
            for (int i = 0; i < b.length; i++) b[i] = (byte) Integer.parseInt(hex.substring(2 * i, 2 * i + 2), 16);
            Cipher c = Cipher.getInstance("AES/GCM/NoPadding");
            c.init(Cipher.DECRYPT_MODE, key(), new GCMParameterSpec(128, b, 0, 12));
            return new String(c.doFinal(b, 12, b.length - 12), "UTF-8");
        } catch (Exception e) { Log.w(TAG, "online: the key store: " + e); return null; }
    }
    private static String hex(byte[] b) {
        StringBuilder s = new StringBuilder();
        for (byte v : b) s.append(Character.forDigit(v >> 4 & 15, 16)).append(Character.forDigit(v & 15, 16));
        return s.toString();
    }
    private Net() {}
}
