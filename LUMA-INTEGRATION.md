# Solis 1.0 + Luma3DS

Solis is a normal installed user-space launcher for the original 2DS and
all six 3DS-family models. Luma3DS and boot9strap remain as-is. The intended
installation is a standalone CIA compiled from Solis itself, not a forwarder,
replacement HOME Menu, firmware file or ARM9 payload.

## Recommended: installed application

Follow [CIA-BUILD.md](CIA-BUILD.md). The default `make` runs the CIA packaging
step. Install the application to SD using your existing title installer,
then open its own HOME Menu icon. Solis has the project-specific ordinary
application title ID 000400000F5A7100. Verify it does not conflict with an
unrelated title before installing.

No firmware, bootloader, Luma settings, or root boot files need to be changed.
The console's regular HOME and POWER controls are retained. Automatic
power-on startup is not configured in this release.

## Optional compatibility version

The same project can still build a 3DSX for testing within Homebrew Launcher:

```sh
make homebrew
python3 tools/install_luma.py check "/Volumes/2DS"
python3 tools/install_luma.py install "/Volumes/2DS"
```

The optional helper checks existing root boot files, backs up the old Solis
3DSX on your Mac and verifies the copy. It never writes firmware or Luma's
configuration. Replace the example volume path with your SD card's real name.

Raw 3DSX applications normally need the appropriate homebrew loading context.
The installed CIA build can browse them but directs you to Homebrew Launcher
for their execution. Installed games use a verified-title APT jump after
cleanup. No direct-start/boot override is configured or necessary.

## Rollback

Close Solis and use the standard title manager to remove only its own
installed application if necessary. Keep your existing Homebrew Launcher and
previous compatible Solis 3DSX as a fallback. Shared settings, artwork, media,
backups and games are not changed by removing the Solis title.

Native compilation, CIA packaging, installed-mode startup and title
handoff on real hardware are still pending validation.
