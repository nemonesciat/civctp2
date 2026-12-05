# High resolution, UI scaling and widescreen

Plan for Phase 2 of the [roadmap](../OVERHAUL.md): making CTP2 look right on today's
screens (1080p to 4K, 16:9 and wider). Status: **step 1 done** (options in `userprofile.txt`; a graphics-screen option is still to do).

## How the engine draws today

Verified in the code (SDL build):

- **One fixed-size frame.** The game draws everything into a single 16-bit (565) image
  of the chosen resolution. Each frame, `aui_SDLUI::SDLDrawScreen` uploads it to a
  texture and SDL scales it to the window (`ui/aui_sdl/aui_sdlui.cpp`,
  `SDL_RenderSetLogicalSize`). Fullscreen uses the desktop resolution, so a 1024x768
  game on a 4K screen is stretched about 2.8x, with black bars at the sides.
- **Always smooth filtering.** The stretch uses linear filtering, so the picture is
  blurry at every size.
- **Resolution choice.** `ScreenResWidth`/`ScreenResHeight` in `userprofile.txt`, picked
  from the display's modes (`ctp/display.cpp`). Any mode at least 600 pixels high is
  allowed, including 16:9 and 21:9 ones. There's no "use my desktop resolution" option.
- **No UI scaling.** Layouts (`ctp2_data/.../uidata/layouts/*.ldl`) use fixed pixel
  positions and sizes, or percentages. Windows can be anchored left, right or centre.
  There is no scale factor; at higher resolutions the interface just gets smaller.
- **Fonts** are Arial and Times New Roman (TrueType, FreeType 1) at 6–10 pt and 96 dpi.
  That is 8 to 13 pixels: readable at 1024x768, tiny at 4K.
- **Text alignment.** Button text is centred by default (`aui_textbase.cpp`). Vertical
  centring uses the font's maximum ascent and descent over its 256 glyphs
  (`aui_bitmapfont.cpp`); measured for the game's Arial and Times fonts at 13 and 26
  pixels, that lands within half a pixel of optical (cap-height) centring, so the
  engine's centring itself is fine. Misaligned text comes from layouts and dialogs that
  place text at hard-coded offsets, and from button art whose bevel is lopsided.
- **Widescreen.** At a 16:9 resolution the map uses the full width, but the interface
  stays sized for 4:3. The control panel is a fixed 800-pixel strip anchored
  bottom-right; most windows are centred at their 1x size, and some sit at
  hard-coded positions. Several dialogs check resolution thresholds in code
  (`messagewin.cpp`, `statswindow.cpp`, `radarwindow.cpp` and others).
- **Map zoom** has 7 levels, from 48 to 96-pixel tiles; the default is the largest, so
  you can zoom out but not in.

## Steps

### 1. Sharp scaling (done, `feature/sharp-scaling`)

Two new `userprofile.txt` options:

| Option | Effect |
|---|---|
| `SharpScaling=Yes` | Scale the frame with nearest-neighbour instead of linear filtering: crisp pixels. |
| `IntegerScaling=Yes` | Scale only by whole numbers (2x, 3x), with a border if the screen isn't an exact multiple. |

On a 3840x2160 screen, **1920x1080 with `SharpScaling=Yes`** gives an exact 2x scale:
every game pixel becomes a sharp 2x2 block that fills the screen, 16:9, with no blur
and no borders. At 2560x1440, 1280x720 does the same. Default behaviour is unchanged.

Both are also switches on the Graphics options screen (**Sharp Scaling** and
**Whole-Number Scaling Only**), and take effect at once.

Still to do in this step:
- A "desktop resolution / N" choice, so players don't have to work out the size.

### 2. Widescreen layout fixes

Checked in game at 1920x1080 (2026-12-04): windows centre correctly and the top bar,
minimap and control panel anchor to the screen edges. What still looks 4:3 is the size
of the interface (original pixel size) and the 800x600 menu screens on black, which
step 3 addresses. A top-bar drop-down menu was seen staying on screen after closing;
not yet reproduced. A closer map zoom touches many places that assume 96-pixel tiles
are the largest (`k_ZOOM_LARGEST` paths in `tiledmap.cpp`, `tiledraw.cpp`), so it waits.

- Let the control panel span the screen width, or centre it; today it's fixed at
  800 pixels at the bottom right (`controlpanelwindow.cpp`, `controlpanel.cpp`).
- Review the hard-coded resolution checks in `ui/interface/*` so 16:9 and 21:9 sizes
  get sensible positions.
- Remove the `x >= 224` minimum on centred windows (`ctp2_Window.cpp`), a leftover from
  an old 4:3 layout.
- Add a zoom-in level above 96-pixel tiles, so a high-resolution map isn't only ever
  zoomed out.

### 3. UI scale factor with HD art

The game renders at the screen's real resolution (for example 3840x2160) while all
interface code keeps working in **logical pixels** (1920x1080 at `UIScale=2`). Only
the lowest drawing layer knows about the difference, the way operating systems handle
high-DPI screens.

