#!/usr/bin/env python3
"""Check for, explain, and optionally install the dependencies needed to build `present`.

Run with no arguments to get a report of what is installed and what is missing,
with the exact commands to fix each gap on your system. Nothing is downloaded
or installed unless you pass --install.

    python3 scripts/setup_deps.py                 # check only (safe)
    python3 scripts/setup_deps.py --install       # also download Qt via aqtinstall
    python3 scripts/setup_deps.py --install --with-build-tools   # ...and CMake + Ninja

What --install does:
  * creates a project-local virtualenv in .venv/ (never touches system Python)
  * pip-installs `aqtinstall` there and uses it to download the official Qt
    binaries for your OS into ~/Qt (or --qt-root)
  * with --with-build-tools, also pip-installs CMake and Ninja into .venv/
  * writes local.cmake so CMake (from make, VS Code, or the CLI) finds that Qt

What it never does: run sudo, or install a C++ compiler / system libraries.
For those it prints the command for you to run, so you can see what changes.

Only the Python standard library is used, so this runs on a fresh machine.
"""

from __future__ import annotations

import argparse
import importlib.util
import json
import os
import platform
import re
import shutil
import subprocess
import sys
from dataclasses import dataclass, field
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parent.parent
MANIFEST_PATH = REPO_ROOT / "dependencies.json"
LOCAL_CMAKE = REPO_ROOT / "local.cmake"
VENV_DIR = REPO_ROOT / ".venv"

IS_WINDOWS = sys.platform == "win32"
IS_MAC = sys.platform == "darwin"
IS_LINUX = sys.platform.startswith("linux")
MACHINE = platform.machine().lower()
IS_ARM64 = MACHINE in ("arm64", "aarch64")


# --------------------------------------------------------------------------- output

def _supports_color() -> bool:
    if os.environ.get("NO_COLOR"):
        return False
    if os.environ.get("CI"):
        return True
    return sys.stdout.isatty() and (not IS_WINDOWS or "WT_SESSION" in os.environ)


_COLOR = _supports_color()


def _c(code: str, text: str) -> str:
    return f"\033[{code}m{text}\033[0m" if _COLOR else text


def heading(text: str) -> None:
    print("\n" + _c("1", text))


def ok(text: str) -> None:
    print(f"  {_c('32', '[ ok ]')} {text}")


def missing(text: str) -> None:
    print(f"  {_c('31', '[miss]')} {text}")


def warn(text: str) -> None:
    print(f"  {_c('33', '[warn]')} {text}")


def info(text: str) -> None:
    print(f"         {text}")


def hint(cmd: str) -> None:
    print(f"         {_c('36', '$ ' + cmd)}")


# --------------------------------------------------------------------------- helpers

def load_manifest() -> dict:
    with MANIFEST_PATH.open(encoding="utf-8") as fh:
        return json.load(fh)


def parse_version(text: str) -> tuple[int, ...]:
    """'3.28.1' -> (3, 28, 1). Ignores suffixes such as '-rc1'."""
    m = re.match(r"(\d+(?:\.\d+)*)", text.strip())
    return tuple(int(p) for p in m.group(1).split(".")) if m else ()


def run(cmd: list[str], **kwargs) -> subprocess.CompletedProcess:
    """Run a command, capturing output. Never raises for a non-zero exit."""
    return subprocess.run(cmd, capture_output=True, text=True, check=False, **kwargs)


def first_line(cmd: list[str]) -> str | None:
    try:
        res = run(cmd)
    except OSError:
        return None
    out = (res.stdout or res.stderr).strip().splitlines()
    return out[0] if out and res.returncode == 0 else None


def venv_bin_dir() -> Path:
    return VENV_DIR / ("Scripts" if IS_WINDOWS else "bin")


def venv_python() -> Path:
    return venv_bin_dir() / ("python.exe" if IS_WINDOWS else "python")


def vs_bundled_tool(tool: str) -> str | None:
    """Windows: the CMake/Ninja that Visual Studio's 'C++ CMake tools' component ships.
    They are not on PATH outside a Developer shell, but VS Code's CMake Tools uses them."""
    vs = find_vs_installation() if IS_WINDOWS else None
    if not vs:
        return None
    base = Path(vs) / "Common7" / "IDE" / "CommonExtensions" / "Microsoft" / "CMake"
    exe = base / ("CMake/bin/cmake.exe" if tool == "cmake" else "Ninja/ninja.exe")
    return str(exe) if exe.exists() else None


