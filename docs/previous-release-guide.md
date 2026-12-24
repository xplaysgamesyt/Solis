> Historical 1.5 guide: version/build instructions below are superseded by the root README. Retained for media preparation, artwork and optional tool details.

# Solis 1.5 — Aperture

Native, offline C++ homebrew launcher for the original Nintendo 2DS / 3DS.
This update builds on Solis 1.4 with a native Camera app, a separate Photos shortcut, and six centered Home tiles. It retains the artwork-first Games layout and both appearances.
It is a homebrew launcher, not a replacement for Nintendo's operating system.

![Solis Games layout illustration](../preview-games.png)

[Home in both themes](../preview-home.png) · [Camera in both themes](../preview-camera.png)

The preview illustrates the DM Sans design target and the layout, not actual
hardware or the default System typeface. Fictional titles, sample artwork and
battery values are used.

## What's new in 1.5 — Camera

Open Camera from Home. It uses the console's local native CAM service, not
a stream or a simulated camera. The upper display has an aspect-correct 4:3
viewfinder, active-lens indicator and negotiated capture dimensions. The
touchscreen has large shutter, gallery, lens switch, grid and timer controls.
The control panel follows the existing light/dark preference. The visual
design is independently drawn for the 2DS's screens.

| Input | Camera action |
|---|---|
| A / R or circular shutter | Capture one photo |
| X / Flip | Switch front and rear camera; retry if the service fails |
| Y / Grid | Toggle composition grid |
| L / Timer | Off, 3 seconds, 10 seconds |
| Shutter again during countdown | Cancel countdown |
| SELECT / Photos | Stop camera and open local Photos library |
| B / Back | Stop camera and return Home |
| START | Exit Solis |

Photos are explicitly requested by the shutter button and stored as JPEG at
`sdmc:/ultraos/media/photos/Solis_YYYYMMDD_HHMMSS_NNN.jpg`. They appear in
the existing Photos gallery; the app does not change Nintendo's own photo
database. No account, internet connection or hardware modification is needed.
The camera is requested only after opening the Camera app. Leaving that page,
exiting, or suspending requests a stop and cancels any countdown. No background
capture or sharing is implemented.

The worker first requests 640×480 RGB565 still frames; if starting that mode
fails, it tries 320×240. The top display previews at 320×240 without stretching.
The JPEG uses the actual capture dimensions. A low-priority worker waits for
camera frames, limits queued previews and writes the JPEG off the UI thread.
The app reports native service errors rather than trying to bypass access.
The Camera gallery returns to the existing photo list, selecting the newest
captured photo if available. There is no video recording, stereo capture,
flash or phone-style portrait processing. Real frame rate, orientation, service
permissions, native JPEG output and physical lens behavior remain to be tested
on original 2DS hardware.

## What’s new in 1.4 (retained)

- Light: warm paper surfaces, white icon tiles, eucalyptus selection and
  subtle tile borders. Dark: charcoal-green surfaces, graphite tiles and
  a mint selection colour. Fresh installations default to the Mint accent;
  existing saved accents/themes are kept.
- Games artwork fills the entire 400×240 upper screen using center-crop
  geometry. Existing 400:205 JPEG/SIB1 resources retain their proportions.
  Floating opaque status and title trays stay readable in both modes.
- Its original 4×3 game icon layout uses rounded, framed tiles and a compact
  navigation dock rather than a copied launcher layout. Game names stay
  on the top display to keep the touchscreen clean. Grid touch targets and
  D-pad controls are unchanged.
- Home uses an original, lightweight sun-and-horizon motif. Tap the Light
  or Dark chip at the top-right of the touchscreen to toggle the theme.
  The same persisted preference is available in Settings > Appearance.
- No artwork files or downloads are required to start. Existing native
  icons, saved-library and asynchronous scanner are retained; optional
  locally supplied game backgrounds work as before. No commercial
  game artwork or launcher assets are bundled.