Why at the surface level rather than in the layouts: the interface code has hundreds
of hard-coded pixel offsets (`ui/interface/*`), and the mouse, dirty rectangles and
LDL layouts all share one coordinate system. Scaling layouts would mean finding every
offset by hand. Scaling surfaces leaves all of that untouched.

Design:
- **`UIScale`** in `userprofile.txt` (1 or 2; default 1, which changes nothing).
  `ScreenResWidth`/`Height` become the real render size; `g_ScreenWidth`/`Height`
  and the UI's size are the logical size, real size / `UIScale`.
- **`CursorScale`** in `userprofile.txt`: the mouse cursor's size in percent of its
  art, apart from the interface's: 100 normal (the default, also at `UIScale=2`, where
  it looks right with the 2x interface), 75 smaller, 150 larger; any other value is
  normal. Also a switch on the Graphics options screen ("Cursor: Normal" / "Smaller" /
  "Larger"), applied at once. See "The mouse cursor" below.
- **`PlayIntroMovie`** in `userprofile.txt` (Yes/No; default Yes): No skips the intro
  movie at startup and goes straight to the main menu, as the `nointromovie` command
  line option does. Also a switch on the Graphics options screen ("Play Intro Movie:
  On" / "Off"); saved when the window closes, it takes effect at the next start.
- **Surfaces carry a scale** (`aui_Surface::Scale()`, real pixels per logical pixel).
  Their buffer, `Width()`, `Height()` and `Pitch()` stay in real pixels.
- **The blitter takes logical rectangles** and converts them with each surface's
  scale. When source and destination scales differ (a 1x image onto a 2x window, or
  a 2x HD image onto a 1x surface) it scales the pixels, keeping chroma keys.
- **The screen** (primary and secondary surfaces, SDL texture) is at the real size.
  The mouse position from SDL is divided by `UIScale`.
- **Text**: fonts are rendered at `points x scale` for scaled surfaces, so text is
  drawn natively at the real resolution, not enlarged.
- **Art**: the image loader loads the HD version of an image (see below) as a
  scale-2 surface when one exists, and the original otherwise; the blitter enlarges
  originals on the fly.
- **Direct pixel drawing** (about 30 files lock a surface and write pixels: lines and
  frames in `primitives.cpp`, the radar map, sprites, text fields) is converted one by
  one: either it learns the scale, or it draws into a 1x surface that is then blitted.
- **The map** draws in its own map pixels and is enlarged into a real-size
  background window by a display factor; zoomed out at `UIScale=2` it draws at the
  real resolution. See "The map at real resolution" below.

Increments, each safe to merge because `UIScale=1` behaves exactly as before:
1. **Done** (`feature/ui-scale`). Plumbing: `UIScale`, surface scale, scale-aware
   blitter, a real-size screen with 1x windows enlarged on the way to it, mouse
   mapping, an enlarged cursor. No slowdown noticed at 4K.
2. **Done** (`feature/ui-scale-text`). Interface windows at real resolution; text
   drawn natively from a font at twice the point size, placed by the original layout.
   Lines, frames, bevels, icons and other direct pixel drawing go through
   `ScaledDraw` (`ui/aui_utils/scaleddraw.h`): they draw at 1x on a reduced copy and
   only the pixels they change are written back, enlarged.
3. **Done** (`feature/ui-scale-hd-art`). HD art: each image gets its HD version from
   `ctp2_data/hd2x/` as a companion surface (`aui_Surface::HiRes`), which the blitter
   uses on 2x surfaces. Code that reads image pixels directly keeps the original.
4. The remaining direct pixel drawing, screen by screen; label alignment audit
   (centre on the button face where the bevel is lopsided).
5. The map at real resolution (`feature/map-zoom`).

Risks: some direct pixel code will only show up as glitches in testing. Known gaps:
the text on the startup splash screen; movies inside windows (wonder movies) may be
placed wrongly.

### The mouse cursor

SDL draws the cursor (a hardware cursor where the system has one), made in
`aui_SDLMouse::ActivateCursor` (`ui/aui_sdl/aui_sdlmouse.cpp`) at the size `CursorScale`
asks for:
- Normal (100): the original art as it is, at every `UIScale`.
- Smaller (75) and larger (150): resampled from the HD cursor (2x) when it is
  installed, otherwise from the original, by area averaging weighted by opacity:
  each new pixel is the mean of the part of the art it covers, so the edges come out
  anti-aliased without darkening, and no pixel is wider than its neighbours. From the
  HD art both sizes are reductions (by 0.375 and 0.75), so they stay sharp.
- The hotspot is the pixel under the centre of the original hotspot pixel, scaled.

Cursors get their HD art at every `UIScale` (other images only at `UIScale=2`), so the
size can change at once without a restart. To check the art, `cursordump:<folder>` on
the command line saves every cursor at every size as a BMP with alpha, named
`<art>_p<percent>_ui<UIScale>_hs<hotspot x>-<hotspot y>.bmp`.

**Trying it:** set the resolution to the screen's (for example `ScreenResWidth=3840`,
`ScreenResHeight=2160`) and `UIScale=2` in `userprofile.txt`, and install the HD art
(below). The interface then has the same layout as 1920x1080, drawn at 4K.

