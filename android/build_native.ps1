# Builds the game's native libraries for Android (arm64-v8a) with CMake and
# Ninja, 2 compile jobs, and copies them where the Gradle app takes them
# (gradle.properties: ctp2NativeLibs). Then build the app:
#   powershell -File android/build_native.ps1
#   cd android; D:\Android\deps\gradle-8.9\bin\gradle.bat assembleDebug --max-workers=2
param(
    [string]$Sdk   = 'D:\Android\Sdk',
    [string]$Deps  = 'D:\Android\deps',
    [string]$Build = 'D:\Android\build\arm64',
    [string]$Out   = 'D:\Android\build\jniLibs',
    [int]$Jobs     = 2
)
$ErrorActionPreference = 'Stop'
$cmakeBin = Join-Path $Sdk 'cmake\3.22.1\bin'
$ndk      = Join-Path $Sdk 'ndk\28.2.13676358'
$jni      = Join-Path $PSScriptRoot 'app\jni'

if (-not (Test-Path (Join-Path $Build 'build.ninja'))) {
    & "$cmakeBin\cmake.exe" -G Ninja -S $jni -B $Build `
        "-DCMAKE_MAKE_PROGRAM=$cmakeBin\ninja.exe" `
        "-DCMAKE_TOOLCHAIN_FILE=$ndk\build\cmake\android.toolchain.cmake" `
        -DANDROID_ABI=arm64-v8a -DANDROID_PLATFORM=android-24 `
        -DCMAKE_BUILD_TYPE=Release "-DCTP2_ANDROID_DEPS=$Deps"
    if ($LASTEXITCODE) { throw 'cmake configure failed' }
}
& "$cmakeBin\ninja.exe" -C $Build "-j$Jobs"
if ($LASTEXITCODE) { throw 'native build failed' }

$abiDir = Join-Path $Out 'arm64-v8a'
New-Item -ItemType Directory -Force $abiDir | Out-Null
Get-ChildItem $Build -Recurse -Filter 'lib*.so' |
    Where-Object { $_.FullName -notmatch 'CMakeFiles' } |
    ForEach-Object { Copy-Item $_.FullName $abiDir -Force; $_.Name }
