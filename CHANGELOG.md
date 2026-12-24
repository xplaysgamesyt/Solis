# Solis release notes

## 1.1.0 — Focus

- Selected-title full-screen local artwork, compact title/action overlays, enlarged icon grid, refreshed Home, light and dark themes.
- Decode selected JPGs on a background worker in both Fast and Balanced; retain SIB1 and cover support, bounded cache and native-icon fallback.
- Prefer 640×480 VGA still capture, with selectable 320×240 Fast mode and automatic alternate-mode recovery.
- Cinema Sharp: 400×224 prepared MJPEG MP4, 20 FPS target by default; retain Fast 256×144 and older UVM media.
- Move Quick Controls into Settings; preserve native input, volume synchronization, direct Home startup and existing CIA title identity.
- Power-on launch and direct return after games are 2.0 integration milestones, not implemented in 1.1. Native build and physical validation pending.

## 1.0.1 — Camera & Direct Home

- Correct vertical camera orientation in the viewfinder and newly saved JPEGs,
  at both QVGA and VGA. No additional DMA transfers or changes to the camera
  recovery logic.
- Remove the Solis software splash and its two VBlank waits. The first
  application-rendered screen is Home; native system launch UI and recovery
  controls remain unchanged.
- Retain the 1.0.0 build fix for the battery diagnostics controls.
- 1.0.0 was reported running smoothly on an original 2DS. The new camera pixel
  and startup changes pass portable checks; rebuild and verify on hardware.

## 1.0.0 — Installed Launcher (public version series reset)

- Default CIA build directly from Solis ELF and SMDH; no Solis.3dsx dependency.
- Original HOME Menu icon/banner, stable SD application identity and version metadata.
- Verified installed title handoff queued until orderly cleanup; never show or open Solis itself.
- About and Diagnostics identify installed or homebrew context; raw 3DSX launch fallback is explicit.
- Fixed obsolete PTM diagnostics variable; all previous features retained.
- Host regression / mock packaging tests passed; actual native build and device validation still pending.

Previous development versions follow below.

## 1.7.0 — Network & Controls

- Wi-Fi dashboard: saved-network connection, live status and SSID, native network settings route.
- Automatic exact MCU battery polling with explicitly marked standard estimate fallback.
- Eight Home tiles, bigger Quick Controls buttons, large upper-screen details, refreshed light/dark previews.
- Touch-only main dock; L/R page Games; B cancels a library scan without leaving the tab.
- Cancel-first Power dialogue, orderly cleanup and service-permission fallback to the native POWER menu.
- Wi-Fi mock tests and navigation/confirmation regression tests; native SDK build and physical checks pending.

## 1.6.2 — Fast Start & Camera Recovery

- First Home accepts navigation without waiting for SD preferences or log rotation; asynchronous startup reads and preference-safe gating of edits.
- Standard battery initialization/read/exit moved to a separate background job; stale readings expire and failed reads retry. Exact battery remains separate with nonblocking service lookup.
- Always start with System font; optional DM Sans remains explicitly selectable. Saved Games startup is honored only if the user has not already navigated.
- Camera uses two alternating, preallocated RGB565 receive buffers, waits on completion/error events together, and arms the spare buffer before processing a frame.
- Default QVGA (320×240), bounded stop/drain/rearm with fresh error events, full reopening, and VGA alternate configuration; press A after terminal failure to retry the same lens.
- Boot log timing for first Home and background reads. Host mocks exercise blocked jobs and camera interrupts; native build/device verification remains pending.

## 1.6.1 — Console Sync

- Default console-volume mode for MP3, PCM WAV and supported movie audio; hardware slider position shown as a percentage.
- Separate manual media trim with persistent mode and trim values; avoid doubling the hardware volume attenuation.
- On-demand low-priority slider reader, 250 ms sampling, error backoff and stale-value handling; no physical-slider-triggered SD writes.
- Explicit standard 2D display setup and model reporting for 2DS, 3DS, 3DS XL, New 3DS, New 3DS XL and New 2DS XL.
- Host logic, mock worker and source integration regressions pass. Native build, output behavior and hardware compatibility remain pending.

