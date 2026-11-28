"""Check that extraction really happened: receipts vs. units vs. files on disk, plus a decode
sample. Writes _eptakode/manifest.json and returns the verdict dict."""

from __future__ import annotations

import json
import os
import random
import time
from typing import Any, Dict, List

from . import SCHEMA_MANIFEST, SCHEMA_RECEIPT, __version__
from .util import hints_from_log, read_jsonl, tail, write_json

EXIT = {"pass": 0, "needs_attention": 2, "fail": 3}


def _data_files(data_dir: str, fmt: str) -> List[str]:
    out = []
    for dp, _, fn in os.walk(data_dir):
        for f in fn:
            if f.endswith("." + fmt):
                out.append(os.path.join(dp, f))
    return out


def _decode(path: str, fmt: str) -> str:
    """Return '' if the file decodes, else a reason."""
    try:
        with open(path, "rb") as f:
            raw = f.read()
        if not raw:
            return "empty file"
        if fmt == "json":
            obj = json.loads(raw.decode("utf-8"))
        else:
            try:
                import msgpack  # type: ignore
                obj = msgpack.unpackb(raw, raw=False, strict_map_key=False)
            except ImportError:
                # no msgpack module: a map header byte is the best cheap check
                b = raw[0]
                if not (0x80 <= b <= 0x8F or b in (0xDE, 0xDF)):
                    return f"first byte 0x{b:02x} is not a msgpack map"
                return ""
        if not isinstance(obj, dict):
            return "decoded but top level is not a map"
        missing = [k for k in ("function_info", "basicblocks", "gimples") if k not in obj]
        if missing:
            return f"decoded but missing top-level key(s) {missing}"
        return ""
    except Exception as e:  # noqa: BLE001
        return f"{type(e).__name__}: {e}"


