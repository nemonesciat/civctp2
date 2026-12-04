# Call to Power II Overhaul

*Working title; a name for this edition is still to be decided.*

A free, non-commercial overhaul of **Call to Power II** (Activision, 2000), built on the
[Apolyton CTP2 Source Code Project](https://github.com/civctp2/civctp2), which has
maintained the game's released source code since Activision published it in 2003.

The game never got a sequel. This project improves and extends it, while staying a game
you can still mod the way you mod CTP2 today.

> **Status:** early. The code builds on Windows with Visual Studio 2022 and reaches the
> main menu. No gameplay changes yet.

---

## Goals

The overhaul areas are still to be chosen. Candidates under consideration:

- **AI**: smarter strategy, war-fighting, diplomacy and city management.
- **Balance**: the tech tree, units, economy and the late game.
- **Interface**: quality-of-life fixes, fewer clicks, better information, high resolutions.
- **New mechanics**: things the original design hinted at but never finished.
- **Modern platform**: stability, 64-bit, current Windows and Linux.

Each goal gets its own section here once work on it starts.

## Principles

1. **Free, forever.** Activision's source licence allows personal, non-commercial use
   only. Nothing from this project is ever sold.
2. **Never ship Activision's game files.** The repository holds code and the Apolyton
   data changes only. Players supply the original art, sound and data from their own
   copy of the game (CD, GOG or Steam).
3. **C++, modernized step by step.** No rewrite from scratch. Self-contained new modules
   (for example a map generator plug-in or modding tools) may use another language, such
   as Rust, behind a C interface.
4. **Keep mods, scenarios and saves working.** Where possible, new behaviour is switched
   on through the game's text data files rather than hard-coded, so modders can opt in,
   opt out or tune it.
5. **Small, explained changes.** One improvement per branch, with commit messages that
   say *why*, so anyone can follow what changed relative to the original.

## Repository layout

| Path | What it is |
|---|---|
| `ctp2_code/` | The engine source (C++). See the [engine guide](doc/ENGINE.md). |
| `ctp2_data/` | Game data: rules (`gamedata/`), AI tuning (`aidata/`), UI layouts (`uidata/`). Only Apolyton's changed files are in git. |
| `Scenarios/` | Scenario packs. |
| `bin/` | Build tools used by the Windows build: `flex`, `byacc` and helpers. |
| `NASM/` | The NASM assembler and its Visual Studio integration files, needed to build FFmpeg. |
| `doc/` | Documentation, including the [engine guide](doc/ENGINE.md). |
| `OVERHAUL.md` | This file. |

### Branches

| Branch | Purpose |
|---|---|
| `master` | An exact mirror of the upstream Apolyton project. Never committed to directly. |
| `overhaul` | The overhaul itself. All finished work is merged here. |
| `fix/...`, `feature/...`, `docs/...` | One branch per change, merged into `overhaul` with a merge commit. |

To pull in upstream improvements:

```powershell
git fetch upstream
git switch master
git merge --ff-only upstream/master
git push origin master
git switch overhaul
git merge master
```

## Building on Windows

### One-time setup

1. **Visual Studio 2022 Community** with the *Desktop development with C++* workload, plus
   these individual components: *MSVC v141 – VS 2017 C++ x64/x86 build tools*,
   *Windows 10 SDK (10.0.19041.0)* and *Windows 11 SDK (10.0.22621.0)*.
2. **NASM.** Unzip `NASM/nasm-2.16.03-win64.zip` and copy `nasm.exe` and `ndisasm.exe`
   into `C:\Program Files\Microsoft Visual Studio\2022\Community\VC\`. Copy
   `NASM/nasm.props`, `nasm.targets` and `nasm.xml` into
   `...\2022\Community\MSBuild\Microsoft\VC\v170\BuildCustomizations\`. Both steps need
   administrator rights.
3. **`CDKDIR` environment variable**, set to this repository's `bin` folder, for example
   `C:\...\CCTP\bin`. Restart Visual Studio after setting it.
4. **A `tmp` folder** at the root of the drive that holds the repository, for example `C:\tmp`.

### Game data

Copy `ctp2_data`, `ctp2_program` and `Scenarios` from your installed game into the
repository **without overwriting existing files**, so the Apolyton versions win. For music,
copy `ctp2_program/ctp/music/*` to `ctp2_code/ctp/music/`.

These files are Activision's and must never be committed. They show up as untracked; list
them in `.git/info/exclude`, which is local to your machine. Run this **right after
copying**, before you create any files of your own, or it will hide those too:

```powershell
git ls-files --others --exclude-standard | Add-Content .git/info/exclude
```

### Build and run

Open `ctp2_code/ctp/civctp.sln`, choose **Final-SDL** and **x64**, and build. Or, from a
terminal:

```powershell
& "C:\Program Files\Microsoft Visual Studio\2022\Community\MSBuild\Current\Bin\amd64\MSBuild.exe" ctp2_code\ctp\civctp.sln /m /p:Configuration=Final-SDL /p:Platform=x64
```

The game is built to `ctp2_code\ctp\x64\ctp2.exe`. Run it from that folder.

| Configuration | Use it for |
|---|---|
| `Final-SDL` | Playing; optimized. |
| `Debug-SDL` | Stepping through code; slow, with asserts and logging. |
| `Logging-SDL` | Optimized, with logging. Best for following what the AI is doing. |

The non-SDL configurations use the legacy DirectX renderer, which is kept only for reference.

For Linux, see the upstream [README](README.md#building-on-linux).

## Changes from upstream

| Change | Branch | Summary |
|---|---|---|
| Windows build fix | `fix/windows-build` | Builds succeed when the repository path contains spaces. Quoted the `flex`, `byacc` and `ctpdb` build steps; fixed FFmpeg's use of `max_align_t` under MSVC. |
| Project docs | `docs/project-docs` | This file and the [engine guide](doc/ENGINE.md). |

## Credits and licence

- **Call to Power II** © 2000 Activision. The source code is used under Activision's
  source code licence; see [`EULA - Source Code for CTP2.md`](EULA%20-%20Source%20Code%20for%20CTP2.md).
  This project is not made or supported by Activision.
- The **Apolyton CTP2 Source Code Project** and its contributors, whose two decades of
  work this builds on.
- Bundled libraries (SDL2, FFmpeg, FreeType, zlib, libtiff, NASM) carry their own licences
  in `ctp2_code/libs/` and `NASM/`.
