# Stages the game data an APK carries (its assets), for SetupActivity to
# unpack into the app's files folder on first start:
#   -Flavor open      the overhaul's own data: the files of ctp2_data the
#                     repository tracks (anyone may build and share this APK;
#                     the player imports the rest from their own copy)
#   -Flavor personal  everything in your local ctp2_data (with Activision's
#                     files: for your own devices only, never to share)
# Both also carry civpaths.txt, appstr.txt and anet.inf; personal also the
# music (ctp2_code/ctp/music). Intro and wonder
# videos are left out (the Android build plays none yet).
#   powershell -File android/build_assets.ps1 -Flavor personal
param(
    [ValidateSet('open', 'personal')]
    [string]$Flavor = 'open',
    [string]$Out    = ''
)
$ErrorActionPreference = 'Stop'
$repo = Split-Path -Parent $PSScriptRoot
if (-not $Out) { $Out = "D:\Android\build\assets-$Flavor" }
$root = Join-Path $Out 'gamedata'

if (Test-Path $root) { Remove-Item -Recurse -Force $root }
New-Item -ItemType Directory -Force $root | Out-Null

$files = New-Object System.Collections.Generic.List[string]
function Add-File([string]$source, [string]$target) {
    $dest = Join-Path $root $target
    New-Item -ItemType Directory -Force (Split-Path -Parent $dest) | Out-Null
    Copy-Item -LiteralPath $source -Destination $dest
    $files.Add($target.Replace('\', '/'))
}

Add-File (Join-Path $repo 'android\data\civpaths.txt') 'civpaths.txt'
Add-File (Join-Path $repo 'ctp2_code\ctp\appstr.txt')   'appstr.txt'
Add-File (Join-Path $repo 'ctp2_code\ctp\anet.inf')     'anet.inf'

Push-Location $repo
try {
    if ($Flavor -eq 'open') {
        $data = git ls-files ctp2_data/default ctp2_data/english
    } else {
        $data = Get-ChildItem -Recurse -File ctp2_data\default, ctp2_data\english |
            ForEach-Object { $_.FullName.Substring($repo.Length + 1).Replace('\', '/') }
    }
    foreach ($f in $data) {
        if ($f -match '/videos/') { continue }
        Add-File (Join-Path $repo $f) $f
    }
    # The music (Ogg tracks beside ctp2.exe; your own files, not in the
    # repository): the personal build carries it, the open one imports it.
    if ($Flavor -eq 'personal' -and (Test-Path 'ctp2_code\ctp\music')) {
        Get-ChildItem -File 'ctp2_code\ctp\music' -Filter *.ogg | ForEach-Object {
            Add-File $_.FullName ('music/' + $_.Name)
        }
    }
} finally {
    Pop-Location
}

# The list SetupActivity unpacks, after a line with the data's version (a
# new version is unpacked again over the old files).
$version = (Get-Date).ToString('yyyyMMddHHmmss')
Set-Content -Path (Join-Path $root 'files.txt') -Encoding utf8 -Value (@("version $version") + $files)
$size = (Get-ChildItem -Recurse -File $root | Measure-Object Length -Sum).Sum / 1MB
"{0}: {1} files, {2:N0} MB in {3}" -f $Flavor, $files.Count, $size, $root
