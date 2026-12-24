# Solis

**A lightweight, native dual-screen launcher for Nintendo 2DS and 3DS.**

Solis **1.1.0 — Focus** builds on the smooth 1.0 installed launcher and retains the 1.0.1 camera orientation fix. It uses C++17,
devkitARM, libctru and Citro2D for the original 2DS and the rest of the
3DS family. The default build is a stand-alone **CIA application** for
Nintendo HOME Menu. It does not rely on a Solis.3dsx file or install
replacement firmware.

![Solis Home: light and dark](preview-home.png)

[Games](preview-games.png) · [Quick controls](preview-controls.png) · [Camera](preview-camera.png)

*Illustrative 400×240 and 320×240 layouts, at 2× native resolution with
fictional artwork and sample data. The optional DM Sans design is shown; the
system font is the safe default.*

## Features

- Full-screen selected-game artwork, background local-JPEG loading, larger 4×3 icon grid, list mode, search, favourites,
  recents, verified installed-title catalog and local 3DSX browsing.
- Light/dark appearances, six accents, optional DM Sans, centered touch targets,
  clock, four-segment battery reading and Fast/Balanced profiles.
- **Settings > Quick controls**: brightness, physical-slider-synced media volume or manual trim, theme, performance,
  storage, music, shortcuts to favourites and recents, Wi-Fi and Power. Large
  single-line controls keep secondary details on the top display.
- **Wi-Fi**: connection status and SSID, connect to already saved networks,
  native HOME handoff for new network setup.
- **Power**: Cancel-first shutdown confirmation; normal firmware shutdown remains available.
- Automatic battery measurement with four segments and percentage; estimates
  are explicitly marked with a tilde when exact service access is not available.
- **Cinema**: prepared MP4 (MJPEG), Sharp 400×224 and Fast 256×144 profiles, and UVM playback, restart/seek for prepared
  MP4, local last-movie resume bookmark with an opt-out.
- **Music**: MP3 and PCM WAV, playback modes and supported ID3 metadata.
- **Camera and Photos**: native front/rear viewfinder, alternating DMA buffers, automatic recovery, JPEG still capture,
  corrected vertical orientation for preview and new photos, optional grid/timer, local photo gallery. VGA (640×480) is preferred by default; tap the quality option to switch to Fast QVGA (320×240). Failed VGA initialization/recovery tries the alternate mode. Device validation remains required.
- Local file manager, read-only save export, offline homebrew catalog, emulator
  handoff, timer, diagnostics and conservative recovery tools.

See [what is new in 1.1](CHANGELOG.md), [artwork and Cinema guide](docs/1.1-guide.md), [2.0 roadmap](ROADMAP.md), [feature status](FEATURES.md), [testing](TESTING.md) and
[performance notes](PERFORMANCE.md). No game ROMs, firmware, streaming,
online storefront, 5 GHz networking, save restoration or H.264 playback
are included. Hardware permissions and loader handoff vary by launch context.

## Console compatibility

One CIA targets all six Nintendo 3DS-family models:

- Nintendo 2DS, Nintendo 3DS and Nintendo 3DS XL
- New Nintendo 3DS, New Nintendo 3DS XL and New Nintendo 2DS XL

Solis explicitly uses standard 2D 400×240 / 320×240 rendering on every
model and does not request stereoscopic, wide-screen or New-model clock boost
modes. Settings > About and Tools > Diagnostics report the console model if
the ordinary configuration service is available. Model detection is not
required for startup. Native builds and real hardware tests remain pending for 1.1.0;
1.0.0 compiled and ran on a user's original 2DS. The list above describes
targets, not a verified matrix.
Solis is an ordinary installed application for an existing compatible Luma3DS
environment, not a firmware installer.

## Build and install

**Easiest option:** [START-HERE.md](START-HERE.md) explains the new GitHub Actions
CIA builder. It compiles off your Mac and provides an installable artifact if
the complete build succeeds. The native workflow has not yet been run.