### Text

`aui_BitmapFont` (`ui/aui_common/aui_bitmapfont.cpp`, FreeType 1.3.1 with its TrueType
hinting) draws all interface text.

- **Layout at the real size.** At `UIScale` S > 1 a line is laid out in real pixels
  with the advances of the font at S times the size, which is the font that is drawn
  (`LayoutFont`). Before, the glyphs of the large font were placed at the doubled pen
  positions of the 1x font. Hinting at 13 pixels makes the 1x advances about 6% too
  narrow for the large glyphs, so letters crowded or touched ("Thi s", "Po wer"). The
  pen goes back to logical pixels only for the caller, rounded up, and measuring
  (wrapping, truncation with "...", centring, `GetStringWidth`) runs through the same
  `RenderLine` as drawing, so they agree. At `UIScale=1` the layout is unchanged.
- **Exact 2x size.** The scaled font has exactly S times the pixels per em of the
  original (`TT_Set_Instance_PixelSizes`). From the point size alone the two sizes
  were rounded separately: 10 points at 96 dpi is 13 pixels, but 20 points is 27, not
  26, which made 2x text about 4% wider than its 1x layout.
- **Kerning** from the font's `kern` table (format 0), at the layout size, in pixels:
  "To", "AV", "Wa", "y." and so on. It changes widths by a pixel here and there, at 1x
  too.
- **Smoother edges.** FreeType 1 renders only 5 levels of grey (2x2 samples). Glyphs
  are now rendered at 4 times the size (8x8 samples with FreeType's own 2x2) and
  averaged down: 65 levels. Hinted stems and edges stay on whole pixels, so they stay
  sharp. Glyphs are blended into the 16-bit surface channel by channel, with 8-bit
  coverage and rounding (before: 5-bit, truncated). The glyph cache keeps a few rows
  above and below the line, so anti-aliased edges past the font's rounded ascent and
  descent are not cut off.
- **Fonts**: the game's own copies of Times New Roman and Arial
  (`ctp2_data/default/uidata/fonts`, 1990s versions with full hinting), found before
  the Windows fonts folder. Most fields use Times New Roman Bold 10 pt
  (`CTP2_STANDARD_FONT` in `ctp_template.ldl`).
- **FreeType 2** would add sub-pixel positioning and lighter hinting, but it means a
  new bundled library for both builds (Windows and autotools) and CI, and the results
  above already look clean at 4K. Not done.
- **Shadows**: `bool shadowfont` with `fontshadowcolor*` in a layout draws the text
  again 1 logical pixel down and right, under it. A light shadow on the main menu's
  disclaimer was tried (samples in `local/visual-samples/text/`, if present). At 1x it
  smudges the small text, so it was left out. The disclaimer's lines 2 and 3 are now
  justified against each other at x 450 (`spnewgame.ldl`), so they never touch,
  whatever the text's width.

Checked 2026-12-04 with `menushots` and `uishots` frame dumps (main menu, message box,
Great Library, city window), at 3840x2160 with `UIScale=2` and at 1920x1080 with
`UIScale=1`. At 4K the spacing is even and the edges smooth, and text wraps inside its
boxes (the library text wraps a word earlier where the real width needs it). At 1x the
frames look the same as before: identical layout, apart from kerning, and slightly
smoother curves.

### The map at real resolution

The map's drawing code (`gfx/tilesys`, `gfx/spritesys`) can only shrink the art:
it draws tiles 48 to 96 pixels wide (scale 0.5 to 1.0, the *render zoom levels*,
`k_ZOOM_SMALLEST`..`k_ZOOM_LARGEST`), with separate unscaled fast paths at 1.0.
Rather than teach some 60 drawing functions to enlarge, the map gets a **display
factor** D (1, 2 or 4):

- The map draws into its own surfaces in **map pixels**, at a render zoom level,
  exactly as before. On the way into the background window the mix is enlarged by
  D (`TiledMap::PresentMix`, whole-pixel copies of the dirty rectangles only), so a
  map pixel covers D real pixels. With UIScale S, map pixels = logical pixels x S / D.
- A **view zoom level** (what the zoom buttons, keys and mouse wheel step through)
  is a render level plus D, chosen as the smallest D whose map tile the art can be
  drawn at. Tile widths in logical pixels:

  | Tile width (logical) | UIScale 1 | UIScale 2 |
  |---|---|---|
  | 24 .. 44 | - | real 48 .. 88, D = 1 (full detail) |
  | 48 | D = 1 | real 96, D = 1 (full detail) |
  | 56 .. 96 (96 is the default) | D = 1 | D = 2, as before |
  | 144, 192 | 72 / 96 map pixels, D = 2 | D = 4 |

- At UIScale 1 and D = 1 the background window's surface is the mix, as it always
  was; otherwise the map mixes into a surface of its own (`GetMixSurface`).
- Everything inside the map (tile positions, sprites, dirty rectangles,
  `g_backgroundViewport`) stays in map pixels. Conversions happen at the edges:
  `PresentMix` (mix to window), `PlaceBackground` (the window's position, one tile
  left of and above the screen, now set absolutely for each view zoom instead of
  being nudged relative to the previous level), the mouse (`GetMousePos`, `Click`,
  `Drop`) and `MapToLogical` for interface windows placed next to a tile (help
  tile, special attack, tile improvement tracker).
- The map surfaces are the screen in map pixels plus the old margins, which are
  there for the largest map tile (96 map pixels at every D); they are reallocated
  when D changes.
- The city and resource maps still set the render level to 1.0 (or 0.5) for a
  moment and draw into their own surfaces; `SetZoomLevel` no longer moves the
  background window, and `RecalculateViewRect` keeps giving them the view as at
  D = S.

Limits: lines and unit decorations drawn into the map (borders, paths, heralds and
their stack numbers, health bars, the fortify "F") scale with it; the mouse
resolves to map pixels (2 logical pixels when D is 2 at UIScale 1).

**Map labels** (`feature/map-text`, `gfx/tilesys/maplabelcanvas.h`). City labels
(name, population, growth and production boxes, their icons), army names and other
`DrawSomeText` text, chat lines, cell text and the scenario editor's start location
labels keep their interface size at every zoom level. They are laid out in *label
pixels*, logical interface pixels (label = map pixels x D / S), on a
`MapLabelCanvas`; anchors convert with `ToLabel`, dirty rectangles back with `ToMap`:
- D = 1: drawn into the map's mix. At UIScale 1 the canvas is the map surface
  itself, exactly as before. At UIScale 2 (the full detail levels) it is a view of
  the mix's pixels with UI scale 2, as an interface window: text natively from the
  font at twice the point size, frames and icons enlarged through `ScaledDraw`;
  label boxes and fog shadows are painted on the real pixels so map and text under
  them stay sharp.
- D > 1 (the enlarged levels, among them the default 96 level at UIScale 2): the
  labels are not drawn into the map at all but on the background window's surface
  (real resolution, scale S) right after `PresentMix` has enlarged the mix into it
  (`DrawLabelsOnWindow`), in logical pixels: crisp like the interface. City labels
  are laid out there from the map's state; `DrawSomeText` over the mix (army names,
  unit labels) is collected in each frame's `RepaintSprites` (`m_postTexts`, moved
  along by `OffsetSprites` when the map scrolls a step) and drawn there, as is the
  chat. As the mix then never holds labels, the window under them is always the
  enlarged mix: the rectangles drawn on are presented again by the next
  `PresentMix` (`m_lastLabelRects`), which clears them before they are drawn anew,
  and labels are clipped to the part of the window the mix covers. Panning moves the
  window with its labels; a scroll step re-presents everything.