def find_tool(tool: str) -> tuple[str | None, str | None]:
    """Return (path, first line of `--version`) for the first copy of `tool` that runs.
    Tries PATH, then .venv, then (Windows) Visual Studio's bundled copy. A copy that
    exists but won't run is skipped: e.g. Windows Smart App Control blocks pip's
    unsigned cmake.exe launcher in .venv while VS's signed cmake.exe is allowed."""
    candidates = [shutil.which(tool), shutil.which(tool, path=str(venv_bin_dir())), vs_bundled_tool(tool)]
    for exe in dict.fromkeys(c for c in candidates if c):
        version = first_line([exe, "--version"])
        if version:
            return exe, version
    return None, None


def linux_distro() -> tuple[str, set[str]]:
    """Return (ID, {ID, ID_LIKE...}) from /etc/os-release."""
    fields: dict[str, str] = {}
    try:
        for line in Path("/etc/os-release").read_text().splitlines():
            if "=" in line:
                k, v = line.split("=", 1)
                fields[k] = v.strip().strip('"')
    except OSError:
        pass
    distro_id = fields.get("ID", "unknown")
    family = {distro_id, *fields.get("ID_LIKE", "").split()}
    return distro_id, family


# --------------------------------------------------------------------------- system packages
#
# Prebuilt Qt from aqtinstall bundles Qt itself but links against the system's
# OpenGL, X11/xcb, Wayland and font libraries. The -dev packages are needed at
# build time (CMake's FindOpenGL needs GL headers); the rest at run time.

LINUX_PACKAGES = {
    "apt": {
        "install": "sudo apt-get install -y",
        "packages": [
            "build-essential", "cmake", "ninja-build", "gdb", "python3-venv",
            "libgl-dev", "libegl-dev", "libxkbcommon-dev", "libfontconfig1-dev",
            "libxkbcommon-x11-0", "libxcb-cursor0", "libxcb-icccm4", "libxcb-image0",
            "libxcb-keysyms1", "libxcb-randr0", "libxcb-render-util0", "libxcb-shape0",
            "libxcb-xinerama0", "libxcb-xkb1", "libwayland-cursor0", "libdbus-1-3",
            # Qt Multimedia (screen/window capture via its FFmpeg backend)
            "libxrandr2", "libxext6", "libpulse0",
            # Qt WebEngine (web pages on slides; Chromium's own system libraries)
            "libnss3", "libxcomposite1", "libxdamage1", "libxtst6", "libxkbfile1", "libxshmfence1",
        ],
    },
    "dnf": {
        "install": "sudo dnf install -y",
        "packages": [
            "gcc-c++", "make", "cmake", "ninja-build", "gdb",
            "mesa-libGL-devel", "mesa-libEGL-devel", "libxkbcommon-devel", "fontconfig-devel",
            "libxkbcommon-x11", "xcb-util-cursor", "xcb-util-wm", "xcb-util-image",
            "xcb-util-keysyms", "xcb-util-renderutil", "dbus-libs",
            "libXrandr", "libXext", "pulseaudio-libs",
            "nss", "libXcomposite", "libXdamage", "libXtst", "libxkbfile", "libxshmfence",
        ],
    },
    "pacman": {
        "install": "sudo pacman -S --needed",
        "packages": [
            "base-devel", "cmake", "ninja", "gdb", "libglvnd", "libxkbcommon",
            "libxkbcommon-x11", "fontconfig", "xcb-util-cursor", "xcb-util-wm",
            "xcb-util-image", "xcb-util-keysyms", "xcb-util-renderutil",
            "libxrandr", "libxext", "libpulse",
            "nss", "libxcomposite", "libxdamage", "libxtst", "libxkbfile", "libxshmfence",
        ],
    },
}


def linux_package_manager() -> str | None:
    _, family = linux_distro()
    if family & {"debian", "ubuntu"}:
        return "apt"
    if family & {"fedora", "rhel", "centos"}:
        return "dnf"
    if family & {"arch"}:
        return "pacman"
    return None


