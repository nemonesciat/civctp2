package org.ctp2.overhaul;

import android.graphics.Color;
import android.graphics.drawable.GradientDrawable;
import android.os.Bundle;
import android.util.TypedValue;
import android.view.Gravity;
import android.view.KeyEvent;
import android.view.View;
import android.widget.Button;
import android.widget.RelativeLayout;

import org.libsdl.app.SDLActivity;

/** The game: SDL's activity, loading the game's native libraries. */
public class CTP2Activity extends SDLActivity {
    @Override
    protected String[] getLibraries() {
        return new String[] { "SDL2", "SDL2_image", "SDL2_mixer", "main" };
    }

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        if (mLayout != null) {
            addMenuButton();
        }
    }

    /**
     * A Menu button at the top of the screen, over the empty middle of the
     * game's menu bar: it presses Escape, which opens the game menu (save,
     * load, options, quit) on the map and closes the top window elsewhere.
     * Android's Back gesture is not dependable for this (gesture navigation).
     */
    private void addMenuButton() {
        Button menu = new Button(this);
        menu.setText("Menu");
        menu.setAllCaps(false);
        menu.setTextSize(TypedValue.COMPLEX_UNIT_SP, 14);
        menu.setTextColor(Color.rgb(40, 28, 10));
        menu.setPadding(dp(14), 0, dp(14), 0);
        menu.setMinWidth(0);
        menu.setMinimumWidth(0);
        menu.setMinHeight(0);
        menu.setMinimumHeight(0);
        menu.setGravity(Gravity.CENTER);

        GradientDrawable look = new GradientDrawable();
        look.setColor(Color.argb(220, 225, 210, 180));
        look.setStroke(dp(1), Color.rgb(110, 85, 45));
        look.setCornerRadius(dp(6));
        menu.setBackground(look);

        menu.setOnClickListener(new View.OnClickListener() {
            @Override
            public void onClick(View v) {
                SDLActivity.onNativeKeyDown(KeyEvent.KEYCODE_ESCAPE);
                SDLActivity.onNativeKeyUp(KeyEvent.KEYCODE_ESCAPE);
            }
        });

        RelativeLayout.LayoutParams where = new RelativeLayout.LayoutParams(
            RelativeLayout.LayoutParams.WRAP_CONTENT, dp(36));
        where.addRule(RelativeLayout.ALIGN_PARENT_TOP);
        where.addRule(RelativeLayout.CENTER_HORIZONTAL);
        where.topMargin = dp(2);
        mLayout.addView(menu, where);
    }

    private int dp(int value) {
        return Math.round(TypedValue.applyDimension(TypedValue.COMPLEX_UNIT_DIP, value,
            getResources().getDisplayMetrics()));
    }
}
