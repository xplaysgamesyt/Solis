# Solis 1.1.0 — Focus
Build the installed launcher without compiling on your Mac.

## Updating your existing Solis repository
If you already built the CIA, use GitHub Desktop > Repository > Show in Finder.
Extract the new full project and copy **its contents** into the existing
repository folder, including hidden files (Finder Command + Shift + period).
Replace existing project files when asked. Do not copy or delete the existing
.git directory. Commit to main, then Push origin; the build should start
automatically. Download Solis-1.1-CIA from the successful new Actions run and
install the new application version over the existing Solis title. Confirm the
title ID is unchanged: 000400000F5A7100.

## Option A: GitHub Desktop (recommended if Terminal is difficult)
1. Unzip the complete project.
2. Install and open GitHub Desktop from https://desktop.github.com and sign in
   with your own GitHub account.
3. Choose File > Add Local Repository and choose the extracted project folder.
   If Desktop says it is not a Git repository, choose to create one there.
   Keep the existing files, including the MIT license. If it asks whether to
   initialize a README or add a license, leave those options unchecked.
4. Commit the project files if Desktop shows uncommitted changes. Publish the
   repository to your account, keeping it private for now.
5. On GitHub, open the repository's Actions tab, choose Build Solis CIA, and
   watch the run. When it turns green, open the run summary and download
   Solis-1.1-CIA from Artifacts.
6. Extract that artifact and follow INSTALL.md.

## Option B: Terminal and GitHub
1. Unzip the complete project.
2. Create an empty private GitHub repository called Solis. Do not add a README,
   .gitignore or license; these files already exist in this project.
3. In Terminal, navigate into the extracted Solis-1.1.0 folder
   (type `cd ` then drag the folder from Finder onto Terminal, then Enter).
4. Run the following commands. Replace YOUR_USERNAME with your GitHub account
   name. If Git asks you to sign in, use its normal authentication flow.

   ```sh
   git init -b main
   git add .
   git commit -m "Solis 1.1"
   git remote add origin https://github.com/YOUR_USERNAME/Solis.git
   git push -u origin main
   ```

   Alternatively, publish the folder from GitHub Desktop. Ensure the entire
   project is included, including .github/workflows, not just individual
   source folders. Use your existing repository instead if you already have
   one; do not overwrite its history.
5. On the repository page, go to Actions > Build Solis CIA. It starts
   automatically on a push to main or master. You can also use Run workflow
   on that page.
6. When the run turns green, open its summary and download the artifact
   named **Solis-1.1-CIA**. Extract it to get Solis.cia. Use the included
   INSTALL.md to install it on the SD card.

The build uses the official devkitPro Linux image and upstream MakeROM and
bannertool release assets pinned to v0.18.4 and 1.2.3 (MakeROM 0.19.0 has a minor-version bug). It does not need your
Mac devkitPro installation or a local 3DSX, and does not include Nintendo
firmware. GitHub Actions requires an account and available minutes. No
GitHub files are published automatically by ChatGPT.

## If Actions fails
Open the red run, then its first failed step. Copy the actual error line
(or download its log) and send it back. A failed build never uploads a CIA.
Do not install the intermediate native inputs.

## Important
This is a visual and media update, not a fully tested replacement HOME Menu.
The existing Solis C++ features remain intact. No firmware or system title
is overwritten. You still start Solis by selecting its own HOME icon.
The CI script and package structure checks were tested locally with mock
tool outputs. The actual native build and installation still require testing.