- The redesign retains the System font as the safe default and optional
  DM Sans preview/confirmation. No 2DS-native FPS claim.

The screenshots in this document are design illustrations with
fictional game artwork, not console captures. The Mac build and on-device
graphics test are still required.

## What’s new in 1.3

- Large edge-to-edge 400×205 selected-game artwork on the upper display,
  under the system status bar. Only the bottom caption dock is shaded.
- A 4×3 touchscreen grid with larger, 46-pixel native game icons, a clear
  selection outline, and no redundant tiny game names. The full selected
  name remains on the upper screen. Search, filters, list mode, navigation,
  favourites and title-verification safeguards are retained.
- New optional pre-tiled RGB565 `SIB1` backdrop (512×256 texture prepared
  on the Mac). It works in Fast mode without on-device JPEG decoding.
  A selected backdrop is checked after navigation settles, before thumbnails.
  The two-entry artwork cache remembers hits and misses. All file reads occur
  outside drawing and pause while installed scans, music or transfers are active.
- Balanced offers legacy JPEG backdrop and square-cover fallback. A game with
  no artwork uses its native icon in a centered stage. Solis does not include
  or download commercial game backgrounds automatically.
- The 1.2 background title worker and saved-library behavior remain intact.

The first time a prepared image is read, the SD card still has to supply
256 KiB. This is bounded, not a guarantee of zero I/O latency. Native
rendering and timing need a test on the original 2DS. See the artwork
instructions below for preparing real game images.

## What’s new in 1.2

This release addresses the reported three-minute “finding titles” delay.
It makes the installed-title catalog independent of the UI render loop.

- Home no longer automatically starts an installed-title scan. Games starts
  indexing when requested, or when Games is the saved startup page.
- A low-priority native worker enumerates title IDs before reading icons or
  other metadata. The UI receives results via a bounded nonblocking mailbox.
  Once an ID is verified, it can be selected before its artwork is ready.
- A validated snapshot at `SD:/solis/installed-v12.bin` provides a last-seen
  library on subsequent visits. Existing validated 1.1 title-cache records
  can seed the first snapshot view. Last-seen entries can be browsed but
  cannot be launched or backed up until current title enumeration verifies them.
- Use X to refresh metadata; B cancels the visible scan or returns Home.
  A cancellation cannot interrupt a native IPC already in progress, but the
  UI does not join that call. Progress includes elapsed time and verified IDs.
- The refined graphite interface, consistent selection treatment and
  SELECT shortcut to Recent make everyday navigation clearer.
- Existing media, Apps/3DSX, retro integration, local store, themes, file tools,
  and backup tools remain included.

A cold scan can still take time; the change is designed to keep navigation
responsive while installed titles are detected. Individual SD calls, other
native services and hardware contention can still cause stalls. No physical
2DS performance or universal launch guarantee is claimed.

The separate graphics recovery guard introduced in 1.1 remains in place.
It is not triggered by routine catalog discovery.

### If the Home page says Recovery session

Exit with START, then reopen Solis normally from Homebrew Launcher without
holding X/Y/L. If it persists, send `SD:/solis/boot.log` and
`SD:/solis/boot-prev.log` to diagnose the actual failure. Keep the standard
Homebrew Launcher and existing Luma boot files in place. Do not remove
firmware or console content.

## Build and update on your M5 Mac

1. Keep a backup of your working previous `Solis.3dsx` on your Mac.
2. Extract this ZIP, then open Terminal in the extracted folder.
3. Build with your existing devkitPro installation:

```sh
export DEVKITPRO=/opt/devkitpro
export DEVKITARM="$DEVKITPRO/devkitARM"
export PATH="$DEVKITARM/bin:$PATH"
cd ~/Desktop/Solis-1.5
make clean
make
```

If the existing toolchain is missing zlib/libjpeg, install the same packages as Beta 2:

```sh
sudo dkp-pacman -S --needed 3ds-zlib 3ds-libjpeg-turbo
```

