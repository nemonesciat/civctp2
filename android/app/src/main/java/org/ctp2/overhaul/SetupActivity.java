package org.ctp2.overhaul;

import android.app.Activity;
import android.content.Intent;
import android.content.res.AssetManager;
import android.graphics.Color;
import android.net.Uri;
import android.os.Bundle;
import android.util.Log;
import android.util.TypedValue;
import android.view.Gravity;
import android.view.View;
import android.widget.Button;
import android.widget.LinearLayout;
import android.widget.ProgressBar;
import android.widget.TextView;

import java.io.BufferedReader;
import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.InputStreamReader;
import java.io.OutputStream;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.List;
import java.util.Locale;
import java.util.zip.ZipEntry;
import java.util.zip.ZipInputStream;

/**
 * Before the game: puts the game's data in its files folder.
 *
 * 1. The data the APK carries (assets/gamedata, see build_assets.ps1) is
 *    unpacked on the first start and after an update (its version changed).
 * 2. If the player's own Call to Power II files are missing (the open build
 *    carries only the overhaul's data), the player picks a zip of their game
 *    folder; its ctp2_data files and its music (Ogg tracks in a music
 *    folder) are copied in, without overwriting the overhaul's.
 * 3. The game starts.
 */
public class SetupActivity extends Activity {
    private static final String TAG = "CTP2Setup";
    private static final int PICK_ZIP = 1;
    /** A file only the player's own copy of the game has (a unit sprite). */
    private static final String OWN_FILES_MARK = "ctp2_data/default/graphics/sprites/GC000.SPR";

