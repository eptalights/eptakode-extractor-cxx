"""Small helpers shared by the commands."""

from __future__ import annotations

import hashlib
import json
import os
import re
import shlex
import subprocess
import sys
from typing import Any, Dict, List, Optional

PLUGIN_PREFIX = "-fplugin-arg-eptakode_extractor_cxx-"
C_EXTS = {".c"}
CXX_EXTS = {".cc", ".cpp", ".cxx", ".c++", ".C", ".cp", ".CPP"}
SOURCE_EXTS = C_EXTS | CXX_EXTS


def sha(*parts: str, n: int = 12) -> str:
    return hashlib.sha1("\0".join(parts).encode("utf-8", "replace")).hexdigest()[:n]


def is_source(path: str) -> bool:
    return os.path.splitext(path)[1] in SOURCE_EXTS


def is_cxx(path: str) -> bool:
    return os.path.splitext(path)[1] in CXX_EXTS


def tail(path: str, lines: int = 40) -> List[str]:
    try:
        with open(path, "r", errors="replace") as f:
            return [l.rstrip("\n") for l in f.readlines()[-lines:]]
    except OSError:
        return []


def log(msg: str) -> None:
    """Progress goes to stderr; stdout is kept for the final JSON verdict."""
    print(msg, file=sys.stderr, flush=True)


def write_json(path: str, obj: Any) -> None:
    os.makedirs(os.path.dirname(path) or ".", exist_ok=True)
    tmp = path + ".tmp"
    with open(tmp, "w") as f:
        json.dump(obj, f, indent=2, sort_keys=False)
        f.write("\n")
    os.replace(tmp, path)


def read_jsonl(path: str) -> List[Dict[str, Any]]:
    out: List[Dict[str, Any]] = []
    try:
        with open(path, "r") as f:
            for line in f:
                line = line.strip()
                if line:
                    try:
                        out.append(json.loads(line))
                    except ValueError:
                        pass  # a torn last line from a killed build
    except OSError:
        pass
    return out


def append_jsonl(path: str, obj: Dict[str, Any]) -> None:
    """One write() per record on an O_APPEND file: safe from parallel compiles."""
    os.makedirs(os.path.dirname(path) or ".", exist_ok=True)
    data = (json.dumps(obj) + "\n").encode()
    fd = os.open(path, os.O_WRONLY | os.O_APPEND | os.O_CREAT, 0o644)
    try:
        os.write(fd, data)
    finally:
        os.close(fd)


def split_cmd(entry: Dict[str, Any]) -> List[str]:
    """argv of a compile_commands.json entry."""
    if entry.get("arguments"):
        return list(entry["arguments"])
    return shlex.split(entry.get("command", ""))


def run_logged(cmd: str, cwd: str, env: Dict[str, str], log_path: str, timeout: Optional[int]) -> int:
    """Run a shell command, streaming everything to a log file. Returns the exit code
    (124 on timeout)."""
    os.makedirs(os.path.dirname(log_path) or ".", exist_ok=True)
    with open(log_path, "a") as lf:
        lf.write(f"\n$ {cmd}   (in {cwd})\n")
        lf.flush()
        try:
            p = subprocess.run(["bash", "-c", cmd], cwd=cwd, env=env, stdout=lf, stderr=subprocess.STDOUT,
                               timeout=timeout)
            return p.returncode
        except subprocess.TimeoutExpired:
            lf.write(f"\n[eptakode-extract] timed out after {timeout}s\n")
            return 124


# Missing header / tool -> the Debian package that usually fixes it. Hints only.
HEADER_PACKAGES = {
    "openssl/": "libssl-dev", "zlib.h": "zlib1g-dev", "curl/curl.h": "libcurl4-openssl-dev",
    "pcre.h": "libpcre3-dev", "pcre2.h": "libpcre2-dev", "libxml/": "libxml2-dev", "ncurses.h": "libncurses-dev",
    "curses.h": "libncurses-dev", "readline/": "libreadline-dev", "sqlite3.h": "libsqlite3-dev",
    "glib.h": "libglib2.0-dev", "gtk/": "libgtk-3-dev", "png.h": "libpng-dev", "jpeglib.h": "libjpeg-dev",
    "bzlib.h": "libbz2-dev", "lzma.h": "liblzma-dev", "expat.h": "libexpat1-dev", "yaml.h": "libyaml-dev",
    "uuid/uuid.h": "uuid-dev", "libelf.h": "libelf-dev", "event2/": "libevent-dev", "pthread.h": "libc6-dev",
    "linux/": "linux-libc-dev", "X11/": "libx11-dev", "ffi.h": "libffi-dev", "gmp.h": "libgmp-dev",
    "unistd.h": "libc6-dev", "gnutls/": "libgnutls28-dev", "systemd/": "libsystemd-dev", "libusb.h": "libusb-1.0-0-dev",
    "pci/": "libpci-dev", "fuse.h": "libfuse-dev", "zstd.h": "libzstd-dev", "lz4.h": "liblz4-dev",
}
TOOL_PACKAGES = {
    "bison": "bison", "flex": "flex", "cmake": "cmake", "autoconf": "autoconf", "automake": "automake",
    "libtool": "libtool", "pkg-config": "pkg-config", "gperf": "gperf", "python3": "python3", "perl": "perl",
    "meson": "meson", "ninja": "ninja-build", "nasm": "nasm", "yasm": "yasm", "m4": "m4", "gettext": "gettext",
    "msgfmt": "gettext", "texinfo": "texinfo", "makeinfo": "texinfo", "help2man": "help2man", "xsltproc": "xsltproc",
    "rsync": "rsync", "git": "git", "curl": "curl", "wget": "wget", "unzip": "unzip", "bc": "bc",
}


def hints_from_log(lines: List[str]) -> List[str]:
    """Turn build-log lines into concrete suggestions for the recipe."""
    text = "\n".join(lines)
    hints: List[str] = []
    for m in re.finditer(r"fatal error: ([\w./+-]+): No such file or directory", text):
        h = m.group(1)
        pkg = next((p for k, p in HEADER_PACKAGES.items() if h.startswith(k) or h == k), None)
        hints.append(f"missing header {h}: add apt package {pkg} to deps.apt" if pkg
                     else f"missing header {h}: find the dev package that provides it (apt-file search {h}) and add it to deps.apt")
    for m in re.finditer(r"(?:bash: |: )([\w.+-]+): (?:command )?not found", text):
        t = m.group(1)
        if t in TOOL_PACKAGES:
            hints.append(f"missing tool {t}: add apt package {TOOL_PACKAGES[t]} to deps.apt")
    if "cannot find -l" in text:
        for m in re.finditer(r"cannot find -l([\w.+-]+)", text):
            hints.append(f"missing library -l{m.group(1)}: add the matching lib{m.group(1)}-dev package to deps.apt")
    if re.search(r"unrecognized command[- ]line option|clang", text) and "clang" in text:
        hints.append("the project seems to need clang; the extractor only works with GCC")
    if "Permission denied" in text and "/src" in text:
        hints.append("the build wrote into the source tree; keep build.work_copy = true")
    seen, out = set(), []
    for h in hints:
        if h not in seen:
            seen.add(h)
            out.append(h)
    return out[:8]
