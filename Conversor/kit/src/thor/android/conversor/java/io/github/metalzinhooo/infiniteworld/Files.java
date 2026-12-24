package io.github.metalzinhooo.infiniteworld;

import android.content.ContentProvider;
import android.content.ContentValues;
import android.database.Cursor;
import android.database.MatrixCursor;
import android.net.Uri;
import android.os.ParcelFileDescriptor;
import java.io.File;
import java.io.FileNotFoundException;

/** Lets Android's installer read the new version's .apk, and only that: "v1.7.2.apk" of the updates' folder. */
public class Files extends ContentProvider {
    static Uri of(File f) { return Uri.parse("content://" + Update.INSTALLER + ".arquivos/" + f.getName()); }
    private File file(Uri u) throws FileNotFoundException {
        String n = u.getLastPathSegment();
        File f = n != null && n.matches("v[0-9.]{1,15}\\.apk") ? new File(new File(getContext().getFilesDir(), "atualizacao"), n) : null;
        if (f == null || !f.isFile()) throw new FileNotFoundException(String.valueOf(u));
        return f;
    }
    @Override public boolean onCreate() { return true; }
    @Override public String getType(Uri u) { return "application/vnd.android.package-archive"; }
    @Override public ParcelFileDescriptor openFile(Uri u, String mode) throws FileNotFoundException {
        if (!"r".equals(mode)) throw new FileNotFoundException(mode);
        return ParcelFileDescriptor.open(file(u), 0x10000000 /* MODE_READ_ONLY */);
    }
    @Override public Cursor query(Uri u, String[] what, String w, String[] a, String s) {
        MatrixCursor c = new MatrixCursor(new String[] {"_display_name", "_size"});
        try { File f = file(u); c.addRow(new Object[] {f.getName(), f.length()}); } catch (FileNotFoundException e) { /* nothing to show */ }
        return c;
    }
    @Override public Uri insert(Uri u, ContentValues v) { return null; }
    @Override public int delete(Uri u, String w, String[] a) { return 0; }
    @Override public int update(Uri u, ContentValues v, String w, String[] a) { return 0; }
}
