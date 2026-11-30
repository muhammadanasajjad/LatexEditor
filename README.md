# LaTeX Live Editor

A native Qt 6 desktop LaTeX editor with a live, embedded PDF preview. The editor and PDF viewer share a 50/50 split pane, compilation runs off the UI thread, and compiler errors in the log are clickable.

## Features

- Custom `QPlainTextEdit` editor with line numbers, current-line highlighting, auto-indentation, and LaTeX syntax highlighting
- Commands, environments, math (`$...$`, `\[...\]`, math environments), comments, and matched/unmatched braces
- Poppler-Qt6 PDF renderer with high-DPI page caching, zoom, fit-to-width, page navigation, and scroll-position preservation across rebuilds
- Asynchronous `QProcess` compilation in a dedicated worker thread with an 800 ms debounce
- Build log drawer with clickable `[line N]` links that move the editor cursor
- pdflatex (two passes) or tectonic support, with a configurable executable path
- New, Open, Save, Save As, Export PDF, Undo/Redo, and standard keyboard shortcuts

## Prerequisites

- CMake 3.22 or newer
- A C++17 compiler
- Qt 6.5 or newer (Widgets)
- Poppler with the Qt 6 bindings (`poppler-qt6`)
- A LaTeX engine: `pdflatex` (TeX Live/MiKTeX) or `tectonic`

## Dependency and build instructions (vcpkg)

The repository includes a vcpkg manifest that installs Qt and Poppler with Qt support automatically.

1. Install and bootstrap vcpkg if you do not already have it:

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

2. Configure and build:

   ```bash
   cmake -S . -B build -DCMAKE_TOOLCHAIN_FILE="$VCPKG_ROOT/scripts/buildsystems/vcpkg.cmake"
   cmake --build build --parallel
   ```

   On Windows, also pass `-DVCPKG_TARGET_TRIPLET=x64-windows`.

3. Run:

   ```bash
   ./build/latex-live-editor
   ```

   On Windows the executable is `build\Release\latex-live-editor.exe`.

Alternatively, run `./run.sh`; it configures, builds, and starts the app. When present, it automatically uses the bundled local Poppler Qt6 prefix in `.deps/poppler-qt6` and the bundled Tectonic engine in `.deps/bin/tectonic`, so no root access is required. The first Tectonic build downloads LaTeX support files into `~/.cache/Tectonic`; later builds are offline. Override the engine or executable with `LATEX_LIVE_ENGINE` and `LATEX_LIVE_PROGRAM`.

## Using system packages instead of vcpkg

Debian/Ubuntu:

```bash
sudo apt install cmake g++ pkg-config qt6-base-dev libpoppler-qt6-dev texlive-latex-base
cmake -S . -B build
cmake --build build --parallel
```

Fedora:

```bash
sudo dnf install cmake gcc-c++ qt6-qtbase-devel poppler-qt6-devel texlive-scheme-basic
cmake -S . -B build
cmake --build build --parallel
```

macOS with Homebrew:

```bash
brew install cmake qt@6 poppler tectonic
export CMAKE_PREFIX_PATH="$(brew --prefix qt@6);$(brew --prefix poppler)"
cmake -S . -B build
cmake --build build --parallel
```

The build uses `pkg-config` to find `poppler-qt6` when available, then falls back to vcpkg's CMake package.

## Usage

- Type in the left pane; after 800 ms of inactivity the source is saved and rebuilt automatically if auto-compile is enabled.
- Press `Ctrl+B` or use the Compile button for a manual build.
- Click `[line N]` in the build log to jump to the reported source line.
- Use `Ctrl+wheel` in the preview to zoom; use the toolbar to fit to width or move between pages.
- Choose **Build → Engine → pdflatex/tectonic** to switch engines, and **Build → Configure program...** to set an absolute executable path.
- Use **File → Export PDF...** to copy the last successfully built PDF to a location of your choice.

Supporting files (`.bib`, `.cls`, `.sty`, images, etc.) next to the opened `.tex` file are copied into the temporary build directory so `\input` and `\includegraphics` keep working.

## Project layout

```text
CMakeLists.txt
vcpkg.json
src/
  main.cpp
  MainWindow.h/.cpp
  LatexEditor.h/.cpp
  LatexHighlighter.h/.cpp
  PdfViewer.h/.cpp
  CompilerManager.h/.cpp
```
# LatexEditor
