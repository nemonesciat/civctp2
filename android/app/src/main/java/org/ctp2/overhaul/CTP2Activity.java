package org.ctp2.overhaul;

import android.content.ClipData;
import android.content.Intent;
import android.database.Cursor;
import android.net.Uri;
import android.os.Bundle;
import android.provider.OpenableColumns;
import android.util.Log;
import android.view.inputmethod.InputMethodManager;

import java.io.File;
import java.io.FileOutputStream;
import java.io.InputStream;
import java.io.OutputStream;

import org.libsdl.app.SDLActivity;

/**
 * The game: SDL's activity, loading the game's native libraries.
 *
 * Play by text: at the end of an email game's turn the game calls
 * shareTurn with the saved turn, which goes to Android's share sheet
 * (TurnProvider gives the file to the chosen app); a turn file opened from a
 * message (ACTION_VIEW or ACTION_SEND, see the manifest) is copied to the
 * game's save folder and handed to the game to load (nativeTurnReceived).
 */
public class CTP2Activity extends SDLActivity {
    private static final String TAG = "CTP2";

    @Override
    protected String[] getLibraries() {
        return new String[] { "SDL2", "SDL2_image", "SDL2_mixer", "main" };
    }

    /** A turn file copied to path; the game loads it at its next step. */
    private static native void nativeTurnReceived(String path);

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        receiveTurn(getIntent());
    }

    @Override
    protected void onNewIntent(Intent intent) {
        super.onNewIntent(intent);
        setIntent(intent);
        receiveTurn(intent);
    }

    /**
     * Called by the game (any thread) when a text field takes or loses the
     * keyboard focus. SDL shows the on-screen keyboard only for the window it
     * thinks has the keyboard focus, which it has not learnt on Android (the
     * activity's focus comes before the game's window): nothing appeared.
     */
    public static void setKeyboardShown(boolean shown) {
        if (shown) {
            SDLActivity.showTextInput(0, 0, 1, 1);
            return;
        }
        if (mSingleton == null) return;
        mSingleton.runOnUiThread(new Runnable() {
            @Override
            public void run() {
                if (mSurface == null) return;
                // The window's token (SDL's text box is a private class).
                InputMethodManager imm = (InputMethodManager) mSingleton.getSystemService(INPUT_METHOD_SERVICE);
                imm.hideSoftInputFromWindow(mSurface.getWindowToken(), 0);
                mScreenKeyboardShown = false;
                mSurface.requestFocus();
            }
        });
    }

    /** Called by the game (any thread): offers the saved turn to the share sheet. */
    public void shareTurn(final String path, final String text) {
        runOnUiThread(new Runnable() {
            @Override
            public void run() {
                try {
                    File file = new File(path);
                    Uri uri = TurnProvider.uriFor(CTP2Activity.this, file);
                    Intent send = new Intent(Intent.ACTION_SEND);
                    send.setType(TurnProvider.MIME_TYPE);
                    send.putExtra(Intent.EXTRA_STREAM, uri);
                    send.putExtra(Intent.EXTRA_TEXT, text);
                    send.setClipData(ClipData.newRawUri(file.getName(), uri));
                    send.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION);
                    Intent chooser = Intent.createChooser(send, "Send your turn");
                    // Not to this game itself (it takes turn files in).
                    chooser.putExtra(Intent.EXTRA_EXCLUDE_COMPONENTS, new android.content.ComponentName[] {
                        new android.content.ComponentName(CTP2Activity.this, CTP2Activity.class) });
                    startActivity(chooser);
                } catch (Exception e) {
                    Log.e(TAG, "sharing the turn failed", e);
                }
            }
        });
    }

    private void receiveTurn(Intent intent) {
        if (intent == null) return;
        Uri uri = null;
        if (Intent.ACTION_VIEW.equals(intent.getAction())) {
            uri = intent.getData();
        } else if (Intent.ACTION_SEND.equals(intent.getAction())) {
            uri = intent.getParcelableExtra(Intent.EXTRA_STREAM);
        }
        if (uri == null) return;

        try {
            File folder = new File(getExternalFilesDir(null), "save/games");
            folder.mkdirs();
            File target = new File(folder, safeName(displayName(uri)));
            // Through a file beside it: the turn may be that very file (one
            // of this game's own turns opened again), which writing to it
            // directly would empty before it is read.
            File part = new File(folder, target.getName() + ".part");
            try (InputStream in = getContentResolver().openInputStream(uri);
                 OutputStream out = new FileOutputStream(part)) {
                byte[] buffer = new byte[65536];
                int n;
                while ((n = in.read(buffer)) > 0) {
                    out.write(buffer, 0, n);
                }
            }
            if (!part.renameTo(target)) {
                target.delete();
                if (!part.renameTo(target)) {
                    throw new java.io.IOException("cannot replace " + target);
                }
            }
            Log.i(TAG, "turn received: " + target);
            nativeTurnReceived(target.getAbsolutePath());
        } catch (Exception e) {
            Log.e(TAG, "receiving the turn failed", e);
        }
    }

    private String displayName(Uri uri) {
        try (Cursor c = getContentResolver().query(uri,
                new String[] { OpenableColumns.DISPLAY_NAME }, null, null, null)) {
            if (c != null && c.moveToFirst() && !c.isNull(0)) {
                return c.getString(0);
            }
        } catch (Exception ignored) {
        }
        String last = uri.getLastPathSegment();
        return last != null ? last : "Received turn.c2g";
    }

    /** A plain file name ending in .c2g. */
    private static String safeName(String name) {
        String clean = name.replaceAll("[^A-Za-z0-9 ._@()-]", "_").trim();
        if (clean.isEmpty()) clean = "Received turn";
        if (!clean.toLowerCase().endsWith(".c2g")) clean += ".c2g";
        return clean;
    }
}
