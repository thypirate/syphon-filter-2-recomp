# Changelog

This file lists notable changes to the Syphon Filter 2 recompilation, for players and contributors.

The format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/). Versions follow
[Semantic Versioning](https://semver.org); the `VERSION` file holds the current one, set by each release's
`chore: release X.Y.Z` commit (see `docs/RELEASING.md`). Releases are build kits on the GitHub Releases page; the first
was v0.1.0.

Settings written as `SF2_...=value` are environment variables for test runs. Players set the same options in the
launcher.

## [Unreleased]

### Added

- The launcher tells you when a new version is out. It asks GitHub at most once a day and downloads nothing. You can
  turn it off under Settings, General.

## [0.8.0] - 2027-01-02

### Added

- **The disc change is automatic.** When the game asks for the other disc, the port inserts it and the game continues
  after a few seconds. This works after the last Disc 1 mission and for loaded saves that continue on the other disc,
  in both directions. It is on by default. The switch is "Automatic Disc Change" on the launcher's Mods page. You can
  still change discs by hand: open the game menu (F10, Ctrl+L or Select+L3), choose the disc, then "Insert disc and
  resume". If the other disc's file is missing or cannot be read, the game's prompt stays. The change needs a build
  with both discs.

### Fixed

- **Vulkan: changing the aspect ratio during play can no longer hang the game** or upset the graphics driver. After a
  serious graphics error, the picture now stops while the game keeps running, instead of a crash. Only builds made with
  the Vulkan SDK installed have the Vulkan renderer. OpenGL, the default, never had this fault.

### Changed

- **Framework updated to PSXRecomp 2dd5406b.** Smooth Motion now also works with the Vulkan renderer, but it can skip
  many in-between pictures in heavy scenes. OpenGL, the default, is unchanged and stays the best choice. Only builds
  made with the Vulkan SDK installed have the Vulkan renderer.
- **The kit holds `.decompbuddy.json` for the Decomp Buddy app**: it has the name, description and installation steps.
  The game does not use it.

## [0.7.1] - 2026-12-30

### Fixed

- **`HOW_TO_RUN.txt` is now next to the built game after every kind of build.** Before, only `Build_From_Disc.cmd`
  copied it into `build-release`; the setup window and `--prepare` did not.
- **Build kits no longer hold screenshots.** The README picture and the framework's pictures of other games are left
  out. The release check now refuses any picture that is not on its list.

### Changed

- **Framework updated to PSXRecomp b0ffcf29.** With the free OpenBIOS, a number followed by letters in a
  game's data files is now read correctly. **Save states made with OpenBIOS in an older build no longer load**; memory
  cards still work, and save states made with your own BIOS are not affected.
- **Smooth Motion uses the framework's own rule for closing gaps between triangles**, instead of a copy of it. The
  picture stays the same.
- **The left stick now moves through the in-game menu**, one step per push. Before, only the D-pad did.
- **The launcher has its own pictures of the controller and the memory card.** They replace product photos that showed
  another company's logos.

## [0.7.0] - 2026-12-30

### Fixed

- **A build without a window now knows Disc 2.** `SyphonFilter2.exe --prepare` recorded Disc 1 only, so Disc 2 could not
  be used after the last Disc 1 mission. It now searches next to Disc 1, checks it and records both, as the setup
  window and `Build_From_Disc.cmd` do. A wrong Disc 2 stops the build with the reason. Without a Disc 2, it warns and
  builds with Disc 1 only.
- **A wall that hides the whole picture stays hidden.** The option that keeps walls beside the camera could bring back a
  wall that the game never draws, in front of a scripted camera. No level in this game showed the fault; it was seen in
  the first Syphon Filter.
- **Letters and digits in the HUD no longer slide across their label when its text changes.** With Smooth Motion on,
  a letter could slide in from the same letter elsewhere, which made the mission clock hard to read. Letters now move
  only with their label.

### Changed

- **The experimental Anchored and Smooth character modes are gone.** Corrected remains the default. If you used
  Original, choose it again once under Mods > Character Geometry > Characters.
- **Camera collision code is shared.** Camera wall-collision helpers now come from
  `port-common/sf-engine/sf_camera_collision.h`; play behaviour is unchanged.
- **The two-disc setup code is shared.** The framework now owns the Disc 1 and Disc 2 rows, Disc 2 check and disc
  recording. Setup looks and works as before.
- **More of the Smooth Motion and build code is shared with the other ports.** Drawing, corner joining and CMake setup
  now come from `port-common/`; no change in play.
- **Test variables moved from the option texts to `docs/TESTING.md`.** The Mods page descriptions are shorter.
- **Framework updated to PSXRecomp 12a19be4.** A disc read right after a pause now takes as long as on a console.
  Builds with the Vulkan renderer now follow the dithering setting; OpenGL draws the same picture as before.

## [0.6.0] - 2026-12-29

### Added

- **New in-game menu.** F10, Ctrl+L, or Select + L3 on a controller now opens a full menu in the game's own style: metal
  frame, grid and scope, drawn for this port in coarse pixels. Five pages: Display (fullscreen, window size, scanlines, smoothing, dithering),
  Graphics (renderer, internal resolution, PGXP, antialiasing, CRT filter), Audio (volume), Game (Smooth Motion, picture
  shape, steady geometry and changing discs)
  and System (pause, restart, return to the launcher, quit). L1 and R1 change page, and the mouse works too. Changes are
  saved and show in the launcher. Some settings restart the game when the menu closes, and the menu says so: save first.
  The menu needs the OpenGL renderer; the others keep the small one.
- **Save states screen in the same style.** F7 shows the slots in the menu's metal frame, with the selected slot's
  picture in the scope window. The keys and buttons are the same as before.
- **Launcher in the same style.** The launcher, its settings and the first-start setup that builds the game from your
  disc use the menu's frame, grid, colours and font. Everything is where it was.

### Fixed

- **Screen flashes no longer jump between brightness levels with Smooth Motion.** The
  in-between frames drew a flash as bright as it was one game frame earlier, so it flickered while it faded out.
- **A bright lamp no longer flickers when the camera passes close to it with Smooth Motion.** In the opening scene of
  AIRBASE, the in-between frames first showed the glow as large blocks and then without any glow. They now draw it as the
  game does.
- **The split-screen pause now fades the whole picture in widescreen.** The strips at the far left and right stayed bright
  while the middle went dark. Each player's half now fades out to the edge of the screen.
- **The start of a split-screen match fills the whole picture in widescreen.** The black bars at the top and bottom
  stopped short of the left and right edges, and the first pictures had one bright and one black strip. The bars and the
  fade now reach both edges.
- **The radar dot no longer looks too large or flickers.** Small flat HUD rectangles now keep the size and position the
  game gives them with PGXP on.
- **Smooth Motion works again at very high resolutions.** Above 16x the original resolution, for example 4K with 2x
  supersampling or 8K, it switched itself off without a message and the game ran at 20 fps. The in-between frames are
  now drawn there too, as many as the graphics card has time for.
- **Sound no longer cuts out when the PC falls slightly behind.** When drawing took a little too long (a high internal
  resolution, a slower graphics card or a busy PC), the game could run 1 to 5% slow without dropping any in-between
  frame, and the sound could cut out. It now skips an in-between frame as soon as it is one frame late, so
  the game and its sound catch up.
- **Where saves live.** `BUILD_FROM_DISC.txt` and the last line `build_from_disc.sh` prints said saves live in
  `build-release/`. Memory cards and save states are in `saves/` at the top of the kit; `build-release/` holds the
  settings.
- **Thin diagonal HUD lines no longer shimmer with Smooth Motion.** At an internal resolution of 2x or more, the
  in-between frames drew the radar's pointer line and the cross and scale of the sniper scope slightly beside where the
  game frames have them. They now land on the same pixels.
- **No more HUD blink with Smooth Motion.** Now and then two in-between frames were drawn without the HUD: the radar,
  the bars, the clock and messages went off for a moment. They now stay on.
- **Radar arrows and HUD bars no longer jump between places with Smooth Motion.** When you turned round quickly, the
  arrow in the middle of the radar and the one at its edge flew across the radar for two in-between frames, each from
  the other's place. A new bar such as DANGER slid down from the bar above it. Such pieces now change with the game's
  own frames.
- **No more broken pictures at a camera cut with Smooth Motion.** When the view jumped to another camera in the same
  place, for example after a failed mission in AIRBASE or when you skipped a level's opening scene, two in-between
  frames showed a torn view from between the two cameras. The old view now stays until the game shows the new one.
- **Player 2's half no longer goes black in two-player split screen with Smooth Motion.** While both players moved, the
  right half was often black in the in-between frames, in some arenas most of the time. In heavy scenes both halves also
  dropped to the game's 20 fps for a moment. Both halves now stay complete and smooth.

### Changed

- **No folder window after a build.** When the Windows build finishes, the game's folder no longer opens in Explorer.
  The build window still shows where the game is.

- **Framework updated to PSXRecomp 7f9327a2.** When the game writes the same display mode again (most games do it
  every frame), the renderer no longer stops to wait for the game. The setup program can build the game without a
  window (`--prepare`), for RecompLauncher. Test runs: injected debug input now hands Player 1 back as a neutral pad
  when it ends, so a held direction no longer carries into a savestate.

- **Options are read with the framework's helpers.** The game reads its launcher options through PSXRecomp's shared
  option helpers instead of its own copies of the same code. Every option does what it did before. For test runs,
  `SF2_WIDESCREEN` now takes the same values as the other ports: `16_9`, `16:9`, `21_9` or `fit`.

- **Colour presets come from a shared repository.** The eight post-effect files (Polish, Vivid, Cinematic, Crisp)
  now live in [psx-port-common](https://github.com/thypirate/psx-port-common), MIT, a submodule at `port-common/`.
  The build copies them into `shaders/`, and kits ship them there as before. The presets look the same.
  `git submodule update --init --recursive` fetches it.

- **Engine enhancements come from a shared source.** Character geometry, widescreen, near clip, mouse aim and the
  right-stick camera now use one shared copy in [psx-port-common](https://github.com/thypirate/psx-port-common)
  (`port-common/sf-engine/`, the modules this game uses); this repository keeps only the game's own table of
  addresses and values. The mod manifests are written from shared templates (`port-common/tools/sf_manifests.py`,
  values in `mods/preloaded/sf_engine_manifests.toml`). Every option does what it did before.

- **Release kits come from the shared pipeline in psx-port-common.** The kit scripts, the player scripts (`Build_From_Disc.cmd`, `build_from_disc.sh`, `play.sh`) and the release workflow are now one shared copy; this port keeps only its values in `packaging/port.env`. The player scripts pick up fixes the other ports already had: `build_from_disc.sh` also takes `--bios=`, `--disc` and `--disc=`, and `play.sh` takes `--bios`.

- **Unused developer debug commands removed from the scene module.** Scene debug subcommands and counters that no test script used are gone, along with the per-frame bookkeeping they needed. No change in play; the commands the test scripts use reply as before.

- **Part of the Smooth Motion code is now shared with the other ports.** The functions of the scene module that are
  the same in all four games, or differ in a line or two, moved to `port-common/smooth-motion/`. Those that only Syphon
  Filter 1 has the same way moved to `port-common/sf-engine/sf_smooth_scene.h`. No change in play: the compiler makes the
  same machine code for the module as before.

- **Unused A/B test switches are gone from the Smooth Motion code.** They only compared a fix with the picture before it,
  and nothing used them any more: the environment variable `SF2_CLIP_BOX` and the `sf2_scene` debug subcommands `p0/p1`,
  `pl0/pl1` and `tz0/tz1`. No change in play: the fixes stay on, and the status reply `post` reads as before.

- **No console logo in the launcher.** The launcher no longer shows the PlayStation shapes next to the game title, and
  the build kit no longer carries official box art, disc art or console logos for other consoles.

## [0.5.0] - 2026-12-23

### Added

- **Story movies at full width in widescreen.** The movies are 2:1 pictures, but the wide view kept them inside a 4:3
  screen, with black bars on all four sides. They now grow to the width of the screen, uncropped and unstretched: at
  2560x1440 the picture goes from 1920x960 to 2560x1280. At 21:9 they fill the height. Logos, the title and the 4:3
  aspect are unchanged. "Movies in widescreen" in the Widescreen options brings the original size back
  (`SF2_MOVIE_FIT=original` for a test run).

### Fixed

- **Distant enemies no longer stay on their simple model.** With "Distant characters: full model", the port draws
  far enemies with their detailed model unless the frame's drawing buffer is close to full. It now measures what the
  detailed models add to each frame instead of estimating it, so after a pause or a camera cut the detailed models
  come back (before, they could stay simple for the rest of the session). Turning near the Colorado wreck no longer
  lets a frame reach the buffer's scenery limit. The safety margin stays 8 KB: at 6 KB the opening camera cut and a
  turn at the wreck reached the scenery limit.
- **Smooth Motion keeps the HUD and the cutscene bars.** Now that the emulated graphics chip takes time to draw, the
  game sends the HUD (and the black bars of the in-engine scenes) after it has ended the frame. Smooth Motion's added
  frames left them out, so they flickered at 60 fps. The added frames now carry them, as before.
- **Right edge of the movies cut off.** The last 8 picture columns were drawn black, a guard in PSXRecomp meant for
  other games. The movies have picture there, so it now shows, at every aspect ratio.
- **RecompLauncher on Linux and macOS.** The launcher could not start the game from the Linux and macOS kits: their
  start program, `build-release/play.sh`, only exists after a build. Those kits now have `play.sh` at the top. It
  builds the game from your Disc 1 on its first start (10 to 30 minutes; keep Disc 2 in the same folder), then plays;
  later starts play at once.
- **No more short freeze the first time new game code is compiled.** On Windows, starting the background compiler
  could stop the game for up to a second (longer on a busy PC), and the sound could drop out, the first few times a
  level loads after a fresh install or an update. The compiler now starts off the game's thread. (PSXRecomp update.)
- **Sound streamed from the disc plays the way the console plays it.** The game's XA audio (what it streams from
  the disc, as in the movies) is now resampled with the PlayStation CD controller's own filter, in place of a simpler
  one that made it slightly louder (about 0.8 dB), duller in the highs and added faint high-pitched artefacts.
  (PSXRecomp update.)
- **With no pad picked in the launcher, the pad you press becomes Player 1.** On a PC with more than one pad (or with
  Steam's virtual pad), Player 1 could get a pad that sends nothing. Now pressing a button on another connected pad
  moves Player 1 to it. A pad picked in the launcher never moves. (PSXRecomp update.)

### Changed

- **Faster on Windows.** The Windows build kit now builds the game with link-time optimisation: the game's main
  thread needs 5 to 12% less CPU time in the busiest levels, and 4 to 20% less in the slowest seconds. The pictures
  are the same; the game file is about 1.7 MB larger. Linux and macOS builds are unchanged.
- **The port's original code is now under the MIT License.** Files from the PSXRecomp project template stay under the
  PolyForm Noncommercial License 1.0.0 (listed in `LICENSE-PolyForm.md`), and so does PSXRecomp. The build kits and
  the game they build include PSXRecomp, so they are still for noncommercial use only.

## [0.1.4] - 2026-12-19

### Fixed

- **Near walls and floors bending.** Walls, floors and rock close to the camera bent and broke at seams that moved
  with the camera (GULAG tile walls, COLORADO rock and snow). The game cut each big near polygon into smaller pieces
  with corners placed on the flat screen, and the pieces did not line up. With PGXP geometry on, these polygons are
  now drawn whole, so their textures stay straight. Classic mode keeps the game's own cutting.
  `SF2_SUBDIV_WHOLE=0` restores the cutting for a test run, and `SF2_SUBDIV_WHOLE_CLAMPED=0` restores it only for
  polygons with a corner far past the screen edge.
- **Black wedge in the Smooth Motion in-between frames.** A near wall drawn whole could leave a black wedge where it
  meets the ceiling, in the in-between frames only. Smooth Motion took the wall's triangle for an empty one when two
  of its corners beside the camera landed on the same screen point.
- **Torn shape on the radar.** When an enemy's ping square appeared on the radar, the Smooth Motion in-between frame
  drew a torn white shape across the radar. Smooth Motion matched the new square's triangles with much larger radar
  triangles. A flat, untextured piece now matches only a piece of the same shape (as in SF1).

## [0.1.3] - 2026-12-15

### Changed

- New app icon, our own drawing: a green "2" in seven-segment digits inside a targeting reticle. The old icon was cut
  from the official Syphon Filter 2 logo; the repository and the release no longer hold any official logo or box
  art (`assets/ICON_SOURCE.md`).

## [0.1.2] - 2026-12-15

### Fixed

- **The Windows setup copying its build tools into your user folder on every rebuild.** `SyphonFilter2.exe`'s
  Generate & rebuild copied the 795 MB build toolchain from where setup installed it into
  `%USERPROFILE%\.local\share`, and deleted and copied it again on every later rebuild (a file in use could leave
  it half deleted). It now uses the toolchain where setup installed it, copies nothing, and never deletes a
  toolchain folder in use.
- **A second build-tools entry in your PATH after a later setup rebuild.** A second Generate & rebuild pointed the
  `RETCOMM_TOOLCHAIN_DIR` setting at the toolchain's version folder and added that folder to your user PATH next
  to the existing `latest` entry. Setup now always names `latest`, removes such a version-folder entry it added
  before, and leaves every other PATH entry as it was.
- **Black wedges in two-player split screen with Smooth Motion.** While a player turned, a black wedge of missing
  ground could flash in the bottom corner of their half (most visible at the outer side of the left half in 16:9
  or 21:9, also at 4:3), and dark streaks could cross either view. The in-between frames mixed up the two players'
  views of the same place: a piece of ground took its position from the other player's camera and swept across the
  screen. They now keep each half to its own player's view. One-player pictures are unchanged.
- **Two large freeze report files written next to the game on every start.** Each launch left two
  `psx_freeze_dump_*.json` files (about 2 MB each) in the game folder, although nothing had frozen: in its first frame
  the game spent about 3 seconds reading the whole disc to start its replay (the Playable Replays option, on by
  default), and the freeze watchdog took that pause for a hang. The watchdog now waits until the game is running
  before it writes a freeze report. A game that really hangs while starting still gets its report, after 30 seconds.
- **A 3-second pause at the start of every launch.** With Playable Replays on (the default), the first frame waited
  about 3 seconds while the game read the whole disc image to name the disc in the new replay. The disc is now read
  in the background and the game starts at once. Replays are unchanged: old replays still play, and new ones name
  the disc exactly as before. A quit or disc change in the first 3 seconds still waits for that read to finish, so
  the replay is saved complete.
- **Freeze report files written after loading a savestate.** Loading a savestate could leave a large
  `psx_freeze_dump_*.json` file (2 to 60 MB) in the game folder although nothing had frozen. A load is a short pause
  while the game restores the scene and saves the replay it was recording (about a second when you load in the first
  seconds after start, longer on a busy PC), and the freeze watchdog took that pause for a hang. The watchdog now
  waits after each load until the game runs normally again. A game that really hangs after a load still gets its
  report, after 30 seconds.
- **Lian disappearing when the camera is pushed close to her by a wall.** With camera collision on, backing Lian
  against a wall or a tree could make her vanish completely (Airbase, after turning right at the first corridor),
  while the original camera shows her head filling the screen there. The game itself stops drawing a character
  the camera comes too close to, and the collision camera came closer than the original one. The camera now stays
  far enough out that Lian is drawn wherever the original camera draws her. With camera collision off nothing
  changes.
- **Your character turning see-through near walls where the original shows them solid.** With camera collision
  on, a wall behind Lian or Gabe could pull the camera close enough that the game drew them see-through for a
  moment (Disco, the slums, Airbase), where the original camera still shows them solid. The camera now stays far
  enough out to keep them solid wherever the original camera does, and never goes further out than the original
  camera. Where the original shows them see-through, they still are. The price: in those moments the camera sits a
  little further back (about 20 units, at most 40), sometimes behind the wall, where the original camera is too.
  With camera collision off nothing changes.
- **Distant enemies switching between their detailed and simple models.** With "Distant characters: full model"
  on, guards farther away could flip to the PS1's low-detail model and back every one to three seconds in busy
  views (Gulag, Lian hanging from the catwalk). The safety check that falls back to the simple models when a frame
  runs short of drawing memory came on far too early, and dropped back to the full models while the view was still
  as busy. It now comes on only near the real limit and keeps the simple models until there is room again, so the
  models no longer flip.
- **WRECK's parachute jump starting too early.** The emulated CD drive moved its head across the disc in no time,
  so the voice line at the start of WRECK (and other lines read from far away on the disc, such as COLO's) ran
  about half a second ahead of the original, and the jump that waits for the line came early with it. A long move
  of the head now takes about half a second, as in the Beetle PSX reference: the line ends at the same moment as
  there, and the jump starts within about a quarter of a second of it. Level loads take a little longer in game
  time; with fast loading on (the default) you will not notice it.

## [0.1.1] - 2026-12-14

### Fixed

- **Fire flashing through walls with Smooth Motion.** At the start of MOSCOW, a flame from the burning car in the
  street, hidden behind a wall, flashed over Lian and her platform for one 60 fps frame several times a second. The
  in-between frames now keep a fading fire sprite in its place behind the wall.
- **WRECK's fire wall stepping back with Smooth Motion.** The wall of fire behind the wreck jerked back one step of
  its animation ten times a second: the in-between frames drew its texture after the game had already scrolled it
  for the next frame. They now draw it as the game frame did, so the fire moves forward only, at the same pace
  as with Smooth Motion off.
- **Flickering close ground and screen corners with Smooth Motion.** Ground or walls right next to the camera
  flickered or changed shade while Smooth Motion was on, because the in-between frames drew their texture slightly
  shifted from the game's own frames. Seen on the ground slab at the bottom right near the start of WRECK, and in the
  side areas of the 16:9 or 21:9 picture (the top left of a HWAY cliff, the bottom right of a DARKMUSE planter). The
  in-between frames now texture these close pieces exactly as the game's frames do.
- **MOSCOW's snow falling at 20 fps with Smooth Motion.** In MOSCOW most snowflakes moved only once every three
  frames while MOSCOW2's fell smoothly: the game does not always send its picture in the same number of parts there,
  and the in-between frames lost track of the flakes when the count changed. They now find each flake again, so
  the snow falls smoothly at 60 fps.

## [0.1.0] - 2026-12-14

The first release: both discs, the disc change, every campaign level and the two-player arenas work on Windows,
with the Syphon Filter 3 port's picture and camera improvements. Nobody has played the whole game through on it
yet.

### Added

- **Build kits.** Releases are kits that build the game on your computer from your own two discs (USA, SCUS-94451
  and SCUS-94492). On Windows, double-click `SyphonFilter2.exe`: its setup asks for Disc 1 and Disc 2 (it finds
  Disc 2 next to Disc 1), installs the build tools and builds the game; `Build_From_Disc.cmd` is the alternative.
  On Linux and macOS, `build_from_disc.sh`. Both ways check both discs, recompile the game from Disc 1 and record
  both discs so the game can change discs. No game data,
  recompiled game code or BIOS is included; the free OpenBIOS is used unless you add your own SCPH-1001 dump.
- **Launcher** (recomp-ui): pick the disc, the BIOS and every setting before you play. No cover art is included;
  you can add your own (`artwork/SCUS-94451/` and `artwork/SCUS-94492/` next to the exe).
- **Smooth rendering** by default, as in the Syphon Filter 3 port. Sub-pixel geometry (PGXP) with
  perspective-correct textures, so walls and floors stop wobbling and textures stop swimming (MOSCOW's snow too),
  stable texture filtering, a fine dither and the polish shader on 3D only. Colour presets (Polish, Vivid,
  Cinematic, Crisp, Polish on every pixel), an enhanced movie filter for cutscenes and the title background, and
  button remapping in the launcher for keyboard and controller.
- **Depth buffer** for Smooth rendering, on by default: the scene is sorted by real depth. The sky and backdrop keep
  the original draw order, so they never cover the level. `PSX_PGXP_DEPTH=0` turns it off.
- **Character geometry.** Faces, heads and hands stay joined: characters get the same sub-pixel geometry as the
  world, thin seams are welded, and a character depth test sorts each character and the gun it holds. Choices:
  Corrected (default), Original (the PS1 shape), Anchored and Smooth (both experimental).
- **Widescreen up to 21:9** in 3D gameplay; 16:9 is the default. "Fit to window (up to 21:9)" follows the window's
  shape: an ultrawide window gets a 21:9 view, a wider one gets thin side bars. Menus, briefings and movies stay
  4:3 and the HUD stays centred. `SF2_WIDESCREEN=21:9` (or `16:9`, `fit`) sets it for a test run;
  `SF2_WIDESCREEN=4:3` gives the original picture. A Widescreen option, "Side bars on 4:3 screens", can fill the
  black bars beside 4:3 screens with a dimmed copy of the picture's edges instead: Mirror, Stretch edges or Repeat.
  Only the bars change; the picture is exactly the same. `SF2_SIDE_FILL` sets it for a test run.
- **Performance display.** The FPS hotkey (F by default) shows a small panel: game, present and display frame rate,
  frame times, hitches and late frames, the sound buffer, renderer, resolution, VSync and refresh rate. It updates
  once a second and works with the Render thread on or off. The launcher calls the hotkey "Performance display".
- **Smooth Motion, 60 fps.** The game still runs at its original 20 fps; two in-between pictures are drawn for each
  game frame (world, characters, objects, shadows and HUD), so the picture moves at 60 fps with no added input
  lag. The Render thread setting, on by default, keeps heavy levels at full speed. `SF2_60FPS=0` turns it off.
- **Near wall drawing.** Walls and floors next to the camera are drawn whole with precise depth instead of being
  dropped or split: no more streaking walls in AIRBASE, kinked wall tiles in GULAG or the black wedge at the right
  edge in LABS1. `SF2_NEAR_CLIP=0` turns it off.
- **Camera wall collision.** The follow camera stays in front of walls instead of passing through them, and keeps
  a small distance from Gabe's head. An optional Steady camera (experimental) eases in before a wall.
  `SF2_CAMERA_COLLISION=0` gives the original camera.
- **Optional right-stick camera.** In Smooth, enable it under Mods > Right Stick Camera to look around Gabe with
  the right stick. Release the stick to return to the follow view. Aiming (L1, R1), pausing, cutscenes and other
  scripted cameras hand the view straight back to the game's camera, and camera wall collision keeps the orbiting
  camera in front of walls. The same panel has sensitivity, deadzone and vertical inversion settings. It is off by
  default, because the original game uses the right stick to move Gabe; it stays off in two-player split screen.
  `SF2_RIGHT_STICK_CAMERA=1` (or `0`) sets it for a test run.
- **Optional mouse aim.** Enable it under Mods > Mouse Aim to turn the aim with the mouse in aiming mode (L1), as
  in the Syphon Filter 3 port. Click to capture the mouse and press Escape to release it. The same panel has
  sensitivity (Slow, Normal, Fast), inverted Y and an optional walking turn. Motion made while L1 switches into aim
  mode is kept, and the right-stick camera works alongside it. It is off by default; `SF2_MOUSE_AIM=1` (or `0`) sets
  it for a test run.
- **Distant characters keep their full model**, so enemies no longer change shape and shading as they come
  closer. The level's scenery keeps the original draw distance. `SF2_FULL_MODELS=0` turns it off.
- **Fast mission loads.** Level loads run faster than real time while the game is silent; every frame and disc
  read still happens, so only the wait gets shorter. `SF2_FAST_LOADING=0` turns it off.
- Contributors: an ahead-of-time profile for Disc 1's code overlays (menus, title, every Disc 1 level), so they
  run as compiled code from the first frame; Disc 2's are compiled while you play. Tools that list the levels'
  FOG packs and DLF members, savestates of every level for testing, and the release tooling (`docs/RELEASING.md`).

### Fixed

- **The analog stick moves Gabe.** The pad is locked in analog mode, as the game never switches it over: full tilt
  runs, half tilt walks. A 20% deadzone stops a worn stick from walking on its own.
- **Two-player split screen in widescreen.** Player 2's view now reaches the right edge of the screen; before, the
  wide part beside it showed Player 1's view, cut off near the edge. With Smooth Motion, the in-between pictures
  now draw Player 2's view too, so it no longer flickers to black (4:3) or to Player 1's view (widescreen).
