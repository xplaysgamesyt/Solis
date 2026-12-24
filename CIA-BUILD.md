# Build the installed Solis 1.0 launcher

This release builds an **SD-installed application** from original Solis source.
The title is not a forwarder to a 3DSX and never reads /boot.3dsx as its
executable. No Nintendo ROM, SDK, keys, firmware or system-title files are
included or required. Your existing Luma3DS environment remains unchanged.

## Easy build option

Use [START-HERE.md](START-HERE.md) to build the CIA in GitHub Actions. The
following local Mac instructions are optional.

## 1. Required Mac tools

- Existing devkitPro 3DS development toolchain (devkitARM, libctru, Citro2D,
  Citro3D, 3dstools including smdhtool).
- 3DS zlib and libjpeg portlibs.
- Python 3 and GNU Make.
- **makerom** from [Project_CTR](https://github.com/3DSGuy/Project_CTR/releases)
  (choose a macOS build appropriate for your computer, or follow its
  [upstream build instructions](https://github.com/3DSGuy/Project_CTR/blob/master/makerom/BUILDING.md)).
- **bannertool** from [the maintained project](https://github.com/carstene1ns/3ds-bannertool).
  If no suitable macOS binary is provided, its source has a CMake build:

  ```sh
  git clone https://github.com/carstene1ns/3ds-bannertool.git
  cd 3ds-bannertool
  cmake -B build -DCMAKE_BUILD_TYPE=Release
  cmake --build build
  ```

  Find the built bannertool executable and supply its path below. The CMake
  project documents any dependencies needed on your platform. Building the
  tools natively is appropriate for Apple Silicon; make sure an Intel-only
  executable is not being mistaken for an ARM64 tool.

Solis does not download tools or run remote scripts during a build.
The standard devkitPro installation may not include these additional
packaging programs.

## 2. Build

Open Terminal in the extracted **Solis-1.0-Launcher** folder.

```sh
export DEVKITPRO=/opt/devkitpro
export DEVKITARM="$DEVKITPRO/devkitARM"
export PATH="$DEVKITARM/bin:$DEVKITPRO/tools/bin:$PATH"

make cia-tools
make clean
make -j2
python3 tools/build_cia.py --verify
```

If makerom or bannertool is not on PATH, point Make directly at the two
executables. Replace the sample paths with the actual locations:

```sh
make -j2 MAKEROM="/path/to/makerom" BANNERTOOL="/path/to/bannertool"
```

Successful output: **Solis.cia**. The build first links Solis.elf and creates
Solis.smdh, then packages them with the original 256x128 banner and a silent
banner audio track. It does NOT need a Solis.3dsx.

The package script checks ELF architecture, SMDH metadata, title identity,
version and CIA structure before publishing the new output. It does not
verify Nintendo signatures or replace on-device tests. A failed packaging
run leaves the prior CIA untouched; do not install an earlier file by mistake.

If your Mac lacks portlibs, use devkitPro's existing package manager:
`dkp-pacman -S --needed 3ds-zlib 3ds-libjpeg-turbo`.

## 3. Install and launch

1. Back up your currently working Solis.3dsx and SD data before testing.
2. Copy your locally built Solis.cia to a folder such as SD:/cias/.
3. Use the existing CIA installer on your Luma3DS console to install the
   Solis application to SD (not NAND). Inspect the package's title ID:
   **000400000F5A7100**. If that ID is already assigned to an unrelated
   app, stop instead of overwriting it.
4. Go back to Nintendo HOME Menu and open the Solis icon. If it is presented
   as a new gift, open the gift first.
5. Check Settings > About: it should say Installed mode. Open Games and
   select a verified installed title; A confirms the selected title, a second
   A requests the application jump.

The new title ID is a Solis project assignment, not a guarantee of
global uniqueness. Keep this identity stable for subsequent releases.
When removing Solis, use normal title management for just that title.
No automatically written boot or configuration files are part of installation.

**No HBL needed to open Solis itself.** Raw 3DSX apps still require an
appropriate Homebrew Launcher environment. The installed Solis version will
not try to run those files directly; use the existing HBL for them. The 3DSX
compatibility target remains available using `make homebrew`.

This is a user-space launcher, not a replacement for HOME Menu or an
automatic power-on launcher. The HOME and POWER buttons continue to be
handled by the firmware. Do not copy the CIA to boot.firm or boot.3dsx.
Do not install it as a system title. Firmware and Luma configuration should
remain intact.

## 4. Verification

The portable regression suite and mocked packaging tests are run with
`make test-lite`. No physical 2DS, devkitARM SDK, makerom or bannertool was
available in the authoring workspace. The JPEG-dependent full host test also requires development headers not available here. Native compile, actual package creation,
installation and game handoff are therefore still pending on your hardware.