def linux_install_command() -> str | None:
    pm = linux_package_manager()
    if pm is None:
        return None
    spec = LINUX_PACKAGES[pm]
    return f"{spec['install']} {' '.join(spec['packages'])}"


# --------------------------------------------------------------------------- checks

@dataclass
class Report:
    problems: list[str] = field(default_factory=list)

    def fail(self, what: str) -> None:
        self.problems.append(what)


def check_python(report: Report) -> None:
    v = sys.version_info
    if v >= (3, 9):
        ok(f"Python {v.major}.{v.minor}.{v.micro} ({sys.executable})")
    else:
        missing(f"Python {v.major}.{v.minor} is too old; 3.9+ is required for this script")
        report.fail("python")


def check_cmake(report: Report, minimum: str) -> None:
    exe, version = find_tool("cmake")
    if version:
        found = parse_version(version.split()[-1])
        if found >= parse_version(minimum):
            ok(f"CMake {'.'.join(map(str, found))} ({exe})")
            return
        missing(f"CMake {'.'.join(map(str, found))} is older than the required {minimum}")
    else:
        missing(f"CMake >= {minimum} not found")
    report.fail("cmake")
    explain_build_tool("cmake")


def check_ninja(report: Report) -> None:
    exe, version = find_tool("ninja")
    if version:
        ok(f"Ninja {version} ({exe})")
        return
    missing("Ninja not found (CMake uses it as the build backend on every platform)")
    report.fail("ninja")
    explain_build_tool("ninja")


def explain_build_tool(tool: str) -> None:
    info("Fix with ONE of:")
    hint("python3 scripts/setup_deps.py --install --with-build-tools   # into .venv, no sudo")
    if IS_LINUX:
        pm = linux_package_manager()
        pkg = {"cmake": "cmake", "ninja": "ninja-build" if pm in ("apt", "dnf") else "ninja"}[tool]
        if pm:
            hint(f"{LINUX_PACKAGES[pm]['install']} {pkg}")
    elif IS_MAC:
        hint(f"brew install {tool}")
    elif IS_WINDOWS:
        info("Visual Studio's 'C++ CMake tools for Windows' component ships both CMake and Ninja;")
        info("they are on PATH inside a 'Developer PowerShell for VS'. Or:")
        hint(f"winget install {'Kitware.CMake' if tool == 'cmake' else 'Ninja-build.Ninja'}")


def find_vs_installation() -> str | None:
    """Locate a Visual Studio install that has the MSVC x64 tools, via vswhere."""
    pf86 = os.environ.get("ProgramFiles(x86)", r"C:\Program Files (x86)")
    vswhere = Path(pf86) / "Microsoft Visual Studio" / "Installer" / "vswhere.exe"
    if not vswhere.exists():
        return None
    res = run([str(vswhere), "-latest", "-products", "*",
               "-requires", "Microsoft.VisualStudio.Component.VC.Tools.x86.x64",
               "-property", "installationPath"])
    path = res.stdout.strip()
    return path or None


def check_compiler(report: Report) -> None:
    if IS_WINDOWS:
        vs = find_vs_installation()
        if vs:
            ok(f"MSVC (Visual Studio at {vs})")
            if not shutil.which("cl"):
                info("cl.exe is not on PATH in this shell. That is normal: VS Code's CMake Tools sets")
                info("it up automatically; from a terminal use 'Developer PowerShell for VS'.")
            return
        missing("Visual Studio / Build Tools with the MSVC C++ toolset not found")
        report.fail("compiler")
        info("Install the free Build Tools (includes MSVC, CMake, Ninja and the debugger):")
        hint('winget install Microsoft.VisualStudio.2022.BuildTools --override '
             '"--wait --passive --add Microsoft.VisualStudio.Workload.VCTools --includeRecommended"')
        info("or install Visual Studio Community with the 'Desktop development with C++' workload.")
        return

    if IS_MAC:
        if first_line(["xcode-select", "-p"]) and first_line(["clang++", "--version"]):
            ok(f"{first_line(['clang++', '--version'])}")
            return
        missing("Xcode Command Line Tools (clang, lldb) not found")
        report.fail("compiler")
        hint("xcode-select --install")
        return

    for cxx in ("g++", "clang++"):
        version = first_line([cxx, "--version"]) if shutil.which(cxx) else None
        if version:
            ok(version)
            return
    missing("No C++ compiler found (need GCC >= 11 or Clang >= 14 for C++20 + Qt 6)")
    report.fail("compiler")
    cmd = linux_install_command()
    if cmd:
        hint(cmd)


