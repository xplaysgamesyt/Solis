# 1.1.0 — Focus: release checks

- Local `make test-lite`: passed including settings touch targets, both MP4
  dimensions, seeded background job, camera mock with VGA capture and
  QVGA recovery, and mock packaging/CI checks. FFmpeg produced a silent
  400×224/20 FPS MJPEG test fixture (four frames), confirmed using ffprobe.
  Full host libjpeg decoder tests and ARM SDK build are not available in
  this workspace; GitHub Actions includes both build/test routes.
- On actual original 2DS, verify the first Home frame, library discovery,
  navigation with L/R, then Settings > Quick controls and B back.
- On Games, place a local baseline JPG named by a title ID. Test both
  themes, Fast and Balanced, no artwork fallback, prepared SIB1, and
  rapidly change selected titles. Verify the art matches the selected title.
- Camera: verify actual dimensions on the top display, save a VGA still,
  check orientation, switch to Fast and save a QVGA still. Try both cameras.
  Check sleep/exit/reentry and bounded recovery on real hardware.
- Cinema: convert local video with both profiles, test pause/seek/exit,
  volume slider synchronization, and smoothness. Verify a Sharp video at
  20 FPS before experimenting with higher frame rates.
- Test on the other five family models before claiming verified support.
- Auto-start and return to Solis after closing games remain 2.0 goals.

Historical checklists below are retained for previous releases.

# Solis 1.0.0 Installed Launcher verification

Host `make test-lite` regression suite (including synthetic CIA wrapper tests) passed. The optional JPEG-dependent `make test` extension could not compile because the workspace lacks host jpeglib.h; run it on a host with libjpeg development headers.
Fake title packages in the tests only exercise structure and rejection;
they are not installable. Actual native compilation, packaging and physical
console verification remain pending.

Installed-mode device checklist:

1. Build with the real makerom/bannertool and devkitARM. Check that the output
   is a single-content ordinary SD application matching the documented title
   ID and version. Do not install if the ID belongs to an unrelated title.
2. Install the new CIA using the existing installer. Leave boot.firm,
   boot.3dsx and Luma configuration unchanged. Open via Nintendo HOME Menu.
3. In About, check Installed mode. Verify Home responds immediately,
   saved theme and favourites are retained, and camera/media/Wi-Fi work.
4. Check Games: Solis is not in the list. Select a verified installed game,
   request launch, and check that the normal APT handoff succeeds after cleanup.
   Check the native HOME and POWER menus remain available.
5. Browse Apps. Select a 3DSX file and confirm the helpful HBL fallback,
   not an attempt to chainload in installed mode.
6. Test closing Solis using START, native HOME/close, Y safe mode and the
   L recovery screen. Compare both old and New models when available.
7. Test removing just the Solis title through the regular application
   manager. Confirm that shared media and configuration folders remain.

Prior development verification follows.

# Solis 1.7.0 verification

The host lite suite passed, including mock native Wi-Fi status, saved-network
connection, denial, bounded event waits, SSID sanitation, cancellation, and
existing startup, media, catalog and camera tests. Geometry tests cover all
eight Home tiles, eight Quick Controls shortcuts, Wi-Fi actions and Power
dialogue. Native devkitARM compilation and on-device tests remain pending.

New on-device checklist:

- Launch normally; check that exact battery updates automatically after
  startup, estimates carry a tilde when needed, and sleep/wake refreshes status.
- Check every Quick Controls item in both themes and with System font.
- Tap each dock tab. Press L/R in Games: selection moves a page and the
  dock stays on Games. B cancels scans without jumping to Home.
- With a saved 2.4 GHz connection, open Wi-Fi, Refresh and Connect saved
  Wi-Fi. Test disconnected and denied status; ensure B still works.
- Set up a new network via Nintendo System Settings (no password inside Solis).
- Open Power, choose Cancel, confirm you remain in Solis; then confirm Shut
  down after other tasks finish. If permission is denied, use physical POWER.
