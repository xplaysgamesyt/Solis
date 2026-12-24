# Solis performance design (1.1.0 installed launcher)

Solis no longer draws a separate software splash. The first GPU frame is
Home drawn with safe defaults and the System font. The input loop begins
without waiting for a single startup SD preferences or battery request.
A low-priority one-shot job rotates the boot log, reads recovery flags and
preference files, and hands the UI a complete snapshot. Until that result is
ready, settings edits and library indexing wait, but page navigation, exit
and explicit camera entry remain available. No auto-loaded optional font.
Standard PTM and automatic exact battery service requests run in separate
workers. Stale battery data expires; missing services do not stall Home.
Media folder creation is deferred until needed. There is no automatic Home
title warm-up. Installed launches discovery only on request, including the
optional saved Games startup page if the user has not navigated yet.

Camera uses two alternating receive buffers and a user-selectable VGA or lower-bandwidth QVGA configuration. VGA is preferred; QVGA remains the fallback. Receive and error waits are bounded, the other buffer
is armed before conversion, and consecutive failures trigger fresh events,
full reopen, then an alternate configuration. The UI never waits for the
camera worker during capture or recovery.

Installed discovery uses a low-priority native thread and a bounded SPSC
mailbox. It enumerates both media, publishes verified IDs, then reads cached
or actual metadata one title at a time. UI polling never waits for a native
title request; updates are bounded per frame. A checksummed last-seen snapshot
provides immediate browseable results without making them launchable until AM
verification. X bypasses metadata cache. Cancellation is cooperative; a native
request in progress must finish before the worker can fully stop. Exit cleanup
has a bounded join and can detach a stuck worker, with state alive until
process termination. Other filesystem work remains cooperative on the UI
thread and individual calls or shared service contention may still stall.

Game icon pixels are held once in a keyed catalog. Native textures upload
once when a screen slot changes. Fast is still the default. Both profiles load one selected-title SIB1 or local JPEG backdrop, then optional cover, using an independent background job after a 200 ms navigation idle. Fast skips optional square thumbnails and animations; Balanced may load thumbnails.
The selected image is prioritized over thumbnails, and misses are cached.
The two-entry hero cache and 48-entry thumbnail cache bound memory use.
No game-art file reads run inside the draw path. Cached textures are uploaded
during GPU drawing. Artwork waits during active music or transfers; selected artwork can load while installed titles are being discovered. A generation check prevents stale images from replacing the selection.

Music keeps bounded minimp3 file reads and four DSP buffers. Movies keep
the indexed MJPEG/PCM path with a lazily allocated 400×224 Sharp profile and the existing lower-memory Fast profile; changes do not add unsupported codecs. File
transfers remain 64 KiB incremental verified copies with readback CRC,
no overwrite and explicit cancellation. Tools are opened on demand.

The new Home/Games shell uses bounded solid shapes, the same native textures and dirty-screen rendering. Full-screen crop uses the same bounded hero texture; direct JPEG crop and decoding happen outside drawing.

These changes reduce blocking work and memory churn. Timing has not been
benchmarked on an original 2DS and slow hardware/service calls may still
cause hitches. Fast and System font are the compatibility defaults.

Quick controls defer cooperative artwork/directory tasks while open; installed metadata worker polling remains bounded. Movie resume writes only on explicit viewer close or normal exit, not each frame. Physical timings are not measured here.

The console-volume reader starts on demand, samples at 250 ms only when
the hardware position is displayed, backs off after failures, and triggers
only necessary display redraws. Model detection is lazy. Both use a separate
low-priority worker; no volume-related IPC is needed during initial Home.