- Cell text (drawn into the map surface) and the start location labels stay in the
  mix; when D > S they use a stand-in D / S times as large that is averaged back:
  the right size, but soft.
Unit decorations (heralds and their stack numbers, health bars, the fortify "F")
and city walls are art and scale with the map. The map font itself is unchanged,
so `InfoBar` and the city screen's work map, which share it, are not affected.

**Smooth scrolling** (`TiledMap::PanView`). The map still scrolls by whole tile
columns and half rows (`ScrollMap`), but what is less than a step is kept as a pan
offset in logical pixels (`m_panX/Y`, 0 to under a column / half row, so whole numbers
at every D and UIScale) and shown by moving the background window that much further
left and up (`PlaceBackground`); when the offset passes a column or half row,
`ScrollMap` takes one step and the window moves back by the same amount, so the
image never jumps. The window and map surfaces have extra room for this
(`k_MAP_PAN_MARGIN_*`, right and below), the view rectangle one more column and half
row, and `g_backgroundViewport` covers the window wherever it is. Because the mouse
is converted relative to the window (`GetMousePos`, `Click`, `Drop`), hovering and
clicking stay right with an offset pending, and the offset simply stays when
scrolling stops; zooming and centring the map (`RadarMap::CenterMap`) reset it.
Windows placed next to a tile subtract it (`GetPanX/Y`). The middle-button drag
moves the view pixel for pixel; arrow keys and screen edges move at 20 columns (or
half rows) a second, as the old steps did, ramping up from 30 % over 0.4 s. Moving
within a tile only moves the window: the full map redraw after scrolling
(`TakeMapScrolled`) happens only when a whole step was taken.

### HD terrain

At `UIScale=2` the closest zoom levels (tiles 112 to 192 real pixels wide, among
them the default) used to draw the original 94 x 48 terrain art and enlarge the map
by D = 2, so every terrain pixel was a 2 x 2 block. With an **HD tileset** installed
these levels draw HD terrain art at the real resolution instead.