def verify(pack: str, fmt: str, max_failed_fraction: float = 0.05, sample: int = 20,
           lift_cmd: str | None = None, recipe_name: str = "", extra: Dict[str, Any] | None = None) -> Dict[str, Any]:
    meta = os.path.join(pack, "_eptakode")
    data_dir = os.path.join(pack, "data")
    units = {}
    for r in read_jsonl(os.path.join(meta, "units.jsonl")):
        units[r["unit"]] = r  # last record per unit wins (resume)
    problems: List[str] = []
    next_: List[str] = []

    receipts: Dict[str, Dict[str, Any]] = {}
    for u, r in units.items():
        rp = os.path.join(meta, "receipts", r["id"] + ".json")
        if os.path.exists(rp):
            try:
                with open(rp) as f:
                    rc = json.load(f)
                if rc.get("schema") == SCHEMA_RECEIPT:
                    receipts[u] = rc
            except ValueError:
                pass

    no_receipt = sorted(u for u in units if u not in receipts)
    not_ok = sorted(u for u, r in units.items() if r.get("status") != "ok")
    seen = sum(r["functions_seen"] for r in receipts.values())
    written = sum(r["functions_written"] for r in receipts.values())
    failed = sum(r["functions_failed"] for r in receipts.values())
    skipped = {"outside_source_path": 0, "skip_functions": 0, "no_source_file": 0}
    for r in receipts.values():
        for k in skipped:
            skipped[k] += r.get("functions_skipped", {}).get(k, 0)

    files = _data_files(data_dir, fmt)
    other_fmt = _data_files(data_dir, "json" if fmt == "msgpack" else "msgpack")

    status = "pass"
    log_lines: List[str] = []
    for u in not_ok[:10]:
        log_lines += (units[u].get("stderr_tail") or "").splitlines()
    next_ += hints_from_log(log_lines)
    if not units:
        status = "fail"
        problems.append("no compile units were recorded: the build did not compile anything the extractor could see")
        next_.append("check _eptakode/logs/build.log; for replay mode ensure compile_commands.json has entries "
                     "(clean build first, no ccache), or switch build.inject to 'shim'")
    elif written == 0 or not files:
        status = "fail"
        problems.append("plugin produced no function files")
        if no_receipt and len(no_receipt) == len(units):
            next_.append("the plugin never wrote a receipt: it did not load. Check plugin path, GCC version match "
                         "and the stderr_tail in _eptakode/units.jsonl")
        else:
            next_.append("all functions were skipped: check that extract.include/source_path cover the project "
                         "and skip_functions is not too broad")
    if status != "fail":
        if no_receipt:
            status = "needs_attention"
            problems.append(f"{len(no_receipt)} unit(s) have no receipt (plugin did not finish): e.g. {no_receipt[:5]}")
        if not_ok:
            frac = len(not_ok) / max(1, len(units))
            status = "fail" if frac > max_failed_fraction * 4 else "needs_attention"
            problems.append(f"{len(not_ok)} of {len(units)} unit(s) did not compile with the plugin: e.g. {not_ok[:5]}")
        if failed:
            frac = failed / max(1, seen)
            if status == "pass":
                status = "needs_attention"
            problems.append(f"{failed} function(s) failed inside the plugin ({frac:.1%} of {seen})")
            if frac > max_failed_fraction:
                next_.append("many functions failed: add the crashing ones to extract.skip_functions "
                             "(names are listed in the receipts' errors[])")
        if written != len(files):
            if status == "pass":
                status = "needs_attention"
            problems.append(f"receipts say {written} functions written but {len(files)} .{fmt} files are on disk "
                            "(name collisions or a stale data dir)")
        if other_fmt:
            problems.append(f"{len(other_fmt)} file(s) of the other format found in data/: ignore or clean them")
            if status == "pass":
                status = "needs_attention"

    # decode sample
    bad: List[Dict[str, str]] = []
    rnd = random.Random(0)
    for p in rnd.sample(files, min(sample, len(files))):
        why = _decode(p, fmt)
        if why:
            bad.append({"file": os.path.relpath(p, pack), "why": why})
    if bad:
        status = "fail"
        problems.append(f"{len(bad)} of {min(sample, len(files))} sampled files do not decode: {bad[:3]}")
        next_.append("extraction wrote broken files; rerun after checking disk space and the plugin version")

    lift: Dict[str, Any] = {"ran": False}
    if lift_cmd and files and status != "fail":
        import subprocess
        smoke = rnd.choice(files)
        cmd = lift_cmd.replace("{file}", smoke)
        p = subprocess.run(["bash", "-c", cmd], stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        lift = {"ran": True, "file": os.path.relpath(smoke, pack), "rc": p.returncode,
                "tail": p.stdout.decode("utf-8", "replace")[-800:]}
        if p.returncode != 0:
            status = "needs_attention" if status == "pass" else status
            problems.append("lift smoke test failed on a sampled file")

    build_tail = tail(os.path.join(meta, "logs", "build.log"), 25) if status != "pass" else []
    if status != "pass" and not next_:
        next_ += hints_from_log(build_tail)

    manifest = {
        "schema": SCHEMA_MANIFEST, "tool_version": __version__, "created": time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime()),
        "project": recipe_name, "data_format": fmt, "status": status,
        "units": {"total": len(units), "ok": len(units) - len(not_ok), "failed": len(not_ok), "no_receipt": len(no_receipt)},
        "functions": {"seen": seen, "written": written, "failed": failed, "skipped": skipped},
        "files_on_disk": len(files), "decode_sample": {"checked": min(sample, len(files)), "bad": bad},
        "lift_smoke": lift, "problems": problems,
    }
    if extra:
        manifest.update(extra)
    write_json(os.path.join(meta, "manifest.json"), manifest)

    return {"status": status, "exit_code": EXIT[status], "pack": pack, "units": manifest["units"],
            "functions": manifest["functions"], "files_on_disk": len(files), "problems": problems,
            "next": next_[:8], "build_log_tail": build_tail[-10:]}
