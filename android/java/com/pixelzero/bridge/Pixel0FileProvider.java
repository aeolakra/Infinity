package com.pixelzero.bridge;

import android.content.ContentProvider;
import android.content.ContentValues;
import android.content.Context;
import android.database.Cursor;
import android.database.MatrixCursor;
import android.net.Uri;
import android.os.ParcelFileDescriptor;
import android.provider.OpenableColumns;
import android.webkit.MimeTypeMap;

import java.io.File;
import java.io.FileNotFoundException;
import java.util.Locale;

public class Pixel0FileProvider extends ContentProvider {
    public static Uri uriForPath(Context ctx, String path) {
        return new Uri.Builder()
            .scheme("content")
            .authority(ctx.getPackageName() + ".fileprovider")
            .appendPath("file")
            .appendQueryParameter("path", path)
            .build();
    }

    public static String mimeForPath(String path) {
        if (path == null) return "*/*";
        int dot = path.lastIndexOf('.');
        if (dot >= 0 && dot + 1 < path.length()) {
            String ext = path.substring(dot + 1).toLowerCase(Locale.ROOT);
            String mime = MimeTypeMap.getSingleton().getMimeTypeFromExtension(ext);
            if (mime != null && !mime.isEmpty()) return mime;
        }
        return "*/*";
    }

    private File resolveFile(Uri uri) {
        if (uri == null) return null;
        String p = uri.getQueryParameter("path");
        if (p == null || p.isEmpty()) return null;
        File f = new File(p);
        return f.exists() ? f : null;
    }

    @Override
    public boolean onCreate() {
        return true;
    }

    @Override
    public Cursor query(Uri uri, String[] projection, String selection, String[] selectionArgs, String sortOrder) {
        File f = resolveFile(uri);
        if (f == null) return null;
        String[] cols = (projection != null && projection.length > 0)
            ? projection
            : new String[]{OpenableColumns.DISPLAY_NAME, OpenableColumns.SIZE};
        MatrixCursor cursor = new MatrixCursor(cols, 1);
        Object[] row = new Object[cols.length];
        for (int i = 0; i < cols.length; i++) {
            if (OpenableColumns.DISPLAY_NAME.equals(cols[i])) {
                row[i] = f.getName();
            } else if (OpenableColumns.SIZE.equals(cols[i])) {
                row[i] = f.length();
            } else {
                row[i] = null;
            }
        }
        cursor.addRow(row);
        return cursor;
    }

    @Override
    public String getType(Uri uri) {
        String p = uri != null ? uri.getQueryParameter("path") : null;
        return mimeForPath(p);
    }

    @Override
    public ParcelFileDescriptor openFile(Uri uri, String mode) throws FileNotFoundException {
        File f = resolveFile(uri);
        if (f == null) throw new FileNotFoundException("File not found: " + uri);
        return ParcelFileDescriptor.open(f, ParcelFileDescriptor.MODE_READ_ONLY);
    }

    @Override public Uri insert(Uri uri, ContentValues values) { return null; }
    @Override public int delete(Uri uri, String selection, String[] selectionArgs) { return 0; }
    @Override public int update(Uri uri, ContentValues values, String selection, String[] selectionArgs) { return 0; }
}
