# LaTeX Live Editor

A native Qt 6 desktop LaTeX editor with a live, embedded PDF preview. The editor and PDF viewer share a 50/50 split pane, compilation runs off the UI thread, and compiler errors in the log are clickable.

## Table of contents

- [Features](#features)
- [Requirements](#requirements)
- [Quick start (recommended)](#quick-start-recommended)
- [Setup guide](#setup-guide)
  - [Option A — Bundled dependencies (Linux/macOS)](#option-a--bundled-dependencies-linuxmacos)
  - [Option B — vcpkg (Linux, macOS, Windows)](#option-b--vcpkg-linux-macos-windows)
  - [Option C — System packages](#option-c--system-packages)
- [Build step by step](#build-step-by-step)
- [Running the app](#running-the-app)
- [Configuration](#configuration)
- [Usage](#usage)
- [Troubleshooting](#troubleshooting)
- [Project layout](#project-layout)

## Features

- Custom `QPlainTextEdit` editor with line numbers, current-line highlighting, auto-indentation, and LaTeX syntax highlighting
- Commands, environments, math (`$...$`, `\[...\]`, math environments), comments, and matched/unmatched braces
- Poppler-Qt6 PDF renderer with high-DPI page caching, zoom, fit-to-width, page navigation, and scroll-position preservation across rebuilds
- Asynchronous `QProcess` compilation in a dedicated worker thread with an 800 ms debounce
- Build log drawer with clickable `[line N]` links that move the editor cursor
- pdflatex (two passes) or tectonic support, with a configurable executable path
- New, Open, Save, Save As, Export PDF, Undo/Redo, and standard keyboard shortcuts

## Requirements

| Component | Minimum | Notes |
| --------- | ------- | ----- |
| CMake | 3.22 | Build system |
| C++ compiler | C++17 | GCC, Clang, or MSVC |
| Qt | 6.5 | Widgets module (`qtbase`) |
| Poppler | — | Qt 6 bindings (`poppler-qt6`) |
| LaTeX engine | — | `pdflatex` (TeX Live/MiKTeX) **or** `tectonic` |
| pkg-config | — | Optional; used to locate `poppler-qt6` |

You need a LaTeX engine at runtime, not to build. Either `pdflatex` on your `PATH` or the bundled `tectonic` binary works.

## Quick start (recommended)

On Linux or macOS, the included `run.sh` configures, builds, and launches the editor in one step:

```bash
git clone <your-repo-url> LATEXEditor
cd LATEXEditor
./run.sh
```

`run.sh` is smart about dependencies:

- If the bundled Poppler Qt6 prefix exists in `.deps/poppler-qt6`, it exports `POPPLER_QT6_ROOT` and `LD_LIBRARY_PATH` automatically.
- If the bundled Tectonic engine exists in `.deps/bin/tectonic`, it selects it as the compiler automatically.
- If `VCPKG_ROOT` is set (or `~/vcpkg` exists), it passes the vcpkg toolchain to CMake.
- On macOS with Homebrew, it sets `CMAKE_PREFIX_PATH` for `qt@6` and `poppler`.

> The first Tectonic build downloads LaTeX support files into `~/.cache/Tectonic`. Subsequent builds work offline.

To open the bundled sample immediately:

```bash
./run.sh eg/test.tex
```

`run.sh` takes any arguments and forwards them to the application, so the path above loads `eg/test.tex` on startup.

## Setup guide

Pick **one** of the following approaches. Option A is fastest if the bundled dependencies are present; Option B is the most portable; Option C uses your OS package manager.

### Option A — Bundled dependencies (Linux/macOS)

The repository can ship prebuilt Poppler Qt6 bindings and a Tectonic binary under `.deps/`:

```text
.deps/
  bin/tectonic                         # LaTeX engine
  poppler-qt6/
    include/poppler/qt6/               # headers
    lib64/libpoppler-qt6.so*           # shared library
```

With these present, no root access is required. Just run:

```bash
./run.sh
```

The script wires up the paths for you. If the directories are missing, use Option B, Option C, or drop the prebuilt files into those locations yourself.

### Option B — vcpkg (Linux, macOS, Windows)

The repository includes a `vcpkg.json` manifest that installs Qt and Poppler with Qt support automatically.

1. Install and bootstrap vcpkg if you do not already have it.

   Linux/macOS:

   ```bash
   git clone https://github.com/microsoft/vcpkg.git "$HOME/vcpkg"
   "$HOME/vcpkg/bootstrap-vcpkg.sh"
   export VCPKG_ROOT="$HOME/vcpkg"
   ```

   Windows PowerShell:

   ```powershell
   git clone https://github.com/microsoft/vcpkg.git C:\vcpkg
   C:\vcpkg\bootstrap-vcpkg.bat
   $env:VCPKG_ROOT = "C:\vcpkg"
   ```

2. Configure and build. CMake reads `vcpkg.json`, installs the dependencies on first configure, then compiles the app.

   Linux/macOS:

   ```bash
   cmake -S . -B build -DCMAKE_TOOLCHAIN_FILE="$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake"
   cmake --build build --parallel
   ```

   Windows (PowerShell):

   ```powershell
   cmake -S . -B build `
     -DCMAKE_TOOLCHAIN_FILE="$env:VCPKG_ROOT\scripts\buildsystems\vcpkg.cmake" `
     -DVCPKG_TARGET_TRIPLET=x64-windows
   cmake --build build --config Release --parallel
   ```

   > The first vcpkg configure can take a long time because it builds Qt and Poppler from source.

3. Run.

   Linux/macOS:

   ```bash
   ./build/latex-live-editor
   ```

   Windows:

   ```powershell
   .\build\Release\latex-live-editor.exe
   ```

   On Windows with vcpkg dynamic linking, make sure the Qt and Poppler DLLs are discoverable. Either add `%VCPKG_ROOT%\installed\x64-windows\bin` to `PATH`, or deploy them next to the executable with `windeployqt`.

### Option C — System packages

Use your OS package manager when the required Qt 6 and Poppler Qt6 versions are available.

Debian/Ubuntu:

```bash
sudo apt update
sudo apt install cmake g++ pkg-config qt6-base-dev libpoppler-qt6-dev texlive-latex-base
cmake -S . -B build
cmake --build build --parallel
./build/latex-live-editor
```

Fedora:

```bash
sudo dnf install cmake gcc-c++ qt6-qtbase-devel poppler-qt6-devel texlive-scheme-basic
cmake -S . -B build
cmake --build build --parallel
./build/latex-live-editor
```

Arch Linux:

```bash
sudo pacman -S cmake gcc qt6-base poppler texlive-basic
cmake -S . -B build
cmake --build build --parallel
./build/latex-live-editor
```

macOS with Homebrew:

```bash
brew install cmake qt@6 poppler tectonic
export CMAKE_PREFIX_PATH="$(brew --prefix qt@6);$(brew --prefix poppler)"
cmake -S . -B build
cmake --build build --parallel
./build/latex-live-editor
```

The build uses `pkg-config` to find `poppler-qt6` when available, then falls back to vcpkg's CMake package, then to `POPPLER_QT6_ROOT`.

## Build step by step

If you prefer explicit control, the build always follows the same three steps:

1. **Configure** — generates the build system in `build/`.

   ```bash
   cmake -S . -B build
   ```

   Add `-DCMAKE_TOOLCHAIN_FILE=.../vcpkg.cmake` for vcpkg, or set `POPPLER_QT6_ROOT=/path/to/poppler` for a custom Poppler prefix.

2. **Build** — compiles `latex-live-editor`.

   ```bash
   cmake --build build --parallel
   ```

   For a release binary, add `-DCMAKE_BUILD_TYPE=Release` at configure time (single-config generators) or `--config Release` (multi-config generators such as Visual Studio).

3. **Run** — launches the app, optionally opening a file.

   ```bash
   ./build/latex-live-editor eg/test.tex
   ```

To probe dependency resolution without compiling, remove `build/` and re-run the configure step; CMake reports any missing Qt or Poppler package.

## Running the app

| Platform | Command |
| -------- | ------- |
| Linux/macOS (Makefiles/Ninja) | `./build/latex-live-editor` |
| Linux/macOS (Xcode/Ninja multi-config) | `./build/Release/latex-live-editor` |
| Windows (Visual Studio) | `.\build\Release\latex-live-editor.exe` |
| Windows (MinGW/Ninja) | `.\build\latex-live-editor.exe` |
| Any platform | `./run.sh` (Linux/macOS) |

Pass a `.tex` file path as the first argument to open it on launch. Without an argument, the editor starts with an empty document.

## Configuration

The app stores its settings with `QSettings`:

- Linux: `~/.config/LatexLive/LatexLiveEditor.conf`
- macOS: `~/Library/Preferences/com.LatexLive.LatexLiveEditor.plist`
- Windows: the registry under `HKCU\Software\LatexLive\LatexLiveEditor`

Environment variables override saved settings at startup:

| Variable | Purpose |
| -------- | ------- |
| `LATEX_LIVE_ENGINE` | `pdflatex` or `tectonic` |
| `LATEX_LIVE_PROGRAM` | Absolute path to the compiler executable |
| `POPPLER_QT6_ROOT` | Prefix containing `include/poppler/qt6` and `lib`/`lib64` |

Inside the app, use **Build → Engine** to switch between pdflatex and tectonic, and **Build → Configure program...** to set an absolute executable path. Changes are persisted between sessions.

## Usage

- Type in the left pane; after 800 ms of inactivity the source is saved and rebuilt automatically if auto-compile is enabled.
- Press `Ctrl+B` or use the Compile button for a manual build.
- Click `[line N]` in the build log to jump to the reported source line.
- Use `Ctrl+wheel` in the preview to zoom; use the toolbar to fit to width or move between pages.
- Choose **Build → Engine → pdflatex/tectonic** to switch engines, and **Build → Configure program...** to set an absolute executable path.
- Use **File → Export PDF...** to copy the last successfully built PDF to a location of your choice.

Keyboard shortcuts: `Ctrl+N` New, `Ctrl+O` Open, `Ctrl+S` Save, `Ctrl+Shift+S` Save As, `Ctrl+E` Export PDF, `Ctrl+B` Compile, `Ctrl+=` Zoom In, `Ctrl+-` Zoom Out, `Ctrl+0` Fit to Width.

Supporting files (`.bib`, `.cls`, `.sty`, images, etc.) next to the opened `.tex` file are copied into the temporary build directory so `\input` and `\includegraphics` keep working.

## Troubleshooting

**CMake cannot find Qt 6**

```text
Could not find a package configuration file provided by "Qt6"
```

Install the Qt 6 development package, or point CMake at it:

```bash
cmake -S . -B build -DCMAKE_PREFIX_PATH=/path/to/qt6
```

With Homebrew: `export CMAKE_PREFIX_PATH="$(brew --prefix qt@6)"`.

**CMake cannot find poppler-qt6**

```text
Could not find poppler-qt6. Install it via vcpkg (poppler[qt]) ...
```

Install `libpoppler-qt6-dev` / `poppler-qt6-devel`, use the vcpkg manifest, or set:

```bash
export POPPLER_QT6_ROOT=/path/to/poppler-prefix
cmake -S . -B build
```

The prefix must contain `include/poppler/qt6/poppler-qt6.h` and `lib` or `lib64/libpoppler-qt6.so`.

**The app starts but compilation fails immediately**

The LaTeX engine is missing or misconfigured. Install `tectonic` or a TeX distribution, or set the executable explicitly:

```bash
export LATEX_LIVE_ENGINE=tectonic
export LATEX_LIVE_PROGRAM=/full/path/to/tectonic
./build/latex-live-editor
```

**`libpoppler-qt6.so` is not found at runtime**

The library directory is not on the loader path. For the bundled prefix:

```bash
export LD_LIBRARY_PATH="$PWD/.deps/poppler-qt6/lib64:$PWD/.deps/poppler-qt6/lib:$LD_LIBRARY_PATH"
```

`run.sh` does this automatically.

**First compile is slow or needs network access (Tectonic)**

Tectonic downloads its LaTeX support bundle to `~/.cache/Tectonic` on first use. Allow network access for the initial build; later builds are offline. To force a warm-up download ahead of time:

```bash
./.deps/bin/tectonic --version
```

**Windows: missing Qt/Poppler DLLs**

Add `%VCPKG_ROOT%\installed\x64-windows\bin` to `PATH`, or run `windeployqt build\Release\latex-live-editor.exe` and copy the Poppler DLLs beside the executable.

**A stale build fails after switching dependencies**

Remove the build directory and reconfigure:

```bash
rm -rf build
cmake -S . -B build
cmake --build build --parallel
```

## Project layout

```text
CMakeLists.txt
vcpkg.json
run.sh
.deps/                 # optional bundled Poppler Qt6 + Tectonic
eg/test.tex            # sample document
src/
  main.cpp
  MainWindow.h/.cpp
  LatexEditor.h/.cpp
  LatexHighlighter.h/.cpp
  PdfViewer.h/.cpp
  CompilerManager.h/.cpp
  Theme.h/.cpp
```
