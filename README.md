# present

A cross-platform (Windows, macOS, Linux) slide-show creation and presentation
tool written in modern C++ with Qt 6.

`present` is also meant as a **proving ground**: a real, non-trivial codebase
where developers can sharpen their C++, Qt, CMake and tooling skills. The build
setup tries to explain itself. If something is missing, it tells you what and
how to fix it.

## Quick start

### 1. Get the dependencies

You need a C++20 compiler, CMake ≥ 3.25, Ninja and Qt (see
[`dependencies.json`](dependencies.json) for the exact versions). A helper
script checks for all of them and tells you how to install whatever is missing:

```sh
python3 scripts/setup_deps.py              # check only: changes nothing
python3 scripts/setup_deps.py --install    # download Qt into ~/Qt (no sudo, no Qt account)
python3 scripts/setup_deps.py --install --with-build-tools   # ...also CMake + Ninja into .venv/
```

On Windows use `py` instead of `python3`.

The script downloads official Qt binaries using
[aqtinstall](https://github.com/miurahr/aqtinstall), installed into a
project-local `.venv/`, and writes `local.cmake` so CMake finds that Qt. It
never runs `sudo`. When you need system packages (a compiler, or on Linux the
OpenGL/X11 libraries Qt uses), it prints the exact command for your distro.

### 2. Build, test, run

**Linux / macOS**

```sh
make build        # configure (first time) + build, debug
make test         # run the GoogleTest suite through CTest
make run-debug    # launch under gdb (Linux) or lldb (macOS)
make help         # all targets
```

**Windows (or any OS) with VS Code**

1. Open this folder in VS Code and install the recommended extensions when
   prompted (CMake Tools, C/C++, and on macOS CodeLLDB).
2. When CMake Tools asks for a preset, choose **Debug (Windows / MSVC)**
   (`windows-debug`), or **Debug (Linux / macOS)** (`debug`) elsewhere.
3. In **Run and Debug**, pick the entry for your OS and press **F5**. If CMake
   Tools asks for a launch target, choose `present`.

CMake Tools sets up the Visual Studio compiler environment automatically. On
Windows, the build runs `windeployqt` so the app runs straight from the build
directory. To build from a terminal on Windows, use a *Developer PowerShell for
VS* and run the same commands the Makefile uses:

```powershell
cmake --preset windows-debug
cmake --build --preset windows-debug
ctest --preset windows-debug
```

**Giving a talk:** use the optimized build (`windows-optimized`, or
`optimized` / `make run-optimized` on Linux and macOS). It's a full `Release`
build with link-time optimisation, so animations, video and embedded web
pages run far faster than in the debug build. The app lands in
`build/windows-optimized/bin/present.exe`. The `release` presets are
RelWithDebInfo: optimised, but still debuggable.

## How the build is organised

| File | Role |
|---|---|
| `CMakeLists.txt`, `src/*/CMakeLists.txt` | **The build system.** Everything else wraps it. |
| `CMakePresets.json` | Named configurations (`debug`, `release`, `windows-debug`, …). Used by the Makefile, VS Code and CI alike. |
| `Makefile` | Shortcuts for Linux/macOS. Each target is one `cmake`/`ctest` command; read it. |
| `dependencies.json` | Single source of truth for third-party versions, read by CMake, the setup script and CI. |
| `scripts/setup_deps.py` | Dependency checker/installer (Python standard library only). |
| `local.cmake` *(generated, git-ignored)* | Where *your* Qt lives. Delete it to re-detect. |
| `.vscode/` | Shared VS Code settings, launch configs, tasks and extension recommendations. |
| `.github/workflows/ci.yml` | Builds and tests on Linux, macOS and Windows for every push. |

**Why Ninja?** CMake doesn't compile anything itself. It generates input
for a build tool. Ninja is a small, fast one that behaves the same on every
OS, builds in parallel by default, and makes no-op/incremental rebuilds
near-instant. It ships with Visual Studio, Homebrew and most Linux distros.

**Third-party code** that isn't Qt (GoogleTest, cpp-httplib) is downloaded by
CMake's `FetchContent` at configure time, pinned by version and SHA-256.

## Architecture

```
src/core/     present_core    Document model. QtCore only, so it's unit-testable headlessly.
                                Presentation    QAbstractListModel of Slides
                                SlideNavigator  "which slide is current", shared by every view
src/capture/  present_capture Live mirroring of a screen, window or screen region onto a
                                slide (Qt Multimedia QScreenCapture / QWindowCapture). One
                                capture session, fanned out to every view of the slide.
src/media/    present_media   A slide's video (Qt Multimedia QMediaPlayer) and the audio
                                mixer that sends mic + video sound to a virtual microphone.
src/remote/   present_remote  Audience viewing from phones/browsers on the same network:
                                HTTP (cpp-httplib) serves a viewer page; Qt WebSockets push
                                slide changes live. Speaker notes are never sent.
src/app/      present         Qt Widgets editor (slide list, properties, notes) with a
                                Qt Quick canvas (QQuickWidget); full-screen show in a
                                separate QQuickView on the projector screen.
              qml/SlideView.qml  The one slide renderer, used by both editor and show.
tests/        present_tests   GoogleTest + GoogleMock; one executable, each TEST visible to CTest.
```

Using the same `SlideView.qml` in the editor and in the show means what you
edit is exactly what the audience sees.

### Live capture

**Slide → Add Live Capture** puts a live mirror of your desktop on the current
slide. Hover over it and use the **⧉ Source** button (bottom-right) to pick a
whole screen, a single window, or a region of a screen (drag out a rectangle).
This works in the editor and during the full-screen show, so you can switch
what you're showing without leaving the deck.

| Platform | Screen | Window | Region |
|---|---|---|---|
| Windows | ✅ | ✅ | ✅ |
| macOS | ✅ | ✅ | ✅ (needs the Screen Recording permission) |
| Linux (X11) | ✅ | ✅ | ✅ |
| Linux (Wayland) | depends on Qt / portal | ❌ | ❌ (see [docs/future.md](docs/future.md)) |

Verified so far on Linux (X11); the Windows and macOS entries are what Qt
Multimedia documents and still need confirming on real machines.

Remote viewers see a still of the capture, refreshed once a second.

### Video and the virtual microphone

**Slide → Add Video from URL…** (or **Add Video File…**) puts a video on the
current slide. Use a direct media link (`.mp4`, `.webm`, `.m3u8`) or a file;
links to web pages, such as YouTube watch links, won't play. Click the video
or press **K** or **P** in the show to play and pause.

The **Audio Mixer** dock mixes your microphone with the video's sound into a
virtual audio device, so a meeting app can use the mix as its microphone. See
[docs/virtual-devices.md](docs/virtual-devices.md) for setting up the device
on each OS.

### Remote viewing

**Show → Start Remote Viewing** starts the servers, and the status bar shows
the URL(s) audience members can open on the same Wi-Fi, e.g.
`http://192.168.1.20:41234/`. Your OS may ask to allow incoming connections the
first time.

## Contributing

Ideas that are planned but deliberately postponed live in
[docs/future.md](docs/future.md); add to it when you find one.

- Run `make test` before pushing. CI runs the same tests on all three OSes, with
  warnings treated as errors (`-DPRESENT_WARNINGS_AS_ERRORS=ON`). Do the same
  locally with `cmake --preset debug -DPRESENT_WARNINGS_AS_ERRORS=ON`.
- Format with `make format` (clang-format, config in `.clang-format`).
- New dependency? Add it to `dependencies.json` and `cmake/PresentDependencies.cmake`,
  and check its license is compatible (see below).

## License

`present` is released under the [MIT License](LICENSE).

It uses Qt under the LGPL v3. Qt is linked dynamically, which is what LGPL
compliance needs for an MIT project. Use only LGPL (not GPL-only) Qt modules
unless the project decides otherwise. Qt HttpServer is GPL, which is why the
HTTP side uses the MIT-licensed cpp-httplib. GoogleTest is BSD-3-Clause.
