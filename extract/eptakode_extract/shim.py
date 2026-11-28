"""PATH compiler shim. Installed as gcc/g++/cc/c++/<triplet>-gcc-N ... symlinks to this module
(see `eptakode-extract shim-install`). Behaviour: run the real compiler exactly as asked and
return its exit code; then, for real compiles of a C/C++ file, run the plugin pass. The plugin
pass can never change the build's outcome (fail-open) and is logged to units.jsonl."""

from __future__ import annotations

import os
import subprocess
import sys
import time
from typing import List

from .replay import plugin_argv, unit_id
from .util import append_jsonl, is_cxx, is_source

PROBE = ("conftest", "confdefs", "/dev/null", "CMakeTmp", "CheckTypeSize", "TryCompile", "try_compile")


def find_real(name: str, shim_dir: str) -> str:
    for d in os.environ.get("EPTAKODE_REAL_PATH", os.environ.get("PATH", "")).split(os.pathsep):
        if not d or os.path.realpath(d) == os.path.realpath(shim_dir):
            continue
        p = os.path.join(d, name)
        if os.path.isfile(p) and os.access(p, os.X_OK):
            return p
    raise FileNotFoundError(name)


def main(argv: List[str] = None) -> int:
    argv = list(sys.argv if argv is None else argv)
    shim_dir = os.environ.get("EPTAKODE_SHIM_DIR", os.path.dirname(os.path.abspath(argv[0])))
    name = os.path.basename(argv[0])
    try:
        real = find_real(name, shim_dir)
    except FileNotFoundError:
        print(f"eptakode shim: real {name} not found", file=sys.stderr)
        return 127
    args = argv[1:]
    rc = subprocess.call([real] + args)
    try:
        if rc == 0 and not os.environ.get("EPTAKODE_SHIM_OFF"):
            _plugin_pass(real, args)
    except Exception as e:  # never break the build
        print(f"eptakode shim: ignored internal error: {e}", file=sys.stderr)
    return rc


def _plugin_pass(real: str, args: List[str]) -> None:
    if "-c" not in args or "-E" in args or "-M" in args or "-MM" in args:
        return
    files = [a for a in args if not a.startswith("-") and is_source(a)]
    if not files or any(p in f for f in files for p in PROBE):
        return
    cwd = os.getcwd()
    f = os.path.normpath(os.path.join(cwd, files[-1]))
    root = os.environ["EPTAKODE_SOURCE"]
    rel = os.path.relpath(f, root)
    if rel.startswith(".."):
        return
    meta = os.environ["EPTAKODE_META"]
    uid = unit_id(rel)
    receipt = os.path.join(meta, "receipts", uid + ".json")
    os.makedirs(os.path.dirname(receipt), exist_ok=True)
    plugin_args = {"source_path": root, "output_path": os.environ["EPTAKODE_OUTPUT"],
                   "data_format": os.environ.get("EPTAKODE_FORMAT", "msgpack")}
    skip = os.environ.get("EPTAKODE_SKIP_FUNCTIONS")
    if skip:
        plugin_args["skip_functions"] = skip
    cmd = plugin_argv([real] + args, f, os.environ["EPTAKODE_PLUGIN"], plugin_args, receipt, rel, real)
    t0 = time.time()
    status, rc, err = "ok", 0, b""
    try:
        p = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.PIPE,
                           timeout=int(os.environ.get("EPTAKODE_TIMEOUT", "300")))
        rc, err = p.returncode, p.stderr
        status = "ok" if rc == 0 else "plugin_failed"
    except subprocess.TimeoutExpired:
        status, rc = "timeout", 124
    rec = {"unit": rel, "id": uid, "status": status, "rc": rc, "seconds": round(time.time() - t0, 2),
           "receipt": os.path.exists(receipt), "mode": "shim"}
    if status != "ok":
        rec["stderr_tail"] = err.decode("utf-8", "replace")[-2000:]
    append_jsonl(os.path.join(meta, "shim.jsonl"), rec)
    append_jsonl(os.path.join(meta, "units.jsonl"), rec)


def install(shim_dir: str, names: List[str] = None) -> List[str]:
    """Create an executable launcher per compiler name in shim_dir."""
    names = names or ["gcc", "g++", "cc", "c++"] + [f"{p}-{v}" for p in ("gcc", "g++") for v in range(9, 15)]
    os.makedirs(shim_dir, exist_ok=True)
    made = []
    for n in names:
        p = os.path.join(shim_dir, n)
        with open(p, "w") as f:
            f.write(f"#!/bin/sh\nexec \"${{EPTAKODE_PYTHON:-python3}}\" -m eptakode_extract.shim_main \"$0\" \"$@\"\n")
        os.chmod(p, 0o755)
        made.append(p)
    return made
