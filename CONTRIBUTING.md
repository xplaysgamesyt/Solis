# Contributing to Solis

Solis is an independent, native handheld launcher. It is not a port or fork
of an Android launcher. The project is organized for maintainers to review
small changes and test on original 2DS/3DS hardware.

## Start here

- Read README.md, FEATURES.md, TESTING.md and LUMA-INTEGRATION.md.
- Build with devkitARM and libctru/Citro2D. Never edit firmware or boot9strap
  for routine app testing. Use the installed CIA or standard Homebrew Launcher.
- On desktop, run `make test-lite` (C++17, zlib, Python 3, Pillow).
  Full host tests add libjpeg development headers: `make test`.
- For a change to UI dimensions, adjust both rendering and hit tests, and
  update the illustrative preview. Native screens are 400x240 and 320x240.

## Suggested maintainer areas

| Area | Responsibilities |
|---|---|
| Platform | boot, libctru services, safe loader and console diagnostics |
| Catalog | incremental indexing, cache and search |
| UI | typography, grid/list, touch and input, theme accessibility |
| Media | decoder bounds, timing, audio and local media |
| QA | device compatibility, test fixtures and regression reports |

These are proposed roles, not an existing team roster. Invite collaborators
only after reviewing source ownership and applicable licenses.

## Review checklist

- Keep original 2DS as the baseline. Avoid New 3DS assumptions.
- No blocking SD reads or decoder work in draw calls.
- Use bounded parsing and explicit error/recovery states. Keep firmware and
  original saves untouched. No new network requirements.
- Include test evidence. State which hardware, toolchain and release were used.
- Keep bundled third-party notices (DM Sans OFL, minimp3 license).
- Use original visual assets or assets you are licensed to redistribute.
- Do not submit copyrighted ROMs, game art, keys, or personal device files.

Original Solis contributions are intended to be MIT-licensed. By submitting a
change for inclusion, ensure you have the right to contribute it under the
project license. Preserve distinct third-party licenses and do not bundle
commercial artwork, firmware, ROMs, keys or personal saves. See RELEASING.md
for the initial public preview checklist.