- With a fresh launch, short-press physical POWER and verify the Nintendo
  menu remains accessible. Repeat on each supported console where possible.

# Solis 1.6.2 verification

Host regression tests cover independent background jobs blocked on simulated
services, nonblocking polling and bounded shutdown; mock camera interruption
recovery, alternating DMA buffers, explicit shutter, persistent error budget
and re-entry. No native ARM SDK or physical 2DS is available here.

On-device checklist:

1. Back up the prior .3dsx and replace it with a native build of this release.
2. Launch from HBL twice. As soon as Home appears, navigate using the D-pad
   and touch. Note time to first Home and first usable input. Wait several
   seconds and confirm that the battery indicator does not freeze controls.
3. Check saved light/dark theme, volume mode, artwork, favourites and recents;
   make a change after settings load, then relaunch. Check optional DM Sans
   preview still works when selected explicitly; it is not auto-loaded.
4. Open Camera immediately and after Home loads. Check live preview on each
   lens, A/R shutter, timer, grid, still JPEG and gallery. Normal capture
   starts at 320×240. During a transient fault, check recovery and try A
   again after a terminal error; X flips lens.
5. Exit camera with B during startup/recovery and reopen; test sleep/wake,
   both themes and exit. Confirm volume sync and Games still work.
6. If a delay remains, provide the new boot.log and state whether it occurs
   before the first Home frame, during background settings, or after Home.
   For Camera send the complete final status including any result code.

Prior verification follows.

# Solis 1.6.1 verification

The host lite suite passed including all 64 slider positions, independent
manual trim, model ID mapping, mocked native reads, failure backoff/hidden
behavior, bounded worker shutdown and integration checks. Native SDK compile
and physical console validation remain pending.

| Target model | Native build / physical validation |
|---|---|
| Nintendo 2DS | Pending |
| Nintendo 3DS | Pending |
| Nintendo 3DS XL | Pending |
| New Nintendo 3DS | Pending |
| New Nintendo 3DS XL | Pending |
| New Nintendo 2DS XL | Pending |

On each device, use normal HBL launch and the same 3DSX:

1. Verify both displays and touch geometry, Home responsiveness, game scans,
   clock, battery, camera, media and exit. On 3D models, confirm that moving
   the 3D slider does not change the standard 2D layout.
2. Open Quick controls; select Console volume. Move the physical slider
   from mute to maximum and then partway. Check audibility and that the
   percentage follows the quantized slider reading without an extra reduction.
3. Repeat with MP3, WAV, prepared MJPEG MP4 and UVM with audio. Verify pause,
   resume, track change and volume updates. Test at moderate listening volume.
4. Switch to Manual with A or the left label; change the software trim.
   Check that the hardware slider still controls final output. Reduce
   physical volume before switching back to unity gain.
5. Exit/reopen; check both mode and manual trim persist. Sleep/wake and
   reopen each media page; check the reading refreshes.
6. If the HID service denies reads, check for --% and manual fallback.
   Confirm Home still opens and navigation is responsive.
7. Open Settings > About and Tools > Diagnostics. Check model recognition,
   or the generic family label when unavailable; verify recovery and normal exit.

Earlier verification history follows.

# Solis 1.6.0 verification

The host lite suite covers catalog/cache and MP3, artwork tiling, camera
pixel conversion, geometry, movie resume and source-level lifecycle checks.
The native SDK and physical console are not available in this workspace.
Do not mark this release stable until a native build and device checks pass.

1. Launch from HBL twice; Home appears before any installed scan.
2. Check both themes; press X from Home. Test all Quick control touch areas
   and D-pad selection, brightness and volume (only permitted service access),
   theme/profile toggles, Favorites/Recent and music pause/resume.
3. Request SD storage; confirm capacity or an explicit unavailable message.
4. Open Games and verify correct title/artwork orientations, cache updates
   and safe launch confirmation. Test local 3DSX handoff.