Read [CIA build instructions](CIA-BUILD.md) for installing the extra
makerom and bannertool packaging tools on your Mac.

```sh
export DEVKITPRO=/opt/devkitpro
export DEVKITARM="$DEVKITPRO/devkitARM"
export PATH="$DEVKITARM/bin:$DEVKITPRO/tools/bin:$PATH"
make cia-tools
make clean
make
```

The expected result is **Solis.cia**, not a 3DSX forwarder. Copy that
locally built file to your SD card and use your existing CIA installer.
Install to SD, verify title ID 000400000F5A7100 doesn't belong to an
unrelated title, then launch Solis from its Nintendo HOME Menu icon.
Do not overwrite firmware or boot files. [Full instructions](CIA-BUILD.md).

Existing settings and content folders are retained. The optional
`make homebrew` builds a 3DSX fallback; `make recovery` builds the
existing recovery app. Raw 3DSX applications in Games > Apps still need
Homebrew Launcher when Solis itself is running installed. Installed
games use the normal application-jump path after cleanup, with a
HOME Menu fallback if the jump cannot safely be requested.

For a test clean launch, hold Y while starting Solis. System font is used
at cold launch; DM Sans can be explicitly previewed in Appearance.
Hold L at launch for the recovery console.

## Startup and camera troubleshooting

The first Home frame and input loop no longer wait for saved preferences,
log rotation, the standard battery service, or the optional font. While SD
settings are being read, navigation and exit work; preference edits and
library indexing wait for the snapshot to avoid overwriting the user's saved
settings. The saved appearance is applied afterward. Battery queries run in
an independent worker and a dead/stale estimate is displayed as unavailable.

Open Camera normally. A/R takes a photo; if the camera has stopped, A retries
the same lens and X changes lenses. Interrupted receive events cause a
bounded stop/drain/rearm sequence, then a full service reopen and an
alternate resolution attempt. If the camera remains unavailable a final
diagnostic is displayed instead of endlessly restarting. Photos use only
completed buffers, saved at the current camera resolution.

If startup is still slow, note whether Home is already visible or both
screens remain blank before Home, and attach `SD:/solis/boot.log`. It includes the
time from Solis's application entry to the first Home frame and background
SD-read duration when those operations finish. It cannot measure time spent
in the launch environment before Solis is entered. No physical timing or actual
camera operation has been verified for this patch.

## Controls

| Input | Action |
|---|---|
| A / touch | Open / confirm |
| B | Close an overlay or settings group; stop pending library scan |
| D-pad / Circle Pad | Navigate |
| Touch bottom dock | Change Home / Games / Media / Settings |
| L / R in Games | Previous / next library page |
| Settings > Quick controls | Quick controls |
| X in Games / Media | Refresh current library |
| SELECT on Home | Recent collection |
| SELECT in Games | Toggle selected favourite |
| Y in Games / Media | Cycle filters |
| START | Exit |
| Camera A / R, X, Y, L, SELECT | Capture, flip, grid, timer, Photos |

In Quick controls, D-pad selects controls, left/right adjust sliders, A changes
the selected item, and B/X closes. Tap any control directly.

### Wi-Fi
Open Wi-Fi from Home or Quick Controls. Connect saved Wi-Fi sends a request
through the standard AC service. Refresh shows the live connected status
and the current SSID when available. It does not expose or save passwords.
A connection request waits in a background job for up to 12 seconds of event
polling. A stalled firmware IPC can outlast that wait without blocking input.
Only the Nintendo Internet Settings screen can add a new saved network:
Open HOME Menu, then System Settings > Internet Settings > Connection
Settings. If HOME handoff is denied by the current loader, exit normally
and open System Settings yourself. No privileged wireless override is used.
The hardware supports 2.4 GHz only, not a 5 GHz-only network.