The embedded font and native MP3 decoder are already included. No extra MP3
library, font conversion tool or Python dependency is needed for the 3DSX build.

Copy the generated `Solis.3dsx` to `SD:/3ds/Solis/Solis.3dsx` (replace only that
file), eject the card, and open Solis from Homebrew Launcher. See version 1.5 in Settings > About & storage. Your existing games, favourites,
aliases, media folders, theme, and other settings are retained. The source ZIP
does not contain a precompiled executable or system firmware. For a normal
installation, do not replace boot.firm, boot.3dsx, or other system files.

## Luma3DS integration

See [LUMA-INTEGRATION.md](../LUMA-INTEGRATION.md) for a guarded Mac SD-card
installer, normal Rosalina integration and an optional, experimental staged
autoboot file with rollback instructions. Normal installation leaves all boot
files unchanged. Direct boot is not required and is not hardware-tested.

## What was implemented in 1.0 (retained)

- **Faster visible startup:** the first GPU frame is the usable-looking Home
  interface instead of a separate loading screen. Preferences are read
  afterward, with the System font and safe defaults. The initial Home is
  redrawn with the saved theme before navigation begins. Media folders and
  catalogs are not created/scanned at startup unless requested. Battery IPC
  is deferred until status polling after Home, with standard battery requests
  roughly every five status ticks rather than each second.
- **Independent Apps library:** Games > Apps scans SD:/3ds independently of
  installed title services, including standalone .3dsx executables and
  folders up to four levels deep. Recognizes named app folders and boot.3dsx
  bundles, embedded SMDH metadata, optional same-name .smdh, and icon.smdh
  for bundles. Files without metadata get a readable filename and generic icon.
- **3DSX launching:** select and confirm in Games > Apps or in Tools > Files
  within SD:/3ds. Solis validates the executable header, checks loader context,
  and requests a standard Rosalina homebrew loader handoff with the real
  executable path as argv[0]. If not supported, it shows a diagnostic and
  traditional Homebrew Launcher is the fallback. Solis exits before the app
  starts; reopening Solis is needed after returning to Homebrew Launcher.
  No legacy *hax loader, XML target descriptors, alternate title targeting,
  New 3DS-only app compatibility or universal app support is claimed.
- **Responsive scanning:** installed titles are enumerated one metadata
  request per pump, while directory jobs visit a bounded number of entries
  per pump. Apps and installed titles are separate, and the visible tab
  receives priority. The music/photos/movies catalogs also use incremental
  discovery. B cancels a visible scan; navigate to other tabs during a scan.
  There may still be a delay for a single slow SD or native IPC request.
- **Smooth scrolling:** no on-disk thumbnail reads or JPEG decoding during
  the game render frame. Native icons appear immediately. Balanced mode
  loads at most one optional artwork job per idle pump and caches both hits
  and misses; Fast mode skips optional artwork decoding/thumbnails and
  animations. Fast is the default when no explicit profile has been saved.
  User-selected Balanced is preserved. Artwork loading pauses during music
  playback and SD transfers to reduce contention.
- **Offline store:** local standalone .3dsx and named/boot.3dsx bundle
  installation with verified copying. Installed packages invalidate only
  the Apps catalog. Retro emulator chooser uses the independently scanned
  Apps catalog. Original calculator demo remains included as buildable source.
- **Compatibility:** the two audio integer fixes and the RC2 guarded font
  preview/recovery mechanisms are retained.

### Opening homebrew

Copy a trusted app to one of these layouts:

```
SD:/3ds/MyApp.3dsx
SD:/3ds/MyApp/MyApp.3dsx
SD:/3ds/Tools/MyApp/boot.3dsx
```

Open Games > Apps and select the app, then confirm with A. For deeper
navigation use Tools > Files > Homebrew. Choose a .3dsx file there and
confirm twice. App permissions, hardware features and compatibility still
depend on the application and existing loader. Solis neither installs
system firmware nor downloads titles.