**The HD tileset** (`ctp2_data/hd2x/gtset565.til` and `gtset555.til`, git-ignored)
is the game's tileset (`graphics/tiles/gtset565.til`) at twice the size, made on the
player's machine by `tools/hdui/terrain.py` from their own game files. It has the
original file layout (`TileSet::QuickLoadMapped`) with all sizes doubled: base tiles
are diamonds 190 x 96 pixels in a 190 x 144 grid with 48 rows of headroom, at a tile
pitch of 192 x 48 (the original: 94 x 48 diamonds in a 94 x 72 grid, pitch 96 x 24;
190 = 2 x 96 - 2 is the diamond that tiles seamlessly at the doubled pitch, with the
same `StartPixel` formula). Everything the map draws from the tileset is in it: base
tiles, hats, the 4 transition pieces of every terrain pair, river pieces, tile
improvements (roads, farms, mines, city walls and the other improvement art) and the
mega tile and transform tables (copied).

The tool upscales colours only; shapes are redrawn exactly at 2x:
- **Colours**: each piece is filled outward from its visible pixels (so the upscaler
  sees no transparent edges), padded by 8 pixels and upscaled with
  [Real-ESRGAN](https://github.com/xinntao/Real-ESRGAN) (`realesrgan-x4plus`, run at
  4x on the GPU by `realesrgan-ncnn-vulkan`, not bundled: `--esrgan` gives its path),
  then reduced to 2x with Lanczos. Without `--esrgan`, Lanczos with light sharpening.
- **Diamonds and transitions**: a base tile's pixels 0..3 mark where transition 0..3
  is drawn (`DrawTransitionTile` reads each transition's pixels in order, so all tiles
  mark the same 352 pixels per corner). At 2x every diamond pixel takes its mark from
  the original pixel it covers, so the marks stay in the same places (1408 pixels per
  corner) and the transitions are upscaled for exactly those pixels. Colours never
  fall below 4, which would read as a mark.
- **Overlays** (hats, rivers, improvements: run-length rows of copy, shadow and
  transparent runs): the copy and shadow masks are enlarged with smooth outlines
  (bilinear, threshold at half), one column right of 2x, which keeps them centred on
  the diamond (centre 47 at 1x, 95 at 2x).
- **Map icons** (heralds, brackets, flags, city icons in the map) are not in the
  tileset: they have HD versions of their own (see "HD map icons" below); without
  them the engine enlarges them 2x itself (nearest neighbour) for the HD tileset.

```powershell
py -3.13 -I tools/hdui/terrain.py build ctp2_data local/hd-terrain --esrgan <path>\realesrgan-ncnn-vulkan.exe
py -3.13 -I tools/hdui/terrain.py install local/hd-terrain ctp2_data
py -3.13 -I tools/hdui/terrain.py preview local/hd-terrain/gtset565.til local/hd-terrain/preview.png --scale 2
```

The build takes about a minute with Real-ESRGAN on a recent GPU (1554 pieces), 15
seconds with Lanczos. Each file is 11 MB (the original 2.9 MB).

**In the engine** the HD tileset is a second `TileSet`, loaded by
`TiledMap::LoadTileset` at `UIScale=2` when `hd2x/` has one that matches the game's
tileset (same transforms, tile numbers, transitions, rivers and improvements:
`TileSet::Matches`; mods with their own tileset simply get no HD terrain). Then:

- **Art scale** A: `g_tileArtScale` (`tileset.h`) is 2 while the map draws from the
  HD tileset, else 1. The tile constants `k_TILE_PIXEL_WIDTH` and friends are
  `A`-dependent (190 x 96 x 144 at A = 2), so the ~60 tile drawing functions, which
  take their sizes from them, draw the HD art unchanged: its own size on the unscaled
  `k_ZOOM_LARGEST` paths, shrunk on the scaled ones. The render zoom levels' tile
  sizes (`m_zoomTilePixelWidth` ...) are multiplied by A, the hit mask follows
  (`TiledMap::SetArtScale`). `_1X` constants keep the original sizes for code that
  works in logical pixels (the background window's margins) or with original art.
- **View zoom levels** get an art scale too (`BuildViewZoomTable`): with an HD tileset,
  the levels whose real tile width is above 96 pixels use A = 2, so the map pixel
  grid doubles and D halves: 112 to 192 pixels at D = 1 (render levels 1 to 6 of the
  HD art), 288 and 384 at D = 2 (the HD art enlarged, instead of D = 4). Levels up to
  96 real pixels keep the original art at D = 1, exactly as before. Switching between
  A = 1 and 2 reallocates the map surfaces, as a change of D does.
- **Sprites** (units, cities, goods, effects, trade) stay original art. They are drawn
  at the *sprite scale* `TiledMap::GetSpriteScale()` = render scale x A, so 1.17 to 2
  on the HD levels: the actors use it instead of `GetScale()`, with the original
  (`_1X`) tile sizes for their offsets. `Sprite::DrawScaledLowAny` sends scales above
  1 to `DrawEnlargedLow` (nearest neighbour with the pixel rules of `DrawLow565/555`:
  transparency, fog, desaturation, feathering, shadows, additive), and
  `HitTestScaledLow` tests the enlarged sprite. So units and cities look as before
  (each art pixel 2 x 2 real pixels at the 192 level) on HD terrain, unless HD
  sprites are installed (see "HD sprites" below).
- **Decorations in map pixels** follow A where they are pixel sizes: herald layout,
  health bars, selection brackets, border lines (one line per A), stack numbers are
  placed in the 2x herald (the map font itself is unchanged, so they look smaller).
- **Interface code that draws tiles** into its own surface at the original size (the
  tile in the help window, the city resource map, the old work map) uses
  `TiledMap::OriginalTileArt`, which switches to A = 1 while it exists; interface
  icons and the map labels' icons come from `GetBaseTileSet()`.

Without an HD tileset, or at `UIScale=1`, A is always 1 and nothing changes.

**Testing** (`tools/aibench/README.md`): `ctp2.exe -l<save> windowdisplay:1
windowsize:1600x900 framedump:shots/hd_ mapshots` runs a 3840x2160 game in a window
that fits a smaller display, steps through every view zoom level saving the real
4K frame of each, checks that the centre of every tile in view is picked as that
tile (through logical pixels, as the mouse), pans for 240 frames timing them,
highlights a tile and quits. Checked 2026-12-04 on a 120-turn game: all levels draw
(D = 1 for 112 to 192, D = 2 for 288 and 384), every tile picked right at every
level, panning at the default level 35 ms a frame with HD terrain against 34 ms
without (the frame pacing, not the drawing, sets this).

**Redrawing one tile** (`TiledMap::RedrawTile`, called when a tile is seen or fogged,
changes terrain, improvements or owner) used to redraw a few tiles around it in its
own order, so the hats of the tiles below (forest, hills, mountains rise into the
tiles above them) were cut along the redrawn diamonds, and hats drawn again over an
old base darkened their shadows once more; the next full redraw put them back, so
coasts and hills flickered between two looks as units moved. This was the same
without HD terrain and at `UIScale=1`. It now redraws every tile that reaches into
the tile's rectangle in the order of a full redraw (bases, hats, borders,
improvements) and keeps what that draws outside the rectangle as it was.
`aibench:40 aibenchseed:42 roundshots:2 framedump:shots/x_` on
`start2_large8.c2g` dumps each second round as drawn and after a full redraw:
checked 2026-12-04, 18 of 19 pairs differed before (up to 10 464 pixels at 4K, hats
cut along tile edges), afterwards 1 pair by 1 to 4 pixels (a border corner), at
4K with and without HD terrain and at 1920 x 1080 with `UIScale=1`.

Known limits: the HD tiles are upscaled originals, not new art; text drawn with the
map font into the map (stack numbers, turn counts, the fortify "F") keeps its pixel
size, so it is half as large relative to the tiles at the HD levels; the tile
highlight and selection edges are 1 pixel lines. The tile in the help window and the
city maps keep the original art.

### HD sprites

On the HD terrain levels the map draws sprites at a sprite scale of 1.17 to 2. With
**HD sprites** installed it draws them from sprite files at twice the size instead of
enlarging the original art.

**The HD sprite files** (`ctp2_data/hd2x/sprites/G*.SPR`, git-ignored) are the game's
sprite files (`graphics/sprites/`: `GU` units, `GC` cities, `GG` goods, `GX` effects) at 2x, made on the player's
machine by `tools/hdui/sprites.py` from their own game files, in the original format
(`spritefile.cpp`): frames twice the size, hot points, shield points and animation
move deltas doubled. The mini frames (half size, for the smallest zoom) of an HD file
are the original full size frames.

- **Colours**: every frame is filled outward from its visible pixels, padded and
  upscaled with Real-ESRGAN (`realesrgan-x4plus` at 4x, then Lanczos to 2x; without
  `--esrgan`, Lanczos with light sharpening). Animations stay steady: on six pilot
  units (GU005, 008, 014, 017, 028, 041) the HD colours change by 0 to 3.2 (of 255)
  from frame to frame where the original does not change at all, less than one step
  of a 5-bit colour (8). `--sheets` upscales all frames of an animation on one sheet
  instead, which measured slightly less steady (0 to 4.0).
- **Outline**: the alpha is enlarged bilinearly. Above 235 a pixel is opaque, from 20
  to 235 feathered (the engine blends it with that alpha), below transparent; where
  the art meets its own shadow, art or shadow, whichever covers more. Shadows: the
  shadow mask enlarged with smooth outlines (bilinear, half).
- The tool reads and writes every sprite file the game has (versions 1.3, 2.0, 2.1;
  units, cities, goods, effects): `roundtrip` decodes all frames to pixels, encodes
  them again and rewrites the file; all 467 files of the game come out byte for byte
  identical (the original tool left a few words of its buffer after most frames;
  these are kept as they are). HD files of version 2.1 store frames uncompressed
  (LZW1 flag 1), which the engine reads as they are.
- A frame whose rows start beyond word 65534 cannot be written (the row table has
  16-bit offsets); that file gets no HD version (`<name>.skip` in the work folder).
  In the game this is `GX05` (a large explosion), which stays original art.