5. Play a prepared MJPEG MP4 for more than 5 seconds with more than 10 seconds
   remaining. Close, reopen, check position. X restarts. Repeat with resume
   disabled in Settings > Media. Confirm unrelated files do not resume.
6. Test Camera rear/front, taking a JPEG, grid/timer, cancel, sleep/back.
7. Test Music, photo gallery, managed files/backup exports, recovery and exit.
8. Track actual native frame rate/stalls and first compiler error if any.

All visual previews are illustrations, not console screenshots.
Earlier verification history follows.

# Solis 1.5 verification

`make test-lite` passed (all retained regressions plus camera pixel conversion,
VGA/QVGA corner order, Home and shutter touch geometry, and static camera
entry, explicit capture, lifecycle, queue and save-path checks).
The DM Sans layout illustrations were generated and visually inspected. They
are not live device screenshots. No devkitARM/native camera services or host
libjpeg headers are present here: the actual native build, lens orientation,
JPEG output and capture performance are not verified.

On-device checklist:
1. Build on your Mac and install only the new Solis.3dsx. Keep the older build.
2. Launch from HBL. Confirm Home and Games still load without auto-scanning.
3. Open Camera. Verify a rear live feed, correct orientation and dimensions.
4. Switch to front via X and back again; wait for each lens transition.
5. Turn Grid on and off, set each timer, cancel a timer and confirm no new file.
6. Press A and a touchscreen shutter separately. Inspect both JPEG files in Photos.
7. Test a service failure or unavailable SD folder; verify an error is visible.
8. Press B and reopen; use the sleep switch / HOME and verify capture does not resume automatically.
9. Switch light/dark theme and confirm Camera follows it.
10. If an issue occurs, retain the previous build and send the first compiler error
    or the exact on-screen camera error (without private photos).

Older release evidence follows.

# Solis 1.4 verification

Host regression suite (make test-lite) passed on this workspace; includes full prior lite tests plus center-crop aspect and alignment, large grid touch bounds, and theme hit-area boundaries. Static checks verify theme persistence and status over the artwork. No native devkitARM build or physical display test was possible.

On-device checklist:
1. Launch from HBL. Tap the theme chip at the top-right of Home; check both displays. Exit with START and relaunch to verify the preference persists.
2. Select a game with existing SIB1 art. Check aspect-preserving full-screen crop, status and title legibility. Move to a game without art and verify the native-icon fallback.
3. Test the grid, filters, list mode, search, dock, touch and D-pad. Check an unverified cached title cannot launch.
4. Check Settings > Appearance, all six accent colours, optional font preview, media and file manager.
5. Keep standard system boot files unchanged.

Older release evidence follows.

# Solis 1.3 verification

Host regression suite (make test-lite) passed, including prepared backdrop reader length/magic checks, generator orientation, backdrop-only conversion, and the 1.2 asynchronous scanner. No devkitARM build or physical display test was possible.

On-device checklist:
1. Build on Mac; launch normally from HBL. Open Games and verify native icons appear and the selected name is shown above.
2. Add a prepared SIB1 backdrop for a known title ID. Press X; wait until discovery is complete, then hold selection still. In Fast mode, the wide artwork should appear.
3. Switch rapidly between titles, including one with no art. There should be no stale artwork; select with touch or D-pad.
4. Check legacy JPEG and cover fallback in Balanced. Disable artwork and verify the native-icon fallback.
5. Confirm that file manager, media, themes and list-mode behavior are unchanged.

Older release evidence follows.

# Solis 1.2 verification

Host tests: snapshot checksum/validation, real host threaded mailbox, mocked native worker and delayed metadata, verified IDs before artwork, nonblocking polling and cache refresh. The ARM SDK and actual 2DS are unavailable; no native executable or physical performance results are included.