def check_debugger(report: Report) -> None:
    if IS_WINDOWS:
        ok("Debugger: the MSVC debugger ships with Visual Studio / the VS Code C/C++ extension")
        return
    tool = "lldb" if IS_MAC else "gdb"
    version = first_line([tool, "--version"]) if shutil.which(tool) else None
    if version:
        ok(f"Debugger: {version}")
        return
    missing(f"{tool} not found (needed for `make run-debug`)")
    report.fail("debugger")
    if IS_MAC:
        hint("xcode-select --install")
    elif linux_package_manager():
        hint(f"{LINUX_PACKAGES[linux_package_manager()]['install']} gdb")


def check_linux_system_libs(report: Report) -> None:
    """Spot-check the libraries prebuilt Qt needs. We look for files, not packages,
    so this works regardless of distro."""
    lib_dirs = [Path(p) for p in ("/usr/lib/x86_64-linux-gnu", "/usr/lib/aarch64-linux-gnu",
                                  "/usr/lib64", "/usr/lib")]
    include = Path("/usr/include")

    def has_lib(stem: str) -> bool:
        return any(any(d.glob(f"{stem}.so*")) for d in lib_dirs if d.is_dir())

    needed = {
        "OpenGL headers (GL/gl.h)": (include / "GL" / "gl.h").exists(),
        "EGL headers (EGL/egl.h)": (include / "EGL" / "egl.h").exists(),
        "libxkbcommon headers": (include / "xkbcommon" / "xkbcommon.h").exists(),
        "libxcb-cursor (Qt >= 6.5 xcb platform plugin)": has_lib("libxcb-cursor"),
        "libxkbcommon-x11": has_lib("libxkbcommon-x11"),
        "fontconfig": has_lib("libfontconfig"),
    }
    absent = [name for name, present in needed.items() if not present]
    if not absent:
        ok("System libraries for Qt (OpenGL, EGL, xkbcommon, xcb-cursor, fontconfig)")
        return
    for name in absent:
        missing(name)
    report.fail("system-libs")
    cmd = linux_install_command()
    if cmd:
        info("Install the full set of build + runtime packages with:")
        hint(cmd)
    else:
        info("Unrecognised distro: install your distro's equivalents of the Debian packages in")
        info("LINUX_PACKAGES['apt'] in this script.")


# --------------------------------------------------------------------------- Qt discovery

@dataclass
class QtInstall:
    prefix: Path
    version: tuple[int, ...]
    source: str

    @property
    def version_str(self) -> str:
        return ".".join(map(str, self.version))


def qt_version_at(prefix: Path) -> tuple[int, ...] | None:
    cmake_dir = prefix / "lib" / "cmake" / "Qt6"
    # Newer Qt keeps the number in Qt6ConfigVersionImpl.cmake; older in Qt6ConfigVersion.cmake.
    for name in ("Qt6ConfigVersionImpl.cmake", "Qt6ConfigVersion.cmake"):
        try:
            m = re.search(r'set\(PACKAGE_VERSION "([^"]+)"\)', (cmake_dir / name).read_text())
        except OSError:
            continue
        if m:
            return parse_version(m.group(1))
    return None


def qt_missing_components(prefix: Path, components: list[str]) -> list[str]:
    cmake_dir = prefix / "lib" / "cmake"
    return [c for c in components if not (cmake_dir / f"Qt6{c}" / f"Qt6{c}Config.cmake").exists()]


def default_qt_root() -> Path:
    return Path.home() / "Qt"


