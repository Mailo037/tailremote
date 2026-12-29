package com.tailremote.viewer;

import android.content.ContentProvider;
import android.content.ContentValues;
import android.database.Cursor;
import android.database.MatrixCursor;
import android.net.Uri;
import android.os.ParcelFileDescriptor;
import android.provider.OpenableColumns;
import android.webkit.MimeTypeMap;

import java.io.File;
import java.io.FileNotFoundException;

public class ApkFileProvider extends ContentProvider {
    public static final String AUTHORITY = "com.tailremote.viewer.apkprovider";
    public static final String UPDATE_FILE_NAME = "TailRemote-update.apk";
    public static final Uri UPDATE_URI = Uri.parse("content://" + AUTHORITY + "/" + UPDATE_FILE_NAME);

    private static final String CLIPBOARD_PREFIX = "clipboard/";

    public static File getUpdateFile(android.content.Context context) {
        File dir = new File(context.getCacheDir(), "updates");
        if (!dir.exists()) {
            dir.mkdirs();
        }
        return new File(dir, UPDATE_FILE_NAME);
    }

    public static File getClipboardDir(android.content.Context context) {
        File dir = new File(context.getCacheDir(), "clipboard");
        if (!dir.exists()) dir.mkdirs();
        return dir;
    }

    public static File getClipboardFile(android.content.Context context, String name) {
        if (name == null || !name.matches("[A-Za-z0-9._-]{1,220}")) return null;
        File dir = getClipboardDir(context);
        File file = new File(dir, name);
        try {
            return file.getCanonicalPath().startsWith(dir.getCanonicalPath() + File.separator) ? file : null;
        } catch (Exception ignored) {
            return null;
        }
    }

    public static Uri getClipboardUri(String name) {
        return Uri.parse("content://" + AUTHORITY + "/" + CLIPBOARD_PREFIX + name);
    }

    @Override
    public boolean onCreate() {
        return true;
    }

    @Override
    public String getType(Uri uri) {
        if (uri != null && uri.getPath() != null && uri.getPath().startsWith("/" + CLIPBOARD_PREFIX)) {
            String name = uri.getLastPathSegment();
            String type = MimeTypeMap.getSingleton().getMimeTypeFromExtension(
                    MimeTypeMap.getFileExtensionFromUrl(name == null ? "" : name));
            return type == null ? "application/octet-stream" : type;
        }
        return "application/vnd.android.package-archive";
    }

    @Override
    public Cursor query(Uri uri, String[] projection, String selection, String[] selectionArgs, String sortOrder) {
        if (getContext() == null) return null;
        File file = fileForUri(uri);
        if (file == null || !file.isFile()) return null;
        String[] cols = (projection != null && projection.length > 0)
                ? projection
                : new String[] { OpenableColumns.DISPLAY_NAME, OpenableColumns.SIZE };
        MatrixCursor cursor = new MatrixCursor(cols, 1);
        Object[] row = new Object[cols.length];
        for (int i = 0; i < cols.length; i++) {
            if (OpenableColumns.DISPLAY_NAME.equals(cols[i])) {
                row[i] = file.getName();
            } else if (OpenableColumns.SIZE.equals(cols[i])) {
                row[i] = file.length();
            } else {
                row[i] = null;
            }
        }
        cursor.addRow(row);
        return cursor;
    }

    @Override
    public ParcelFileDescriptor openFile(Uri uri, String mode) throws FileNotFoundException {
        if (getContext() == null) {
            throw new FileNotFoundException("No context");
        }
        File file = fileForUri(uri);
        if (file == null || !file.isFile()) {
            throw new FileNotFoundException("Update APK not found");
        }
        return ParcelFileDescriptor.open(file, ParcelFileDescriptor.MODE_READ_ONLY);
    }

    private File fileForUri(Uri uri) {
        if (getContext() == null || uri == null) return null;
        String path = uri.getPath();
        if (path != null && path.startsWith("/" + CLIPBOARD_PREFIX)) {
            return getClipboardFile(getContext(), uri.getLastPathSegment());
        }
        return getUpdateFile(getContext());
    }

    @Override
    public Uri insert(Uri uri, ContentValues values) {
        return null;
    }

    @Override
    public int delete(Uri uri, String selection, String[] selectionArgs) {
        return 0;
    }

    @Override
    public int update(Uri uri, ContentValues values, String selection, String[] selectionArgs) {
        return 0;
    }
}
