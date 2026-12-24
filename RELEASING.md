# First public release checklist

Solis 1.0.0 resets the public release series after the private 1.7.0 development build.
Treat the first GitHub release as a **pre-release** until the native build
and physical 3DS-family checklist are green.

## Create the repository

1. Make a new repository named Solis under your GitHub account. Start private
   if you want to review the code first. Create an empty repository (do not
   initialize remote README, license or gitignore files).
2. Extract the source archive, and open the extracted project directory in
   Terminal. Do not upload your real SD card or game backups.
3. Review the MIT attribution, the bundled asset notices and the working tree;
   keep the private paths, keys, saves and personal media out.
4. Either upload the project's files with GitHub's web upload, or initialize Git:

```sh
git init -b main
git add .
git status --short
git diff --cached --stat
git commit -m "Initial public Solis source release"
git remote add origin https://github.com/YOUR-USERNAME/Solis.git
git push -u origin main
```

Replace YOUR-USERNAME with your own GitHub username. The ZIP already contains
the GitHub workflow, issue templates, pull request template and ignore list.
Do not commit generated native binaries.

## Verify the build

- Check Actions > Host regression tests and Build Solis CIA.
- Confirm both compile and package jobs complete. Download the Solis-1.0-CIA
  artifact from the successful run; it includes the CIA, checksum and notices.
- The Native 3DS build workflow remains available manually for 3DSX and recovery
  builds; local CIA compilation is optional. See START-HERE.md.
- Test the new binary on an original 2DS and the other available 3DS-family models as an installed CIA and, separately, with normal Homebrew Launcher.
- Follow TESTING.md. Check camera/photo saving, movie resume, brightness,
  launch handoff and recovery; record what was not tested.
- Review linked dependency notices before redistributing binaries.
- Mark known problems in GitHub Issues.

## Publish the release

On the GitHub Releases page, draft a release tagged `v1.0.1`.
Use the title **Solis 1.0.1 — Camera & Direct Home**. Include the
1.0.1 changelog, any device test findings and known limitations.
Select the pre-release checkbox until verified. GitHub provides source
archives automatically. Attach only the compiled, tested .cia (and optional .3dsx) and applicable
license notices if you are ready to distribute them.

For future versions, update VERSION, the RSF remaster major version, CHANGELOG.md, screenshots, release notes
and tests. Do not claim a native build or hardware test passed until it has.