```powershell
py -3.13 -I tools/hdui/sprites.py build ctp2_data local/hd-sprites --kinds GC --esrgan <path>\realesrgan-ncnn-vulkan.exe
py -3.13 -I tools/hdui/sprites.py install local/hd-sprites ctp2_data
py -3.13 -I tools/hdui/sprites.py roundtrip ctp2_data/default/graphics/sprites
```

A full build (466 files) takes about 17 minutes with Real-ESRGAN on a recent GPU: the
158 unit files 15 minutes (about 150 megapixels at 0.16 a second), cities 25 seconds,
goods and effects 2 minutes. Files done are skipped, so a build can be stopped and
started again (`--kinds`, `--only` choose files). The HD files take 276 MB (units
242, effects 15, goods 12, cities 7; the originals 82 MB).

**In the engine** a sprite group (`SpriteGroup::GetHD`) loads its HD version on first
use at a sprite scale above 1: the file of the same name in `hd2x/sprites/`, with the
same load type (basic, full, indexed), dropped whenever the group is loaded again.
`UnitSpriteGroup::Draw`, `HitTest` and `DrawDirect` (units and cities),
`GoodSpriteGroup::Draw` and `DrawDirect` (goods on the map and on trade routes) and
`EffectSpriteGroup::Draw` and `DrawDirect` then draw and hit test the HD group at half
the scale: 1 at the 192 levels (the HD art pixel for
pixel), 0.58 to 0.92 between (HD art reduced, nearest neighbour, clipped; HD sprites
are marked `Sprite::IsHDArt`, so `DrawScaledLowAny` sends them to the clipped
resampler, not to the 565/555 shrinking code). Positions, shield points and the
animation stay the original group's. The HD group is used only if it is this group's
art at 2x: same sprites and frame counts at twice the size, and the first frame of
every sprite and facing equal to the HD file's mini frame (so a mod's own sprites are
never replaced by HD versions of the game's). A missing, unreadable or mismatching HD
file means the original art, silently. Below a sprite scale of 1 (zoomed out, or
without HD terrain) nothing changes.

Checked 2026-12-04 with the `mapshots` tour on a 120-turn game: without HD sprite
files the frames of the new build are identical to those of origin/overhaul (only the
blinking End Turn button differs, from run to run); with them, units, cities and goods
are drawn from the HD art at every HD level, at the same places, all tile picks right;
the 96-pixel level (original art) is unchanged. The tour's sprite pick test (units'
sprite hit tests, every 2 map pixels around each unit in view, HD against original):
the HD sprites are hit at 99.8% of the points where the original art is, plus a thin
outer edge (smoothed outlines; 8.6% more points in all). Memory at the end of the tour
9 MB more with HD sprites (308 against 299 MB private); peaks the same. Panning at the
default level 35 to 37 ms a frame with or without them.

### HD map icons

The map draws its icons (heralds and their flags, the selection brackets, the city
icons in the labels, capital, pollution, the resource and religion icons and the
other `MAPICON_*` records of `concepticon.txt`) from run-length data made at load
(`TileSet::LoadMapIcons`), not as interface images. Their pixels are not keyed like
interface art: in 555, black (`0x0000`) is transparent, magenta (`0x7C1F`) a shadow
that darkens the map and cyan (`0x03FF`) the player's colour. So they get HD versions
of their own, in `ctp2_data/hd2x/mapicons/<name>.tga` (git-ignored), made by
`tools/hdui/mapicons.py` from the player's own game files:

- the visible colours are filled outward over the other pixels, padded and upscaled
  (Real-ESRGAN with `--esrgan`, as for terrain and sprites; otherwise Lanczos);
- the four kinds of pixel (visible, transparent, shadow, player colour) are each
  enlarged bilinearly and every 2x pixel takes the kind that covers it most, so the
  outlines are smooth and the special values exact; visible pixels that would land on
  one of the three values are nudged one step off it.

```powershell
py -3.13 -I tools/hdui/mapicons.py build ctp2_data local/hd-icons --esrgan <path>\realesrgan-ncnn-vulkan.exe
py -3.13 -I tools/hdui/mapicons.py install local/hd-icons ctp2_data
py -3.13 -I tools/hdui/mapicons.py preview ctp2_data local/hd-icons local/hd-icons/mapicons.png
```

158 icons take a few seconds. **In the engine**, at `UIScale=2`, `LoadMapIcons` loads
each icon's HD file when it is exactly twice the original's size:

- the HD tileset (art scale 2) uses it as its icon (heralds, brackets and the other
  icons drawn into the map at the HD levels) instead of enlarging the original;
- the original tileset keeps it as a companion (`TileSet::GetMapIconHD`), which the
  map labels (`TiledMap::DrawLabelIcon`) and the interface (`c3_Icon`) draw pixel for
  pixel on their 2x surfaces, through `RealPixels` (`scaleddraw.h`: a surface's real
  pixels as a surface of scale 1), instead of enlarging the original with
  `ScaledDraw`.

A missing HD icon, or one of another size, means the original art, silently. At
`UIScale=1` nothing is loaded and nothing changes.

