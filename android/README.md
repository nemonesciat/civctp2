# Android build

The game for Android (arm64), on SDL2: the same code as the Linux build,
compiled with the NDK, packaged as an app with SDL's Java activity.

## Tools (once)

- Android SDK command-line tools, NDK 28.2.13676358, platform 35, build-tools
  35.0.0, CMake 3.22.1, platform-tools (adb): here in `D:\Android\Sdk`.
- Java 17 (for Gradle and the SDK tools): `D:\Android\jdk`.
- Gradle 8.9 and the SDL sources (SDL2 2.30.12, SDL2_image 2.8.8,
  SDL2_mixer 2.8.1, from libsdl.org's releases) in `D:\Android\deps`
  (`gradle.properties`: `ctp2AndroidDeps`).

## Build

    powershell -File android/build_native.ps1                  # native libraries, 2 jobs
    powershell -File android/build_assets.ps1 -Flavor open     # the data the APK carries
    cd android
    $env:JAVA_HOME='D:\Android\jdk\jdk-17.0.21.1+2'; $env:ANDROID_HOME='D:\Android\Sdk'
    $env:JAVA_TOOL_OPTIONS='-Djava.io.tmpdir=D:\Android	mp -Djdk.net.unixdomain.tmpdir=D:\Android	mp'
    D:\Android\deps\gradle-8.9\bin\gradle.bat assembleOpenDebug --max-workers=2

`build_native.ps1` builds `app/jni/CMakeLists.txt` with CMake and Ninja
outside Gradle (so the number of compile jobs is ours) and copies the
libraries to `ctp2NativeLibs`. When source files are added to the game, run
`py -3 android/app/jni/gen_sources.py` (it reads the Makefile.am files).

## Two installers

The app's first screen (SetupActivity) puts the game's data in place and
then starts the game:

- **open** (`app-open-debug.apk`, about 30 MB): carries the overhaul's own
  data, the files of `ctp2_data` this repository has. On the first start it
  asks for a zip of the player's Call to Power II folder (the one with
  `ctp2_data` in it) and copies the game's own files from it; the
  overhaul's versions stay. This APK holds nothing of Activision's and can
  be shared.
- **personal** (`build_assets.ps1 -Flavor personal`, then
  `assemblePersonalDebug`, about 140 MB): carries everything in your local
  `ctp2_data`, Activision's files included, and needs no import. For your own
  devices only: do not share or publish it.

Both unpack their data on the first start and again after an update (the
data's version changes). Intro and wonder videos are left out for now.

To install, copy the APK to the device and open it (Android asks once to
allow installing from that app), or `adb install -r <apk>`. An update
installs over the old version and keeps the saves when it is signed with
the same key (debug builds: the key in `~/.android/debug.keystore`).

## Files on the device

The game runs in its external files folder,
`/sdcard/Android/data/org.ctp2.overhaul/files`: `civpaths.txt`,
`appstr.txt`, `anet.inf`, `ctp2_data`, `save`, and the game's
`stdout.txt` and `stderr.txt`.

## Play by text

In an email game the end of each human turn saves the turn and opens
Android's share sheet with it (Options > Send Last Turn opens it again);
the next player opens the file from their message with Call to Power II.