On-device checklist:
1. Start from normal Homebrew Launcher twice. Home must not automatically index installed titles.
2. Open Games > Installed; try navigating and switching tabs during discovery. IDs should appear before all names/icons.
3. Return Home with B; reopen Games and test X refresh. Do not start a launch while an entry says Checking.
4. After a successful scan, exit normally with START and relaunch. Check that the last-seen library appears quickly and verifies against current IDs.
5. Check Apps, music, file manager, theme and touch targets. Record the displayed discovery stage, elapsed time and boot.log if a problem persists.

Older release evidence follows.

# Solis 1.1 verification

The host tests were rebuilt on this workspace; see `make test-lite`.
The actual libctru/Citro2D toolchain and physical 2DS are unavailable here.
No ARM executable, measured FPS, native link or hardware boot guarantee.

New tests: metadata cache roundtrip, name-only checksum, invalid/corrupt
records, title media separation, mock AM cache reuse and forced reread,
startup marker and progressive publication source assertions. Check on device:
1. Start 1.1 from standard HBL twice, without holding buttons.
2. On the first Installed visit, browse early results. Wait for discovery,
   exit with START, relaunch and compare warm load. Press X for full rescan.
3. Switch Installed/Apps midscan; select a visible title and verify its
   selection stays stable when later entries appear and sorting completes.
4. Force a normal exit during a scan and reopen: no recovery banner.
5. Hold Y: intentionally enter recovery for one session, then exit/reopen.
6. Verify 12-grid captions fit, touch targets, theme, native icon orientation
   and all previously supported functions.

# Solis 1.0 verification

## Regression evidence

The RC1 core regression binary was re-run with identical 1.0 core source
files and fixtures (libjpeg development headers are absent for a fresh core
compile). The 1.0 MP3/file-tools/catalog tests were rebuilt and run using
`make test-lite`. The real installed scanner state machine is compiled with
mock native AM calls to exercise logic, not the SDK or hardware.
Startup/lazy font checks are source-static; the candidate font test models
the reported per-glyph reflection and compares the output to the source TTF.
No actual font appearance or 3DSX binary has been verified here.
- C++17 host suite: timer, list/grid geometry, full icon texture coverage,
  asymmetric orientation flip, bilinear interpolation, battery/brightness maps,
  search and persistence, real 60-frame 30 FPS MJPEG/PCM MP4 decoding,
  invalid MP4 rejection, JPEG, UVM/UIM and WAV metadata.
- Actual file-backed minimp3 decoding: stereo VBR 44.1 kHz, mono CBR 22.05 kHz,
  PCM sample counts, nonzero output, invalid file rejection, basic ID3 tags.
- Embedded font: decompression, CFNT sections, pointer bounds, 95 glyphs,
  alpha tiling and baseline. Thumbnail tool: bounded SIT1 output, JPEG cover and
  backdrop, orientation. All generator tests passed with Pillow installed.
- Startup source ordering and service checks, including font preference migration,
  preview confirmation, reset/recovery, and both ARM integer fixes. RC1 native
  syntax check used upstream libctru and Citro2D/Citro3D headers; those headers
  are not present in the current environment, so 1.0 is not rechecked natively.
- Host tests: centered text geometry, safe path rules, 3DSX header checks,
  multi-chunk file/folder copy, CRC readback corruption detection, cancellation,
  no overwrite or recursive copy, folder/rename, emulator mapping and argv.
- Fresh catalog regression checks: 2-step pump budget, deep app folder scan,
  standalone and boot bundles, same-name and fallback SMDH icons, symlink
  refusal, cancelled and missing paths, file cap, proper launch argv.
- Mock AM test exercises missing port and failed init, one available port,
  sequential count/list/metadata phases, system-title filtering and cleanup.
- Static tests check early Home, delayed battery, independent pending bits,
  cancellation, no SD reads in game render, and font/recovery paths.