## 1.6.0 — First Public Preview

- Porcelain and graphite palettes, redesigned dashboard, centered Home tiles, original new app icon.
- Quick controls with brightness, software media volume, theme, performance, favourites, recents, storage and music.
- Last-watched prepared MP4 resume with file identity validation, X restart and opt-out in Media settings.
- Clean public-project README, MIT license, dependency notices, contributor workflow, native CI configuration and release checklist.
- Retained Games artwork, native camera, local multimedia and tools.
- Host regression tests pass; native compilation and original 2DS verification still pending.

## 1.5 — Aperture

- Built-in native RGB565 camera viewfinder with explicit shutter, grid, timer, and front/rear switching.
- JPEG capture to local Photos folder with temporary-file publish; automatic VGA/QVGA startup fallback.
- Bounded low-priority capture worker, no Home startup camera initialization, stop on leaving and suspend.
- Separate Camera and Photos Home tiles, centered six-tile layout and light/dark camera controls.
- Camera host regression checks passed; ARM build and device validation still required.

## 1.4 — Eucalyptus

- Original paper/eucalyptus and charcoal-green appearances; persisted theme quick switch on Home.
- Full-screen center-cropped gallery art, floating status and title trays, rounded game tiles and compact dock.
- Coordinated home, settings, media and tools palette; preserve existing user accents.
- Native 1.2 scan worker, 1.3 artwork cache and all prior features retained.
- Host regression plus layout geometry tests passed; native GPU verification pending.

## 1.3 — Gallery

- Wide 400×205 artwork stage, compact bottom caption and 4×3 icon-first grid.
- Prepared SIB1 RGB565 backdrops in Fast and Balanced; legacy JPEG/cover in Balanced.
- Selected image priority, two-entry cache, slow-scan protections retained.
- Host regression and SIB1 validation/orientation tests; native 2DS testing pending.

## 1.2 — Horizon

- No automatic Home indexing; background AM enumeration and metadata worker.
- Verified title IDs published before metadata; nonblocking mailbox and cancel.
- Validated last-seen snapshot, legacy cache migration, explicit verification before launch.
- Graphite palette, consistent selection, Recent shortcut, elapsed discovery status.
- Host-thread and mock slow-AM regression tests; native build/device verification pending.

## 1.1 — Horizon

- Separate render/optional-font recovery guards from routine scan logs.
- Genuine progressive installed/homebrew results, usable during indexing;
  preserve selected entry across publications.
- Validated per-title on-SD metadata cache, AM enumeration before cache use;
  X forces native metadata reread; corrupt records fall back safely.
- Home idle pre-index, no title operation before first rendered page.
- Original focus panel, accent selection, labelled 12-cell grid, same touch bounds.
- Team contribution guide, test workflow and issue templates.
- Host regression evidence; native performance and rendering still unverified.


Solis 1.0 is the first numbered source release, based on RC2. It retains
the original dual-screen interface, preferences, offline media, file
manager, read-only save backup, external-emulator integration, local
package store and compatibility recovery shortcuts.

## Changes
- Guarded Mac SD-card installer with verified copy, previous Solis backup,
  and optional local-only staging for experimental Luma Hbmenu autoboot.
- Real Home as first GPU frame; deferred media folder creation and battery IPC.
- Independent, cooperative Apps and Installed catalogs; visible-tab priority,
  bounded directory scans, cancel and retry.
- Homebrew launch from Games and File manager; deeper nested discovery,
  boot.3dsx bundles, embedded or separate SMDH, loader diagnostics.
- Fast default when no profile has been explicitly set; Balanced artwork
  reads/decodes after navigation settles. No game-art SD reads in draw calls.
- Retained RC2 font preview, known-good System font default, X/Y/L recovery,
  plus the two reported audio build fixes.
- New host catalog and mock AM tests; full native build and physical device
  validation are still required. No FPS claims or universal app compatibility.

See README.md for installation, TESTING.md for verification and FEATURES.md
for included functionality and limits.
