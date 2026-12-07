package org.ctp2.overhaul;

import org.libsdl.app.SDLActivity;

/** The game: SDL's activity, loading the game's native libraries. */
public class CTP2Activity extends SDLActivity {
    @Override
    protected String[] getLibraries() {
        return new String[] { "SDL2", "SDL2_image", "SDL2_mixer", "main" };
    }
}