    private TextView mStatus;
    private ProgressBar mProgress;
    private Button mChoose;

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);

        LinearLayout layout = new LinearLayout(this);
        layout.setOrientation(LinearLayout.VERTICAL);
        layout.setGravity(Gravity.CENTER);
        layout.setBackgroundColor(Color.rgb(24, 18, 10));
        int pad = dp(32);
        layout.setPadding(pad, pad, pad, pad);

        TextView title = new TextView(this);
        title.setText("Call to Power II");
        title.setTextColor(Color.rgb(230, 205, 150));
        title.setTextSize(TypedValue.COMPLEX_UNIT_SP, 28);
        title.setGravity(Gravity.CENTER);
        layout.addView(title);

        mStatus = new TextView(this);
        mStatus.setTextColor(Color.rgb(225, 215, 195));
        mStatus.setTextSize(TypedValue.COMPLEX_UNIT_SP, 16);
        mStatus.setGravity(Gravity.CENTER);
        mStatus.setPadding(0, dp(24), 0, dp(16));
        layout.addView(mStatus);

        mProgress = new ProgressBar(this, null, android.R.attr.progressBarStyleHorizontal);
        layout.addView(mProgress, new LinearLayout.LayoutParams(dp(420), LinearLayout.LayoutParams.WRAP_CONTENT));

        mChoose = new Button(this);
        mChoose.setText("Choose game files (zip)");
        mChoose.setVisibility(View.GONE);
        mChoose.setOnClickListener(new View.OnClickListener() {
            @Override
            public void onClick(View v) {
                Intent pick = new Intent(Intent.ACTION_OPEN_DOCUMENT);
                pick.addCategory(Intent.CATEGORY_OPENABLE);
                pick.setType("*/*");
                pick.putExtra(Intent.EXTRA_MIME_TYPES, new String[] { "application/zip", "application/x-zip-compressed" });
                startActivityForResult(pick, PICK_ZIP);
            }
        });
        LinearLayout.LayoutParams buttonPlace = new LinearLayout.LayoutParams(
            LinearLayout.LayoutParams.WRAP_CONTENT, LinearLayout.LayoutParams.WRAP_CONTENT);
        buttonPlace.topMargin = dp(24);
        layout.addView(mChoose, buttonPlace);

        setContentView(layout);

        new Thread(new Runnable() {
            @Override
            public void run() {
                prepare();
            }
        }).start();
    }

    private File filesDir() {
        return getExternalFilesDir(null);
    }

    /** Unpacks the APK's data if needed, then starts the game or asks for the player's files. */
    private void prepare() {
        try {
            unpackAssets();
        } catch (IOException e) {
            Log.e(TAG, "unpacking failed", e);
            show("Could not unpack the game's data: " + e.getMessage(), false);
            return;
        }
        if (hasOwnFiles()) {
            startGame();
        } else {
            show("The game needs your own Call to Power II files.\n\n"
                + "Make a zip of your Call to Power II folder (the one with ctp2_data in it), "
                + "put it on this device, then choose it here.", true);
        }
    }

    private void unpackAssets() throws IOException {
        AssetManager assets = getAssets();
        List<String> files = new ArrayList<>();
        String version = "";
        try (BufferedReader list = new BufferedReader(new InputStreamReader(
                assets.open("gamedata/files.txt"), StandardCharsets.UTF_8))) {
            String line;
            while ((line = list.readLine()) != null) {
                line = line.replace("﻿", "").trim();
                if (line.isEmpty()) continue;
                if (line.startsWith("version ")) version = line.substring(8);
                else files.add(line);
            }
        }

        File mark = new File(filesDir(), "data.version");
        if (version.equals(readText(mark))) return;

        show("Unpacking the game's data...", false);
        byte[] buffer = new byte[1 << 16];
        for (int i = 0; i < files.size(); ++i) {
            String name = files.get(i);
            File target = new File(filesDir(), name);
            target.getParentFile().mkdirs();
            try (InputStream in = assets.open("gamedata/" + name);
                 OutputStream out = new FileOutputStream(target)) {
                int n;
                while ((n = in.read(buffer)) > 0) out.write(buffer, 0, n);
            }
            progress(i + 1, files.size());
        }
        new File(filesDir(), "save").mkdirs();
        writeText(mark, version);
    }

    private boolean hasOwnFiles() {
        // Case is not reliable in the player's copy.
        File mark = new File(filesDir(), OWN_FILES_MARK);
        if (mark.isFile()) return true;
        File folder = mark.getParentFile();
        String[] names = folder != null ? folder.list() : null;
        if (names == null) return false;
        for (String n : names) {
            if (n.equalsIgnoreCase(mark.getName())) return true;
        }
        return false;
    }

    @Override
    protected void onActivityResult(int requestCode, int resultCode, Intent data) {
        super.onActivityResult(requestCode, resultCode, data);
        if (requestCode != PICK_ZIP || resultCode != RESULT_OK || data == null || data.getData() == null) return;
        final Uri zip = data.getData();
        mChoose.setVisibility(View.GONE);
        new Thread(new Runnable() {
            @Override
            public void run() {
                importZip(zip);
            }
        }).start();
    }

    /** Copies the zip's ctp2_data files in, keeping the overhaul's own. */
    private void importZip(Uri zip) {
        show("Copying your game files...", false);
        int copied = 0;
        byte[] buffer = new byte[1 << 16];
        try (ZipInputStream in = new ZipInputStream(getContentResolver().openInputStream(zip))) {
            ZipEntry entry;
            while ((entry = in.getNextEntry()) != null) {
                if (entry.isDirectory()) continue;
                String name = entry.getName().replace('\\', '/');
                String lower = name.toLowerCase(Locale.ROOT);
                String relative;
                int at = lower.indexOf("ctp2_data/");
                int music = lower.lastIndexOf("music/");
                if (at >= 0) {
                    relative = "ctp2_data/" + name.substring(at + "ctp2_data/".length());
                } else if (music >= 0 && lower.endsWith(".ogg")) {
                    // The music: Ogg tracks in a music folder beside ctp2.exe.
                    relative = "music/" + name.substring(music + "music/".length());
                } else {
                    continue;
                }
                if (relative.contains("..") || relative.toLowerCase(Locale.ROOT).contains("/videos/")) continue;
                File target = new File(filesDir(), relative);
                if (existsIgnoringCase(target)) continue;   // the overhaul's version stays
                target.getParentFile().mkdirs();
                try (OutputStream out = new FileOutputStream(target)) {
                    int n;
                    while ((n = in.read(buffer)) > 0) out.write(buffer, 0, n);
                }
                ++copied;
                if (copied % 25 == 0) show("Copying your game files... " + copied, false);
            }
        } catch (IOException e) {
            Log.e(TAG, "import failed", e);
            show("Could not read that zip: " + e.getMessage() + "\n\nChoose another.", true);
            return;
        }

        if (hasOwnFiles()) {
            startGame();
        } else {
            show("That zip has no Call to Power II game files (no ctp2_data folder with the game's "
                + "graphics, " + copied + " files copied). Choose another.", true);
        }
    }

    private static boolean existsIgnoringCase(File file) {
        if (file.exists()) return true;
        File parent = file.getParentFile();
        String[] names = parent != null ? parent.list() : null;
        if (names == null) return false;
        for (String n : names) {
            if (n.equalsIgnoreCase(file.getName())) return true;
        }
        return false;
    }

    private void startGame() {
        runOnUiThread(new Runnable() {
            @Override
            public void run() {
                Intent game = new Intent(SetupActivity.this, CTP2Activity.class);
                startActivity(game);
                finish();
            }
        });
    }

    private void show(final String text, final boolean choose) {
        runOnUiThread(new Runnable() {
            @Override
            public void run() {
                mStatus.setText(text);
                mChoose.setVisibility(choose ? View.VISIBLE : View.GONE);
                mProgress.setVisibility(choose ? View.GONE : View.VISIBLE);
            }
        });
    }

    private void progress(final int done, final int total) {
        if (done % 20 != 0 && done != total) return;
        runOnUiThread(new Runnable() {
            @Override
            public void run() {
                mProgress.setMax(total);
                mProgress.setProgress(done);
            }
        });
    }

    private static String readText(File file) {
        try (BufferedReader in = new BufferedReader(new InputStreamReader(
                new java.io.FileInputStream(file), StandardCharsets.UTF_8))) {
            String line = in.readLine();
            return line != null ? line.trim() : "";
        } catch (IOException e) {
            return "";
        }
    }

    private static void writeText(File file, String text) throws IOException {
        try (OutputStream out = new FileOutputStream(file)) {
            out.write(text.getBytes(StandardCharsets.UTF_8));
        }
    }

    private int dp(int value) {
        return Math.round(TypedValue.applyDimension(TypedValue.COMPLEX_UNIT_DIP, value,
            getResources().getDisplayMetrics()));
    }
}