## Retained compatibility safeguards from RC2

RC1 hardware feedback showed vertically reflected individual glyphs while
the interface geometry stayed upright. Solis does not automatically load the
old font: the System font is the first-launch default, and the old
`SD:/solis/font.txt` preference is ignored. The new custom-font candidate
compensates by reflecting each glyph cell while retaining its location
and character mapping. Its actual rendering must still be checked on the
console; the host test models the reported reflection, not a real GPU.

- The two devkitARM compile issues in `music_tags.cpp` and `wav_player.cpp`
  are fixed using explicit 32-bit integer types for `std::min`.
- Settings > Appearance > Typeface opens a candidate preview when System
  is active. The interface and bottom-screen controls remain in the System
  font. Select **A Use DM Sans** only if the preview is readable; B keeps
  System. Selecting Typeface again while DM Sans is active switches back.
- Hold **X** during launch or press **SELECT + X** while using DM Sans to
  restore System; only the typeface preference is reset.
- Hold **Y** during launch for a temporary safe Home (no custom font,
  automatic exact battery, artwork, animations or automatic startup library).
  Hold **L** for the separate software-console recovery.
- The System font Home is submitted before any chosen custom font is loaded,
  including when reopening after accepting DM Sans. The exact battery query
  defaults to off when no explicit battery preference exists; enable it in
  Settings > About & storage if supported. The PTMU estimate still works
  when permitted and is marked as an estimate.
- All RC1 and RC2 features remain available. No game files, console firmware, saved
  theme, artwork, library, media or other existing preferences are reset.

## Retained from RC1

- Shared measured horizontal and vertical text alignment across action buttons,
  game/media filters, home tiles, navigation, timer, confirmation actions and
  the battery. Long labels shrink to stay inside their bounds. File/title
  list rows retain conventional left-aligned text for readability.
- File manager, verified read-only save exports, retro launcher integration,
  and local homebrew package installation. Open these from Home > Tools.
- Direct .3dsx handoff through compatible Rosalina homebrew loader; no custom
  firmware replacement or game downloading.
- Fast/Balanced profile, reduced duplicate icon memory, two-entry artwork
  cache, and incremental verified transfers. Music pauses during a transfer.

## Tools

### File manager

Browse Solis Files, Media, Retro ROMs, Homebrew, Save backups, Offline store
and other supported local folders. Select a row; A opens folders. X copies the
selection to a clipboard, Y pastes into Solis Files, Media or ROMs, SELECT
creates a folder, R renames within Solis Files only, L refreshes and B goes
back. Touch buttons provide the same actions. Copying works for files and
folders; originals are not moved or deleted. Existing files are not replaced.
Directory scans are limited to 1024 entries; transfers to 4096 files and
24 levels. A copy is staged as `.solis-partial`, and every file is re-read
and CRC32 checked before the final name is published. Cancellation or failure
leaves partial data for inspection/removal on your Mac; it never replaces
the destination. Do not copy into a source folder itself.

### Save backups

Tools > Save backups lists SD-installed ordinary 3DS titles. Choose a title,
then select Backup twice. Solis requests the game's user save archive with
read-only file opens, exports its tree and verifies the copy. Finished files
are written under `SD:/solis/backups/<title-ID>/<date-time>/`. Use Backup
history (Y) to browse them. This is a raw file-tree export, not a guaranteed
restorable backup format. It depends on title/archive access granted to the
homebrew process; if denied, Solis reports the failure and leaves original
saves unchanged. Cartridge, NAND, DS (TWL), extdata, restore, secure-value
management and deletion are deliberately not implemented. Copy finished
backup folders to another device for redundancy.

### Retro gaming