def candidate_qt_prefixes(qt_root: Path, version: str) -> list[tuple[Path, str]]:
    """Places we might find a usable Qt, most specific first."""
    out: list[tuple[Path, str]] = []

    # 1. What a previous run of this script recorded.
    if LOCAL_CMAKE.exists():
        m = re.search(r'set\(PRESENT_QT_PREFIX "([^"]+)"', LOCAL_CMAKE.read_text())
        if m:
            out.append((Path(m.group(1)), "local.cmake"))

    # 2. The aqtinstall layout: <root>/<version>/<arch dir>/lib/cmake/Qt6
    roots = [qt_root]
    if IS_WINDOWS:
        roots.append(Path(r"C:\Qt"))  # the official Qt Online Installer's default
    for root in roots:
        version_dir = root / version
        if version_dir.is_dir():
            for child in sorted(version_dir.iterdir()):
                out.append((child, f"{root}"))

    # 3. Environment variables developers commonly set.
    for var in ("Qt6_DIR", "QTDIR", "QT_ROOT_DIR"):
        val = os.environ.get(var)
        if val:
            p = Path(val)
            # Qt6_DIR points at <prefix>/lib/cmake/Qt6
            if p.name == "Qt6" and p.parent.name == "cmake":
                p = p.parent.parent.parent
            out.append((p, f"${var}"))

    # 4. A Qt on PATH (distro packages, Homebrew, ...).
    for tool in ("qtpaths6", "qtpaths", "qmake6", "qmake"):
        exe = shutil.which(tool)
        if not exe:
            continue
        query = [exe, "--query", "QT_INSTALL_PREFIX"] if "qtpaths" in tool else [exe, "-query", "QT_INSTALL_PREFIX"]
        prefix = first_line(query)
        if prefix:
            out.append((Path(prefix), f"{tool} on PATH"))
    return out


def find_qt(qt_root: Path, version: str, minimum: str, components: list[str]) -> tuple[QtInstall | None, list[str]]:
    """Return the best usable Qt plus notes about rejected candidates."""
    notes: list[str] = []
    seen: set[Path] = set()
    for prefix, source in candidate_qt_prefixes(qt_root, version):
        prefix = prefix.resolve() if prefix.exists() else prefix
        if prefix in seen:
            continue
        seen.add(prefix)
        found = qt_version_at(prefix)
        if found is None:
            continue
        if found < parse_version(minimum):
            notes.append(f"Qt {'.'.join(map(str, found))} at {prefix} ({source}) is older than {minimum}")
            continue
        absent = qt_missing_components(prefix, components)
        if absent:
            notes.append(f"Qt at {prefix} ({source}) lacks modules: {', '.join(absent)}")
            continue
        return QtInstall(prefix, found, source), notes
    return None, notes


def write_local_cmake(qt: QtInstall) -> bool:
    """Record the Qt location for CMake. Returns True if the file changed."""
    content = (
        "# Generated by scripts/setup_deps.py. Developer-local; do not commit.\n"
        "# Delete this file or re-run the script to point the build at a different Qt.\n"
        f'set(PRESENT_QT_PREFIX "{qt.prefix.as_posix()}")\n'
        'list(PREPEND CMAKE_PREFIX_PATH "${PRESENT_QT_PREFIX}")\n'
    )
    if LOCAL_CMAKE.exists() and LOCAL_CMAKE.read_text() == content:
        return False
    LOCAL_CMAKE.write_text(content)
    return True


# --------------------------------------------------------------------------- installing

def ensure_venv() -> Path:
    """Create .venv if needed and return its python. Handles Debian/Ubuntu systems
    where the `ensurepip` module is split out into the python3-venv package."""
    py = venv_python()
    if py.exists():
        return py
    print(f"  Creating virtualenv in {VENV_DIR}")
    if importlib.util.find_spec("ensurepip") is not None:
        subprocess.run([sys.executable, "-m", "venv", str(VENV_DIR)], check=True)
        return py

    # No ensurepip: create a venv without pip, then drive the system pip into it
    # (pip >= 22.3 supports --python).
    pip_version = first_line([sys.executable, "-m", "pip", "--version"])
    if pip_version and parse_version(pip_version.split()[1]) >= (22, 3):
        warn("This Python lacks `ensurepip`; creating .venv without pip and using the system pip.")
        subprocess.run([sys.executable, "-m", "venv", "--without-pip", str(VENV_DIR)], check=True)
        return py
    missing("Cannot create a virtualenv: this Python has neither `ensurepip` nor a recent pip.")
    if IS_LINUX and linux_package_manager() == "apt":
        hint("sudo apt-get install -y python3-venv")
    sys.exit(1)