Checked 2026-12-04 with the `uishots` frame dumps (`tools/aibench/README.md`) at
3840x2160: with HD map icons the city label's icons, the herald, its flag and the
selection brackets are drawn from the HD art and nothing else changes; without them,
and at `UIScale=1`, the frames are identical to those of origin/overhaul.

### HD art coverage

`tools/hdui/audit.py ctp2_data ctp2_code` lists every image the game can load for the
interface and the map (ldl layouts, the icon and map icon databases and other game
data, image names in the code, and every other picture, pattern and cursor), checks
`hd2x/` for an HD version of each (a 16-bit TGA at exactly twice the size, as the
engine requires), and says why one is missing. Checked 2026-12-04 on the English
game: every image in the game has one, except the 91 pictures and 3 patterns in the
language folder (`english/graphics/pictures/pic565.zfs`, `patterns/pat565.zfs`: the
art with words on it, such as the End Turn, Back, OK and Screens buttons), which
`extract.py` did not read until then. About 300 names in the layouts (old blocks of
`diplomacy.ldl`, `science.ldl`, `buttonbank.ldl` and others, and 14 in
`controlpanel.ldl` such as `upcb12*`, `upcb13*`, `upbb1106`) and 30 in the throne
room data name pictures the game does not have at all; they are never drawn. The
Great Library pictures and icons of units, buildings, wonders, advances and the
other kinds (`uniticon.txt`), the order buttons and the control panel's art all load
through the image loader, which attaches HD versions (`TargaImageFormat::Load`).

Activision's art can't be redistributed, so HD art is **generated on each player's
machine from their own copy of the game**, with the tools in [`tools/hdui/`](../tools/hdui/):

| Tool | What it does |
|---|---|
| `ctp2_images.py` | Reads the UI art: `pic565.zfs` and `pat565.zfs` archives (RIM images) and loose TGA files, from the language folder (`english/`) and `default/`, in the order the game finds them. |
| `extract.py` | Writes the UI art as PNG files (`--list` for some of them only). |
| `upscale.py` | Upscales 2x: Lanczos with light sharpening, or Real-ESRGAN with `--esrgan` (as terrain and sprites), seamless wrap-around for tiling textures, exact chroma-key (magenta or black) transparency with smooth outlines. |
| `audit.py` | Which images have an HD version, and why not (see "HD art coverage" above); `--missing` writes the names for `extract.py --list`. |
| `mapicons.py` | The map icons at 2x (see "HD map icons" above): `build`, `install`, `preview`. |
| `contact_sheet.py`, `compare.py` | Contact sheets and before/after comparisons. |
| `mock_window.py` | A mock window built from the real art, today vs HD, with labels centred in their buttons. |
| `remaster.py` | Redraws the standard button frame (`b1_*_nodule`) from a model of the original, crisp at any size, in its normal, highlighted and pressed states. |
| `preview_page.py` | An HTML preview page of all of the above. |
| `install.py` | Writes the HD art to `ctp2_data/hd2x/` as 16-bit Targa files, where the game loads it with `UIScale=2` (the mouse cursors' at every `UIScale`, see `CursorScale`). Git-ignored. `--keep` adds only the files not there yet. |
| `terrain.py` | The map's terrain tileset at 2x (see "HD terrain" above): `build`, `install`, `preview`. |
| `sprites.py` | The map's sprite files at 2x (see "HD sprites" above): `build`, `install`, `roundtrip`, `info`, `dump`. |

Output goes to `local/hd-ui/`, which is git-ignored. Full run: 2,391 images (38.1
megapixels) take a few minutes.

```powershell
py -3.13 -I tools/hdui/extract.py ctp2_data local/hd-ui/original
py -3.13 -I tools/hdui/upscale.py local/hd-ui/original local/hd-ui/hd2x --tga
py -3.13 -I tools/hdui/install.py local/hd-ui/hd2x ctp2_data
py -3.13 -I tools/hdui/mock_window.py local/hd-ui/original local/hd-ui/hd2x ctp2_data/default/uidata/fonts local/hd-ui/preview
py -3.13 -I tools/hdui/preview_page.py ctp2_data/default/uidata/layouts local/hd-ui
```

`upscale.py --esrgan <path>\realesrgan-ncnn-vulkan.exe` upscales with Real-ESRGAN
instead of Lanczos (all images in one batch). Only what is missing (for example after
an update of the tools), with Real-ESRGAN:

```powershell
py -3.13 -I tools/hdui/audit.py ctp2_data ctp2_code --missing local/hd-ui/missing.txt
py -3.13 -I tools/hdui/extract.py ctp2_data local/hd-ui/missing --list local/hd-ui/missing.txt
py -3.13 -I tools/hdui/upscale.py local/hd-ui/missing local/hd-ui/missing-hd2x --esrgan <path>\realesrgan-ncnn-vulkan.exe
py -3.13 -I tools/hdui/install.py local/hd-ui/missing-hd2x ctp2_data --keep
```

Upscaling 2000-era art has limits: it looks clearly sharper than today's stretch, but
it's not new art. Elements built from simple shapes (bevelled bronze frames, button
faces, title bars) could later be redrawn procedurally at full resolution in the same
style, which would make them pin-sharp.
