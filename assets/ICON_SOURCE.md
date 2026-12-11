# App icon source

The app icon (`psxrecomp.ico`, `psxrecomp.png`, `psxrecomp.svg`) is built from the official Syphon Filter 2 logo
only, the same way as the Syphon Filter 3 port's icon. No cover art is used in it.

- **Logo image:** <https://image.api.playstation.com/vulcan/ap/rnd/202207/2121/rBwHJ1nVBQGRqk8J0mV4F1K8.png>
  (800x592 transparent logo PNG, the "syphon filter 2" wordmark over white ripples)
- **Found on:** the PlayStation Store page for the Syphon Filter 2 Classics re-release,
  <https://store.playstation.com/en-gb/concept/10004603> (the image with role LOGO)
- **What was used:** only the chrome "2" numeral at the right of the wordmark, logo pixel region x 616-692,
  y 230-352. It was separated from the ripples by alpha and colour (the chrome, its white outline and its dark bevel
  are opaque and low saturation). The syringe that crosses the numeral (logo rows 261-282) was kept only inside the
  numeral's width, x 626-685. The edge of the "r" before it was cleared.
- **What was added:** a dark rounded-square background, a green glow behind the numeral and a thin green rim, the
  same as the Syphon Filter 3 port's icon. None of that comes from the source image.
- **Sizes:** the `.ico` holds 16, 24, 32, 48, 64, 128 and 256 px. The 16 and 24 px images use a bolder version of
  the numeral so it stays readable at that size; 32 px and up use the emblem. `psxrecomp.png` (window icon and
  AppImage icon) is the 512 px emblem; `psxrecomp.svg` wraps a 256 px emblem, since the artwork is raster. The
  numeral is about 110 px tall in the logo, so the 512 px image is upscaled and slightly soft.

Syphon Filter and its logo are © Sony Interactive Entertainment LLC. The game was developed by Eidetic (now Bend
Studio). This is an unofficial, noncommercial fan port with no affiliation with Sony or Bend Studio. The logo is used
only to identify the game the port runs, and it will be removed if the rights holder asks.

## README screenshot

The README shows no cover art. `sf2-bridge-gameplay.jpg` is a frame of the recompiled port itself: the bridge level
(Disc 1) with the default look (4:3, 4x internal resolution), captured with the runtime's `present_shot` 600 frames
after loading that level's savestate, 960x720. It is used only in the README.

## Launcher cover

The launcher comes with no box art: the game's `CMakeLists.txt` passes no `LAUNCHER_BOXART`, so the launcher draws
its own placeholder. A player can show their own cover by putting a PNG, JPG or TGA image in
`build-win/artwork/SCUS-94451/` (Disc 1) and `build-win/artwork/SCUS-94492/` (Disc 2) next to the exe; a file with
`front` in its name is shown first.

## Regenerating

`tools/icon/emblem.py LOGO OUTDIR` builds the 1024 px masters (`emblem_navy.png`, `emblem_small.png`) from the logo
above (download it yourself; it is not committed), then `tools/icon/export.py NAVY_MASTER SMALL_MASTER assets
PREVIEW.png` writes the `.ico`/`.png`/`.svg` and a preview. Run emblem.py with `uv run --with pillow python -I` and
export.py with `uv run --with pillow --with imagequant python -I` (libimagequant shrinks the PNG and SVG).
