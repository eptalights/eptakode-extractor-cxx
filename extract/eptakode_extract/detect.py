"""Guess the build system of a C/C++ project and propose a starting recipe."""

from __future__ import annotations

import copy
import os
from typing import Any, Dict, List

from . import recipe as recipe_mod


def _exists(root: str, *names: str) -> List[str]:
    return [n for n in names if os.path.exists(os.path.join(root, n))]


def detect(src: str) -> Dict[str, Any]:
    found = _exists(src, "CMakeLists.txt", "meson.build", "configure", "configure.ac", "configure.in",
                    "Makefile", "makefile", "GNUmakefile", "autogen.sh", "bootstrap", "Kbuild", "Kconfig",
                    "SConstruct", "BUILD", "BUILD.bazel", "WORKSPACE", "build.ninja", "Cargo.toml", "setup.py")
    notes: List[str] = []
    r = copy.deepcopy(recipe_mod.DEFAULTS)
    b = r["build"]
    kind = "unknown"
    if "CMakeLists.txt" in found:
        kind = "cmake"
        b["configure"] = "cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug -DCMAKE_EXPORT_COMPILE_COMMANDS=ON"
        b["build"] = "cmake --build build -j$(nproc)"
        b["clean"] = "rm -rf build"
        b["compile_db"] = "file:build/compile_commands.json"
        r["deps"]["apt"] = ["cmake", "ninja-build"]
    elif "meson.build" in found:
        kind = "meson"
        b["configure"] = "meson setup build"
        b["build"] = "ninja -C build"
        b["clean"] = "rm -rf build"
        b["compile_db"] = "file:build/compile_commands.json"
        r["deps"]["apt"] = ["meson", "ninja-build"]
    elif "configure" in found or "configure.ac" in found or "configure.in" in found:
        kind = "autotools"
        pre = "" if "configure" in found else ("./autogen.sh && " if "autogen.sh" in found else "autoreconf -fi && ")
        b["configure"] = pre + "./configure"
        b["build"] = "make -j$(nproc)"
        b["clean"] = "make clean"
        r["deps"]["apt"] = ["autoconf", "automake", "libtool", "pkg-config"]
        if not pre:
            notes.append("configure script present; run it with CFLAGS='-O0 -g' if the project honours it")
    elif _exists(src, "Makefile", "makefile", "GNUmakefile"):
        kind = "make"
        b["build"] = "make -j$(nproc)"
        b["clean"] = "make clean"
        if "Kconfig" in found or "Kbuild" in found:
            kind = "kbuild"
            b["configure"] = "make defconfig"
            notes.append("Linux-kernel style tree: use build.inject = 'shim' and set CC via the shim, e.g. make CC=gcc")
            b["inject"] = "shim"
            b["compile_db"] = "none"
    elif {"BUILD", "BUILD.bazel", "WORKSPACE"} & set(found):
        kind = "bazel"
        notes.append("bazel sandboxes hide PATH shims; use --action_env=PATH and --spawn_strategy=local, or add a Makefile wrapper")
        b["inject"] = "shim"
        b["compile_db"] = "none"
    elif "build.ninja" in found:
        kind = "ninja"
        b["build"] = "ninja"
        b["clean"] = "ninja -t clean"
    else:
        notes.append("no known build file at the project root; set build.subdir or write the build command by hand")

    # source stats: is it C or C++, how big
    c = cxx = 0
    for dp, dn, fn in os.walk(src):
        dn[:] = [d for d in dn if d not in (".git", "node_modules", "build", "third_party", "vendor")]
        for f in fn:
            ext = os.path.splitext(f)[1]
            if ext == ".c":
                c += 1
            elif ext in (".cc", ".cpp", ".cxx"):
                cxx += 1
        if c + cxx > 200000:
            break
    if c + cxx == 0:
        notes.append("no .c/.cc/.cpp files found under the project root")
    if c + cxx > 3000:
        notes.append("large project: consider extract.include to limit the extraction to the directories you care about")
    r["project"]["name"] = os.path.basename(os.path.abspath(src).rstrip("/")) or "project"
    return {"build_system": kind, "markers": found, "c_files": c, "cxx_files": cxx, "notes": notes, "recipe": r}
