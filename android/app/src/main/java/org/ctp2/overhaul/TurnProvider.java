package org.ctp2.overhaul;

import android.content.ContentProvider;
import android.content.ContentValues;
import android.content.Context;
import android.database.Cursor;
import android.database.MatrixCursor;
import android.net.Uri;
import android.os.ParcelFileDescriptor;
import android.provider.OpenableColumns;

import java.io.File;
import java.io.FileNotFoundException;
import java.io.IOException;

/**
 * Gives a saved turn to the app it is shared with (play by text): read only,
 * files under the game's save folder, by a content URI the share grants
 * access to. Without a dependency on AndroidX's FileProvider.
 */
public class TurnProvider extends ContentProvider {
    static final String AUTHORITY = "org.ctp2.overhaul.turns";
    /** What a turn file is sent as; messaging apps take any file this way. */
    static final String MIME_TYPE = "application/octet-stream";

    static Uri uriFor(Context context, File file) throws IOException {
        File root = saveRoot(context);
        String path = file.getCanonicalPath();
        String rootPath = root.getCanonicalPath() + File.separator;
        if (!path.startsWith(rootPath)) {
            throw new IOException("not in the save folder: " + path);
        }
        return new Uri.Builder().scheme("content").authority(AUTHORITY)
            .encodedPath("/" + Uri.encode(path.substring(rootPath.length()), "/")).build();
    }

    private static File saveRoot(Context context) {
        return new File(context.getExternalFilesDir(null), "save");
    }

    private File fileFor(Uri uri) throws FileNotFoundException {
        try {
            File root = saveRoot(getContext());
            File file = new File(root, uri.getPath()).getCanonicalFile();
            if (!file.getPath().startsWith(root.getCanonicalPath() + File.separator) || !file.isFile()) {
                throw new FileNotFoundException(uri.toString());
            }
            return file;
        } catch (IOException e) {
            throw new FileNotFoundException(uri.toString());
        }
    }

    @Override
    public boolean onCreate() {
        return true;
    }

    @Override
    public ParcelFileDescriptor openFile(Uri uri, String mode) throws FileNotFoundException {
        return ParcelFileDescriptor.open(fileFor(uri), ParcelFileDescriptor.MODE_READ_ONLY);
    }

    @Override
    public Cursor query(Uri uri, String[] projection, String selection, String[] selectionArgs, String sortOrder) {
        File file;
        try {
            file = fileFor(uri);
        } catch (FileNotFoundException e) {
            return null;
        }
        String[] columns = projection != null ? projection
            : new String[] { OpenableColumns.DISPLAY_NAME, OpenableColumns.SIZE };
        MatrixCursor cursor = new MatrixCursor(columns, 1);
        Object[] row = new Object[columns.length];
        for (int i = 0; i < columns.length; ++i) {
            if (OpenableColumns.DISPLAY_NAME.equals(columns[i])) row[i] = file.getName();
            else if (OpenableColumns.SIZE.equals(columns[i])) row[i] = file.length();
        }
        cursor.addRow(row);
        return cursor;
    }

    @Override
    public String getType(Uri uri) {
        return MIME_TYPE;
    }

    @Override
    public Uri insert(Uri uri, ContentValues values) {
        throw new UnsupportedOperationException();
    }

    @Override
    public int delete(Uri uri, String selection, String[] selectionArgs) {
        throw new UnsupportedOperationException();
    }

    @Override
    public int update(Uri uri, ContentValues values, String selection, String[] selectionArgs) {
        throw new UnsupportedOperationException();
    }
}
