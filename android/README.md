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

    powershell -File android/build_native.ps1        # native libraries, 2 jobs
    cd android
    $env:JAVA_HOME='D:\Android\jdk\jdk-17.0.21.1+2'; $env:ANDROID_HOME='D:\Android\Sdk'
    $env:JAVA_TOOL_OPTIONS='-Djava.io.tmpdir=D:\Android\tmp -Djdk.net.unixdomain.tmpdir=D:\Android\tmp'
    D:\Android\deps\gradle-8.9\bin\gradle.bat assembleDebug --max-workers=2

`build_native.ps1` builds `app/jni/CMakeLists.txt` with CMake and Ninja
outside Gradle (so the number of compile jobs is ours) and copies the
libraries to `ctp2NativeLibs`. When source files are added to the game, run
`py -3 android/app/jni/gen_sources.py` (it reads the Makefile.am files).

## Game data on the device

The game runs in its external files folder,
`/sdcard/Android/data/org.ctp2.overhaul/files`, with:

- `civpaths.txt` (this folder's `data/civpaths.txt`), `appstr.txt` and
  `anet.inf` (from beside ctp2.exe);
- `ctp2_data/default` (gamedata, aidata, uidata, graphics, sound; videos are
  not played yet) and `ctp2_data/english`, from your own copy of the game.

Install the app once (it makes the folder), copy with adb from PowerShell (Git
Bash rewrites `/sdcard/...` paths), then let the app read folders adb made:

    adb shell chmod -R a+rwX /sdcard/Android/data/org.ctp2.overhaul/files/ctp2_data /sdcard/Android/data/org.ctp2.overhaul/files/save

The game's standard output and error go to `stdout.txt` and `stderr.txt`
in the same folder.