### Power and battery
A short physical POWER press remains managed by Nintendo's own menu; Solis
does not hijack it or change Luma3DS. Open Power from Home or Quick Controls
for the Solis confirmation. Cancel is selected first. Shut down closes media,
ends jobs and saves pending preferences before requesting a documented power-off
service. If the service is denied or cleanup cannot be confirmed, Solis displays
instructions for using the physical POWER button rather than forcing power off.
Never remove the SD card while the console is powered on.

Battery is automatic during normal operation (no old battery-auto preference
needed). The exact MCU percentage is requested about every 15 seconds and the
standard PTM estimate about every five, using independent background jobs.
An estimate is prefixed with ~; --% means unavailable. Settings > Device >
Battery reading requests a fresh reading. Recovery mode avoids optional service
queries. Native readings and power-off still require physical validation.

### Media volume

Console mode is enabled by default for both music and movies. Move the
physical volume slider to change the console's output. Solis shows the
slider position as a rounded percentage (0–63 hardware steps mapped to
0–100%) in Quick controls, Media settings and relevant playback displays.
It reads the slider about every 250 ms while the value is visible, in a
low-priority worker rather than delaying Home or navigation. This is a
position indication, not a measurement of acoustic loudness.

Open Settings > Quick controls. Select the volume row and press A, or
tap its left-hand label, to switch between Console and Manual. You can also
switch in Settings > Media using A or the Console/Manual button. The right
slider/bar is an indicator in Console mode and an adjustable software
trim in Manual mode. Manual trim still respects the physical console slider.
Console mode leaves the software gain at 100% (unity), so it does not apply
the hardware volume twice. Lower the physical volume first before returning
to Console mode if you were using a low manual trim.

If a service denies the reading, the value is shown as `--%` instead of a
fabricated number; native output control still belongs to the console.
You can choose Manual to set an independent software trim. Both the selected
mode and previous manual trim are saved separately. No preferences are
written just because the physical slider moves. Recovery mode does not
activate the console-volume reader.

Prepared MP4 resumes at the last saved position when its path, file size,
modification time, frame count and FPS match; X in the player restarts. Bookmarks persist on normal close or exit
and are not written every frame. Settings > Media > Resume movies turns
this off and requests deletion of the bookmark. UVM is not seekable.

## Local content

| Type | SD folder |
|---|---|
| Homebrew | `/3ds/` |
| Movies | `/ultraos/media/movies/` |
| Music | `/ultraos/media/music/` |
| Photos | `/ultraos/media/photos/` |
| Game artwork | `/solis/backdrops/`, `/solis/covers/`, `/solis/thumbs/` |
| Managed file workspace | `/solis/files/` |
| Save exports | `/solis/backups/` |
| Offline app packages | `/solis/store/` |

The repository includes original sample media and folder templates. Use your
own lawful local content. See the [previous release guide](docs/previous-release-guide.md)
for detailed media conversion, artwork preparation, camera controls and
tool usage. For normal use, Luma integration only means launching the
homebrew through the existing launcher; [advanced notes](LUMA-INTEGRATION.md)
are optional experimental documentation.

## Development

```sh
make test-lite   # desktop C++17, zlib, Python 3 and Pillow
make test        # additionally requires desktop libjpeg headers
make recovery    # native recovery build
```

See [architecture](ARCHITECTURE.md), [contributing](CONTRIBUTING.md) and
[release checklist](RELEASING.md). GitHub Actions definitions cover host
regression tests, a manual native build and an automated CIA build on
devkitPro's official container. The 1.0.0 installed build succeeded in the user's GitHub workflow; 1.1.0 is pending.

**Release status:** Source release candidate. Host lite regression tests pass;
native ARM compilation, physical display/audio/camera behavior and real-device
performance have not been independently verified in this workspace. Test on
an original 2DS before marking a public release stable.

## License

Original Solis code is licensed under [MIT](LICENSE). See
[third-party notices](THIRD_PARTY_NOTICES.md) for DM Sans, minimp3 and external
toolchain libraries. Solis is an independent community project, not affiliated
with Nintendo, Apple or any Android launcher.