_PIP_INSTALLED: set[str] = set()


def pip_install(py: Path, packages: list[str]) -> None:
    packages = [p for p in packages if p not in _PIP_INSTALLED]
    if not packages:
        return
    _PIP_INSTALLED.update(packages)
    if run([str(py), "-m", "pip", "--version"]).returncode == 0:
        cmd = [str(py), "-m", "pip", "install", "--upgrade", *packages]
    else:  # venv created --without-pip
        cmd = [sys.executable, "-m", "pip", "--python", str(py), "install", "--upgrade", *packages]
    print(f"  pip install {' '.join(packages)}")
    subprocess.run(cmd, check=True)


def aqt(py: Path, *args: str) -> str:
    res = run([str(py), "-m", "aqt", *args])
    if res.returncode != 0:
        sys.stderr.write(res.stdout + res.stderr)
        raise SystemExit(f"aqt {' '.join(args)} failed")
    return res.stdout


def aqt_host() -> str:
    if IS_WINDOWS:
        return "windows_arm64" if IS_ARM64 else "windows"
    if IS_MAC:
        return "mac"
    return "linux_arm64" if IS_ARM64 else "linux"


# Preferred aqt arch names per host, best first. Names changed across Qt
# releases (e.g. gcc_64 -> linux_gcc_64 in 6.7), so we match against what aqt lists.
AQT_ARCH_PREFERENCE = {
    "linux": ["linux_gcc_64", "gcc_64"],
    "linux_arm64": ["linux_gcc_arm64"],
    "mac": ["clang_64"],
    "windows": ["win64_msvc2022_64", "win64_msvc2019_64"],
    "windows_arm64": ["win64_msvc2022_arm64"],
}


def resolve_qt_version(py: Path, requested: str) -> str:
    if requested != "latest":
        return requested
    latest = aqt(py, "list-qt", aqt_host(), "desktop", "--latest-version").strip()
    print(f"  Latest Qt release: {latest}")
    return latest


def install_qt(py: Path, version: str, qt_root: Path, modules: list[str]) -> None:
    host = aqt_host()
    try:
        available = aqt(py, "list-qt", host, "desktop", "--arch", version).split()
    except SystemExit:
        if IS_WINDOWS and parse_version(version) >= (6, 11):
            # From 6.11 Qt splits its Windows repository per compiler
            # (qt6_6121/qt6_6121_msvc2022_64/); aqtinstall <= 3.3.0 predates that.
            missing(f"aqtinstall cannot yet download Qt {version} for Windows (Qt changed its repository layout)")
            info("Fixed in aqtinstall's development branch; until a release ships, either:")
            info("  * use the official Qt Online Installer (https://www.qt.io/download-qt-installer),")
            info("    select Qt > " + version + " > 'MSVC 2022 64-bit' plus Additional Libraries >")
            info("    'Qt WebSockets' and 'Qt Multimedia', install to C:\\Qt, then re-run this script; or")
            info("  * upgrade aqtinstall in .venv to its development branch and re-run with --install.")
        raise
    arch = next((a for a in AQT_ARCH_PREFERENCE[host] if a in available), None)
    if arch is None:
        raise SystemExit(f"No supported Qt {version} build for host '{host}'. aqt offers: {available}")
    # Modules released on their own schedule (e.g. Qt WebEngine as an "extension")
    # are listed with their version: "qtwebengine@6.140.0". Take whichever is offered.
    offered = {}
    for name in aqt(py, "list-qt", host, "desktop", "--modules", version, arch).split():
        offered.setdefault(name.split("@", 1)[0], name)
    skipped = [m for m in modules if m not in offered]
    modules = [offered[m] for m in modules if m in offered]
    if skipped:
        warn(f"Qt {version} does not offer {', '.join(skipped)}; skipping.")
    print(f"  Installing Qt {version} ({arch}) + {', '.join(modules) or 'no add-ons'} into {qt_root}")
    print("  This downloads several hundred MB; it is a one-time cost.")
    cmd = [str(py), "-m", "aqt", "install-qt", host, "desktop", version, arch,
           "--outputdir", str(qt_root)]
    if modules:
        cmd += ["--modules", *modules]
    subprocess.run(cmd, check=True)


# --------------------------------------------------------------------------- main

