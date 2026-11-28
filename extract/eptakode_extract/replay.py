"""Turn a recorded compile command into a plugin-only pass, and run all of them."""

from __future__ import annotations

import fnmatch
import os
import re
import shutil
import subprocess
import time
from concurrent.futures import ThreadPoolExecutor
from typing import Any, Dict, List, Optional

from .util import PLUGIN_PREFIX, append_jsonl, is_cxx, is_source, sha, split_cmd

DROP_FLAGS = {"-c", "-MD", "-MMD", "-MP", "-MG", "-save-temps", "-pipe", "-flto", "-fno-lto", "-ffat-lto-objects",
              "-fuse-linker-plugin", "-S", "-E", "-M", "-MM", "-fanalyzer"}
DROP_WITH_ARG = {"-o", "-MF", "-MT", "-MQ", "-Xclang", "-fplugin"}
DROP_PREFIXES = ("-Werror", "-flto=", "-fplugin=", "-fplugin-arg-", "-fdiagnostics-color", "-fsanitize")


def unit_id(rel_path: str) -> str:
    return sha(rel_path)


def source_file_of(argv: List[str], entry_file: Optional[str], directory: str) -> Optional[str]:
    cands = [a for a in argv[1:] if not a.startswith("-") and is_source(a)]
    f = cands[-1] if cands else entry_file
    if not f:
        return None
    return f if os.path.isabs(f) else os.path.normpath(os.path.join(directory, f))


def plugin_argv(argv: List[str], src_file: str, plugin: str, plugin_args: Dict[str, str], receipt: str,
                unit: str, compiler: Optional[str] = None) -> List[str]:
    """Build the plugin-only command from a real compile command."""
    out: List[str] = [compiler or argv[0]]
    skip = False
    for a in argv[1:]:
        if skip:
            skip = False
            continue
        if a in DROP_WITH_ARG:
            skip = True
            continue
        if a in DROP_FLAGS or a.startswith(DROP_PREFIXES):
            continue
        out.append(a)
    out += ["-S", "-o", "/dev/null", f"-fplugin={plugin}"]
    pa = dict(plugin_args)
    pa["receipt_file"] = receipt
    pa["unit"] = unit
    for k, v in pa.items():
        out.append(f"{PLUGIN_PREFIX}{k}={v}")
    return out


def _glob_match(path: str, pats: List[str]) -> bool:
    return any(fnmatch.fnmatch(path, p) or fnmatch.fnmatch("/" + path, p) for p in pats)


def select_units(db: List[Dict[str, Any]], project_root: str, include: List[str], exclude: List[str]) -> List[Dict[str, Any]]:
    units: Dict[str, Dict[str, Any]] = {}
    for e in db:
        argv = split_cmd(e)
        if not argv:
            continue
        directory = e.get("directory", project_root)
        f = source_file_of(argv, e.get("file"), directory)
        if not f or not is_source(f):
            continue
        try:
            rel = os.path.relpath(f, project_root)
        except ValueError:
            continue
        if rel.startswith(".."):
            continue
        if include and not _glob_match(rel, include):
            continue
        if exclude and _glob_match(rel, exclude):
            continue
        # the same file compiled twice (different flags): keep the first, as the plugin
        # output is keyed by file+function, not by command
        units.setdefault(rel, {"unit": rel, "id": unit_id(rel), "file": f, "directory": directory, "argv": argv})
    return list(units.values())


def run_unit(u: Dict[str, Any], plugin: str, plugin_args: Dict[str, str], pack_meta: str, timeout: int,
             gcc: str, gxx: str) -> Dict[str, Any]:
    receipt = os.path.join(pack_meta, "receipts", u["id"] + ".json")
    os.makedirs(os.path.dirname(receipt), exist_ok=True)
    if os.path.exists(receipt):
        os.unlink(receipt)
    compiler = gxx if is_cxx(u["file"]) else gcc
    cmd = plugin_argv(u["argv"], u["file"], plugin, plugin_args, receipt, u["unit"], compiler)
    t0 = time.time()
    status, rc, err = "ok", 0, ""
    try:
        p = subprocess.run(cmd, cwd=u["directory"], stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=timeout)
        rc = p.returncode
        err = p.stderr.decode("utf-8", "replace")[-2000:]
        if rc != 0:
            status = "compile_failed"
    except subprocess.TimeoutExpired:
        status, rc, err = "timeout", 124, f"timed out after {timeout}s"
    except OSError as e:
        status, rc, err = "exec_failed", 127, str(e)
    rec = {"unit": u["unit"], "id": u["id"], "status": status, "rc": rc, "seconds": round(time.time() - t0, 2),
           "receipt": os.path.exists(receipt), "mode": "replay"}
    if status != "ok":
        rec["stderr_tail"] = err
    return rec


def replay_all(units: List[Dict[str, Any]], plugin: str, plugin_args: Dict[str, str], pack_meta: str, jobs: int,
               timeout: int, resume: bool = False, gcc: str = "gcc", gxx: str = "g++",
               progress=None) -> List[Dict[str, Any]]:
    log_path = os.path.join(pack_meta, "units.jsonl")
    done = set()
    if resume:
        from .util import read_jsonl
        done = {r["unit"] for r in read_jsonl(log_path) if r.get("status") == "ok" and r.get("receipt")}
    elif os.path.exists(log_path):
        os.unlink(log_path)
    todo = [u for u in units if u["unit"] not in done]
    results: List[Dict[str, Any]] = []

    def work(u):
        r = run_unit(u, plugin, plugin_args, pack_meta, timeout, gcc, gxx)
        append_jsonl(log_path, r)
        return r

    with ThreadPoolExecutor(max_workers=max(1, jobs)) as ex:
        for i, r in enumerate(ex.map(work, todo), 1):
            results.append(r)
            if progress and (i % 50 == 0 or i == len(todo)):
                progress(f"replay {i}/{len(todo)} units")
    return results