Place your own legally obtained ROM files under `SD:/roms/` (up to two
subfolders). The library recognizes GB/GBC/GBA, NES, SNES, Mega Drive,
Master System/Game Gear, PC Engine, WonderSwan and Nintendo DS extensions.
Install a compatible homebrew emulator separately under `SD:/3ds/`.
Select a ROM, choose an emulator (Y), then select Play twice. Solis remembers
the emulator per platform and passes the ROM path in the standard homebrew
argument buffer through a compatible loader. The emulator must support the
platform and incoming argument; otherwise choose the ROM in the emulator.
Actual emulation performance/features depend entirely on the emulator;
no emulation core, ROMs, BIOS files or downloads are bundled.

### Offline homebrew store

Put trusted, locally obtained `.3dsx` files in `SD:/solis/store/` or
folders such as `SD:/solis/store/Example/Example.3dsx` or
`SD:/solis/store/Example/boot.3dsx` with their assets.
Tools > Offline store lists packages and existing destinations. Select
Install twice. Standalone files go into `SD:/3ds/`; a same-name package
folder is copied in full to preserve assets. Installs verify the copy and
refuse overwrites. The simple 3DSX header check rejects malformed basic
headers but is not a security or signature check. This is local package
management, not an online store or CIA installer. Use only trusted apps.

To try the store with original example software, build the supplied
calculator source with `make store-demo`, copy `Solis-Calc.3dsx` into
`SD:/solis/store/`, then install it from Solis. The sample is not precompiled.

### Performance profile

Settings > Appearance > Performance profile: Balanced keeps transitions
and selected-title artwork, loading thumbs and JPEGs after navigation settles.
Fast (default if no preference exists) supports prepared SIB1 hero art, but skips JPEG/thumbnail decoding and
animations, retaining native icons and full functionality.
Transfers advance incrementally, pausing currently playing music to reduce
SD contention. No new tool scans or save archive requests occur during
startup. Music can be resumed manually after copying. Physical frame-time
and audio performance still need measurement on your console.

## Retained from Beta 3

- Library-first design with a full-width selected-title art stage, four-column
  touch grid, consistent line icons, a quiet navigation dock, and new typography.
- Optional DM Sans embedded at build time (SIL Open Font License). System is
  the compatibility default; preview and confirm DM Sans via Appearance.
- Corrected 64×64 full-texture icon path retained; RGB565 bilinear enlargement
  replaces nearest-neighbour scaling. Original SMDH metadata contains 48×48
  pixels, so artwork is the way to add real detail. Use local covers/backdrops
  for a much richer game library.
- Native MP3 decoding with bounded file-backed reads (minimp3, CC0); no
  preconversion to WAV required. PCM16 WAV still works.
- Now-playing page with elapsed time, tagged duration when available, basic
  ID3v2.3/v2.4 title/artist, optional same-name JPEG art, and a progress bar.
- Touch controls for previous, play/pause, stop, next, and playback mode.
  Playback modes: stop at end, sequential next, repeat one, shuffle.
- Background music while navigating Solis and viewing photos. Movies, music
  rescans, application exit, and launching another title stop music.
  Suspend/sleep pauses it.
- Percentage inside the battery icon with four small fill segments. An optional low-priority
  deferred background MCU request attempts an exact reported integer percentage.
  The fallback is PTMU's estimated charge (marked `~`); unavailable is `--%`.
  Exact battery access is firmware/service-dependent, not guaranteed on every
  homebrew entrypoint. Settings > About & storage > Exact battery % toggles auto.
- All existing Beta 2 library, display, timer, video, photo, settings, and
  recovery functionality retained. See [FEATURES.md](FEATURES.md).

## Music

Place your own MP3/WAV files in the existing SD folder:

```
SD:/ultraos/media/music/My song.mp3
SD:/ultraos/media/music/My song.jpg   (optional baseline JPEG album art)
```

Media files can also be one subfolder deep. Home > Music or Media > Music, then press
X to refresh. Choose a track and A (or tap it twice); A again on that same track
pauses/resumes. D-pad left/right or the touch controls change track. SELECT cycles
playback modes. For a known test input, copy the included
`sd-card/ultraos/media/music/Solis demo.mp3` (a short original test tone) to that
folder and try it first.

