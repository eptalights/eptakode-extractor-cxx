"""Recipe (eptakode-extract.toml) loading with defaults. Uses tomllib when available
(Python 3.11+), otherwise a small built-in parser covering the subset recipes use."""

from __future__ import annotations

import ast
import copy
import os
import re
from typing import Any, Dict

DEFAULTS: Dict[str, Any] = {
    "project": {"name": ""},
    "deps": {"apt": []},
    "build": {
        "inject": "replay",          # replay | shim
        "work_copy": True,           # build in a writable copy of the read-only /src
        "subdir": "",                # build root inside the project
        "configure": "",
        "build": "",
        "clean": "",
        "compile_db": "bear",        # bear | cmake | file:<path> | none (shim mode)
        "env": {},
    },
    "extract": {
        "format": "msgpack",
        "skip_functions": [],
        "jobs": 0,                   # 0 = all cores
        "timeout_per_file": 300,
        "build_timeout": 7200,
        "include": [],               # glob filters on the file path, relative to the project
        "exclude": ["**/test/**", "**/tests/**", "**/conftest.*", "**/CMakeFiles/**"],
        "max_failed_fraction": 0.05,
    },
}


def _merge(base: Dict[str, Any], over: Dict[str, Any]) -> Dict[str, Any]:
    out = copy.deepcopy(base)
    for k, v in over.items():
        if isinstance(v, dict) and isinstance(out.get(k), dict):
            out[k] = _merge(out[k], v)
        else:
            out[k] = v
    return out


def _mini_toml(text: str) -> Dict[str, Any]:
    root: Dict[str, Any] = {}
    cur = root
    lines = text.splitlines()
    i = 0
    while i < len(lines):
        line = lines[i].strip()
        i += 1
        if not line or line.startswith("#"):
            continue
        m = re.match(r"^\[([\w.\-]+)\]$", line)
        if m:
            cur = root
            for part in m.group(1).split("."):
                cur = cur.setdefault(part, {})
            continue
        if "=" not in line:
            raise ValueError(f"bad recipe line: {line!r}")
        key, _, val = line.partition("=")
        key, val = key.strip().strip('"'), val.strip()
        if val.startswith('"""'):
            body = val[3:]
            while '"""' not in body:
                body += "\n" + lines[i]
                i += 1
            val_py: Any = body.split('"""')[0].lstrip("\n")
        else:
            while val.count("[") > val.count("]"):  # multi-line array
                val += " " + re.sub(r"\s#.*$", "", lines[i].strip())
                i += 1
            val = re.sub(r"\s#[^\"']*$", "", val)
            val = val.replace("true", "True").replace("false", "False")
            val_py = ast.literal_eval(val)
        cur[key] = val_py
    return root


def parse(text: str) -> Dict[str, Any]:
    try:
        import tomllib  # type: ignore
        return tomllib.loads(text)
    except ImportError:
        pass
    try:
        import tomli  # type: ignore
        return tomli.loads(text)
    except ImportError:
        return _mini_toml(text)


def load(path: str | None) -> Dict[str, Any]:
    data: Dict[str, Any] = {}
    if path and os.path.exists(path):
        with open(path, "r") as f:
            data = parse(f.read())
    r = _merge(DEFAULTS, data)
    fmt = r["extract"]["format"]
    if fmt not in ("msgpack", "json"):
        raise ValueError(f"extract.format is {fmt!r}; it must be 'msgpack' or 'json'")
    inj = r["build"]["inject"]
    if inj not in ("replay", "shim"):
        hint = ""
        if str(inj).startswith(("bear", "file:", "cmake")) or inj in ("none", "meson"):
            hint = f" ({inj!r} belongs in build.compile_db, not build.inject)"
        raise ValueError(f"build.inject is {inj!r}; it must be 'replay' or 'shim'{hint}")
    cdb = r["build"]["compile_db"]
    if not (cdb in ("bear", "none") or str(cdb).startswith("file:")):
        raise ValueError(f"build.compile_db is {cdb!r}; it must be 'bear', 'file:<path>' or 'none'")
    if not r["extract"]["jobs"]:
        r["extract"]["jobs"] = os.cpu_count() or 2
    return r


def dump_toml(r: Dict[str, Any]) -> str:
    """Write a recipe (init). Only emits the keys we know about."""
    def s(v: Any) -> str:
        if isinstance(v, bool):
            return "true" if v else "false"
        if isinstance(v, (int, float)):
            return str(v)
        if isinstance(v, list):
            return "[" + ", ".join(s(x) for x in v) + "]"
        return '"' + str(v).replace("\\", "\\\\").replace('"', '\\"') + '"'
    out = []
    for sec, vals in r.items():
        out.append(f"[{sec}]")
        for k, v in vals.items():
            if isinstance(v, dict):
                continue
            out.append(f"{k} = {s(v)}")
        out.append("")
    return "\n".join(out)