- The guarded Luma SD installer was exercised on synthetic SD trees:
  backup of previous Solis, verified installation, unchanged boot and config
  files, invalid executable/missing boot file refusal and symlink refusal.
  This is not a Luma firmware or autoboot test.
- Preview illustrations use the measured button geometry. They are not
  native hardware screenshots.

## Recommended original 2DS test
1. Keep RC2 separately before installing. Open Solis 1.0.1. Check direct System-font Home without a software splash,
   and centered buttons. Native system launch animation may still appear. Appearance >
   Typeface shows a separate DM Sans preview; only accept if upright. Test
   cancellation, acceptance, relaunch, SELECT+X and hold X at launch. Hold Y
   for temporary safe Home. If needed, put 0 in SD:/solis/font-rc2.txt.
2. Open Games. Select several installed titles; ensure upright icons and crisp
   tile edges, list/grid, favourites, search and artwork. X refreshes catalog.
3. Examine battery: reported MCU integer percentage when permitted, else
   explicitly marked ~ estimate, or --% if inaccessible. Charging dot and
   four segment fill should reflect state. Try turning automatic read off.
4. Copy included test MP3 and play. Test mono/stereo, pause/resume, next/previous,
   stop, repeat, shuffle, background browsing, and volume. Verify audio stops
   before movies play and pauses on suspend. Add your own MP3 and matching JPEG.
5. Play the supplied prepared MP4, WAV and JPEG examples. Check A/V sync and speed;
   use lower FPS if necessary. Test photos and timer.
6. Test brightness only through Settings. Hold L to check text recovery; make
   recovery builds a separate diagnostic application.
7. Exit, reopen and check preferences. If an issue occurs, retain RC2 and
   inspect SD:/solis/boot.log and boot-prev.log.

Actual frame rate, DSP playback, MCU access and graphics rendering are
hardware-dependent and still need validation on the user's own 2DS.


## Tool smoke tests on device

8. Open Tools > Files. Create a test folder inside Solis Files, copy an
   expendable test file into it, rename it and check the original remains.
   Test duplicate destination refusal, then cancel a larger test copy.
9. Open Save backups. Choose a game with an existing low-value test save.
   Confirm export, compare resulting files if possible against an independent
   trusted backup, and verify the original save remains loadable. Treat any
   permission error or partial folder as a failed backup, not a success.
10. Add a lawful test ROM and compatible local emulator. Link by platform,
    exit/reopen, then request Play. Verify the emulator opens and whether it
    honors the supplied path. Test Games > Apps handoff separately.
11. Build the calculator sample and place it in the offline store. Install,
    refresh and check the copy matches the input bytes. Try a repeated install
    (should refuse), a package folder and a truncated test file.
12. Compare Balanced/Fast navigation and memory behavior in the same library.
    Check centered button text, long labels, and transfer cancel on the 2DS.

None of the new FS archive, homebrew loader handoff or NDSP paths are verified
on real hardware in this workspace; a successful desktop test is not a
substitute for a native build and device validation.


## 1.0 launch and latency checks

13. From Homebrew Launcher, open Solis. Confirm the real Home is visible
    before any library scanning and controls respond. Compare boot and
    scrolling times to RC2 on the same SD card.
14. Switch to Games > Apps. Check a root .3dsx, a same-name bundle,
    and a nested boot.3dsx bundle. Test fallback filename and sidecar
    metadata. B cancels; X restarts. Switch back to Installed while the
    Apps job is active and verify both finish independently.
15. Confirm launch of a simple trusted local app from Apps and File
    manager. Reopen Solis after returning to Homebrew Launcher. Try a
    malformed fixture to verify launch rejection. Test a launch context
    without chainload support only if already available, not by altering
    the console. Loader success and every app's compatibility still require
    device confirmation.
16. Compare Fast and Balanced profiles. Native icons should appear
    immediately. Balanced art should load only after stopping navigation,
    and wait while music is playing. Test Music refresh, cancel and retry,
    then play a track. Test local store bundle install and Apps refresh.