Supports MPEG Layer III mono/stereo at 8–48 kHz, including ordinary CBR and VBR.
Tagged duration requires a valid Xing/Info/VBR header; when no duration is known
the app displays elapsed time without claiming a total. The progress bar is for
display only: direct MP3 seeking and embedded ID3 cover art are not in this release candidate.
Compressed/encrypted/unsupported tags are ignored and filenames remain usable.
This build assumes a working 3DS DSP environment, like other native music apps.
If DSP access is unavailable, an error is displayed rather than fake playback.
Hardware audio latency and sustained playback speed require a console test.

## Personal game artwork

The default game icons come from installed title SMDH or .3dsx SMDH metadata.
No commercial artwork is distributed or downloaded. For game backgrounds and
crisp cover tiles like the layout preview, use local artwork you own or have
permission to use. Title IDs are shown in Settings > Library > Library layout >
List, underneath installed title names.

```
SD:/solis/covers/<16-CHAR-TITLE-ID>.jpg
SD:/solis/backdrops/<16-CHAR-TITLE-ID>.jpg  (Balanced)
SD:/solis/backdrops/<16-CHAR-TITLE-ID>.sib  (Fast or Balanced)
SD:/solis/thumbs/<16-CHAR-TITLE-ID>.sit
```

`tools/prepare_art.py` creates the square cover JPEG and 64×64 RGB565 thumbnail,
plus the wide baseline JPEG and 512×256 SIB1 texture when a backdrop is provided.
Use the SIB1 texture for Fast mode. Solis 1.4 fills the 400×240 screen with a center crop of the 400×205 prepared artwork; keep important subjects near its center.
On your Mac, optional preparation uses Pillow:

```sh
python3 -m pip install Pillow
python3 tools/prepare_art.py 0004000000000000 cover.png --backdrop landscape.png
# Or prepare only the large image:
python3 tools/prepare_art.py 0004000000000000 --backdrop landscape.png
```

Replace the example ID with the actual game ID. Copy the generated files under
`sd-card/solis/` to the corresponding existing SD folders. Press X in Games to
refresh the artwork and catalog. Wait for discovery to finish, then leave the
selected game idle briefly. For existing unprepared JPEGs, enable Balanced in
Settings > Appearance > Performance profile. Artwork is enabled by default,
but must be on in Settings > Library. Never copy over your existing media or
preferences. The optional
artwork can be disabled in Settings > Library for faster browsing. The old
alternate icon orientation switch applies to native metadata icons only.

## Movies / photos

Standard H.264/HEVC 720p MP4 playback is not supported on the original 2DS.
Solis plays a real indexed baseline MJPEG/PCM MP4 format at 256×144, with
12/15/20/24/25/30 constant FPS choices. Real-time 30 FPS is not guaranteed.
Convert a movie on your Mac; use a lower FPS if the hardware stutters.

```sh
brew install ffmpeg   # if needed
python3 tools/prepare_media.py mp4 movie.mp4 movie-2ds.mp4 --fps 30
python3 tools/prepare_media.py mp4 movie.mp4 movie-2ds-15.mp4 --fps 15
python3 tools/prepare_media.py movie movie.mp4 movie.uvm --fps 12
python3 tools/prepare_media.py jpeg picture.png picture.jpg
```

Use existing `SD:/ultraos/media/movies/` and `photos/` folders.
Legacy UVM/UIM and baseline JPEG (up to 4096×4096, 8 MiB) are supported.
Movie seeking is available for prepared MP4, not legacy UVM. Direct
AAC/FLAC/OGG/H.264/HEVC/subtitles are not implemented. No streaming.

## Controls