def main() -> int:
    # Keep our output ordered correctly relative to pip/aqt subprocess output.
    sys.stdout.reconfigure(line_buffering=True)
    manifest = load_manifest()
    qt_cfg = manifest["qt"]

    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--install", action="store_true",
                        help="download/install what is missing (Qt via aqtinstall; never uses sudo)")
    parser.add_argument("--with-build-tools", action="store_true",
                        help="with --install: also pip-install CMake and Ninja into .venv")
    parser.add_argument("--qt-version", default=qt_cfg["version"],
                        help=f"Qt version to install (default: pinned {qt_cfg['version']}; 'latest' to query)")
    parser.add_argument("--pin", action="store_true",
                        help="write the resolved --qt-version into dependencies.json")
    parser.add_argument("--qt-root", type=Path, default=Path(os.environ.get("PRESENT_QT_ROOT", default_qt_root())),
                        help="where aqtinstall puts Qt (default: ~/Qt or $PRESENT_QT_ROOT)")
    parser.add_argument("--list-system-packages", action="store_true",
                        help="print this Linux distro's required package names and exit (for CI)")
    args = parser.parse_args()

    if args.list_system_packages:
        pm = linux_package_manager() if IS_LINUX else None
        if pm:
            print(" ".join(LINUX_PACKAGES[pm]["packages"]))
        return 0

    report = Report()
    qt_version = args.qt_version
    py: Path | None = None

    heading("Build tools")
    check_python(report)
    if args.install and args.with_build_tools:
        py = ensure_venv()
        pip_install(py, manifest["build_tools"]["pip_packages"])
    check_cmake(report, manifest["build_tools"]["cmake_minimum"])
    check_ninja(report)
    check_compiler(report)
    check_debugger(report)

    if IS_LINUX:
        heading("System libraries")
        check_linux_system_libs(report)

    heading(f"Qt (pinned {qt_cfg['version']}, minimum {qt_cfg['minimum']})")
    if args.install and qt_version == "latest":
        py = py or ensure_venv()
        pip_install(py, ["aqtinstall"])
        qt_version = resolve_qt_version(py, "latest")

    qt, notes = find_qt(args.qt_root, qt_version, qt_cfg["minimum"], qt_cfg["components"])
    if qt is None and args.install:
        py = py or ensure_venv()
        pip_install(py, ["aqtinstall"])
        install_qt(py, qt_version, args.qt_root, qt_cfg["aqt_modules"])
        qt, notes = find_qt(args.qt_root, qt_version, qt_cfg["minimum"], qt_cfg["components"])

    for note in notes:
        warn(note)
    if qt:
        ok(f"Qt {qt.version_str} at {qt.prefix} (found via {qt.source})")
        if write_local_cmake(qt):
            info(f"Wrote {LOCAL_CMAKE.name}: CMake will now use this Qt.")
        if args.pin and qt_version != qt_cfg["version"]:
            manifest["qt"]["version"] = qt_version
            MANIFEST_PATH.write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
            info(f"Pinned Qt {qt_version} in {MANIFEST_PATH.name}. Commit that change.")
    else:
        missing(f"No usable Qt >= {qt_cfg['minimum']} with modules: {', '.join(qt_cfg['components'])}")
        report.fail("qt")
        info("Download the official Qt binaries (no Qt account needed) with:")
        hint("python3 scripts/setup_deps.py --install")
        info("Or point at an existing install: --qt-root DIR, or set Qt6_DIR / QTDIR.")

    heading("Summary")
    if report.problems:
        print(f"  Missing: {', '.join(report.problems)}. Fix the items marked [miss] above, then re-run.")
        return 1
    print("  Everything needed is present. Next:")
    if IS_WINDOWS:
        print("    Open this folder in VS Code, pick the 'windows-debug' preset, press F5.")
    else:
        print("    make build && make test && make run-debug")
    cmake_exe, _ = find_tool("cmake")
    if cmake_exe and Path(cmake_exe).parent == venv_bin_dir():
        print(f"  Note: CMake/Ninja live in {venv_bin_dir()}. The Makefile adds it to PATH;")
        print('  for VS Code set "cmake.cmakePath" in your user settings, or add it to PATH.')
    return 0


if __name__ == "__main__":
    sys.exit(main())