| Input | Action |
|---|---|
| A | Open/activate; press again to confirm installed game or local homebrew launch |
| B | Back/cancel active library scan; Home B exits |
| L / R or touch dock | Home, Games, Media, Settings |
| D-pad / Circle Pad | Move through game grid or menus |
| Touch game tile/row | Select; touch selected tile again to request/confirm |
| Touch game search field | Search title/name or ID using software keyboard |
| X | Refresh current library; Home/Settings refresh all |
| Y | Cycle game/media filters |
| SELECT in Games | Favourite/unfavourite selected title |
| SELECT in Music | Cycle playback mode |
| D-pad left/right in Music/Photos | Previous/next compatible file |
| A in Cinema | Pause/resume/replay |
| Touch movie progress / D-pad L/R | Seek / +/-10 seconds in prepared MP4 |
| Timer A/X/Y | Start-pause/reset/cycle timer mode |
| File manager X/Y/SELECT/R/L | Copy/paste/new folder/rename/refresh |
| Save backups Y | Backup history |
| Retro Y | Choose emulator |
| Tools B | Back; during a transfer, cancel |
| START | Exit |

Installed titles use normal APT launch requests on exit; recents records
requested launches. Games > Apps and Tools > Files can request a direct .3dsx handoff on a
compatible Rosalina loader. If unavailable, open the app in Homebrew
Launcher. The retro library uses the same loader and optional ROM argument.

## Compatibility and recovery

The first CPU framebuffer logo and first GPU Home frame precede
the optional embedded font, exact MCU query and media/catalog allocation.
The standard PTMU path is retained and delayed to status polling after Home. Exact MCU is requested by an
independent detached worker; even if its IPC blocks the drawing loop does not
wait for it. No MCU RTC service. Brightness, DSP and storage still use guarded
native requests only as needed. Certain system services have no universal IPC
timeout; actual permissions depend on your homebrew environment.

Automatic safe Home ignores preferences temporarily, disables modern font,
artwork, automatic exact battery and animations and uses list mode. It is
chosen after an incomplete startup/guarded operation. It does not erase
media or preferences. To use the system font persistently, write `0` to
`SD:/solis/font-rc2.txt` (a plain text file), hold X on launch, or select System in Appearance.

If a freeze recurs, keep the known working executable; send the last line of
`SD:/solis/boot.log` and whether the software logo, GPU splash, or Home appeared.
`boot-prev.log` retains the last previous run. Hold L while launching for
software-console recovery. Press A to request safe Home, X/Y to view logs,
START/B to return.

For an independent text-only recovery executable:

```sh
make recovery
```

Copy `Solis-Recovery.3dsx` to `SD:/3ds/Solis-Recovery/Solis-Recovery.3dsx`.
It doesn't initialize Citro3D/Citro2D, decode media or scan titles.

## Verification and release status

`make test-lite` runs the fresh host-side MP3, file tools, catalog,
mock installed-title scanner, startup and font tests. `make test` also
builds the core JPEG/MP4 regression suite with host libjpeg available.
The 1.5 tests retain the 1.2 snapshot, mailbox and scanner tests, and 1.3 backdrop validation and orientation checks. Camera additions test RGB565 channel conversion, preview tiling and corner orientation, QVGA/VGA dimensions, invalid input, Home and camera touch geometry, and source-level entry/shutter/lifecycle checks. All test-lite checks passed. The host libjpeg headers are absent here, so the
full core JPEG/MP4 suite and the native camera JPEG encoder were not built here. See TESTING.md.

**This is the 1.5 source release, not a precompiled or hardware-certified
release.** The current environment lacks devkitARM and the native headers,
so the final ARM link, real AM/loader service behavior, font appearance,
FPS and device stability are not verified. The design is intentionally
conservative, but your original 2DS remains the final test environment.

Third-party notices: `include/third_party/minimp3/LICENSE` (CC0),
`assets/OFL.txt` for DM Sans and its embedded BCFNT derivative. The font and
art preparation tools are optional; the media samples are original synthetic
test inputs.

Solis is independently developed homebrew, not affiliated with Nintendo,
AYN, iiSU or Apple. No hardware modifications, streaming, system-file writes,
title downloads or 5GHz support.
