"""End-to-end tests with a fake `gcc` that emulates the plugin's outputs and receipt."""
import io
import json
import os
import re
import shutil
import stat
import subprocess
import sys
import tempfile
import unittest
from contextlib import redirect_stdout

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
from eptakode_extract import cli  # noqa: E402

FAKE = r'''#!/usr/bin/env python3
import json, os, re, sys
a = sys.argv[1:]
pa = {}
for x in a:
    m = re.match(r"-fplugin-arg-eptakode_extractor_cxx-(\w+)=(.*)", x)
    if m: pa[m.group(1)] = m.group(2)
srcs = [x for x in a if not x.startswith("-") and x.endswith((".c", ".cc", ".cpp"))]
if not srcs: sys.exit(0)
text = open(srcs[-1]).read()
if "COMPILE_ERROR" in text:
    sys.stderr.write("fatal error: openssl/ssl.h: No such file or directory\n"); sys.exit(1)
if "-S" not in a or "receipt_file" not in pa:
    sys.exit(0)  # normal compile: pretend success
if "PLUGIN_CRASH" in text: sys.exit(1)
src = os.path.abspath(srcs[-1]); root = pa["source_path"]
fns = re.findall(r"^\w+ (\w+)\(", text, re.M)
d = os.path.join(pa["output_path"], os.path.relpath(src, root).replace(".", "_"))
os.makedirs(d, exist_ok=True)
fmt = pa.get("data_format", "msgpack"); w = f = 0
for fn in fns:
    if fn.startswith("bad_"): f += 1; continue
    if fmt == "json": body = json.dumps({"function_info": {"fn_name": fn}, "basicblocks": [], "gimples": []}).encode()
    else: body = b"\x83\xaafunction_info\x80\xabbasicblocks\x90\xa7gimples\x90"
    open(os.path.join(d, f"{fn}-XYZ.{fmt}"), "wb").write(body); w += 1
r = {"schema": "eptakode.cxx-receipt/1", "unit": pa["unit"], "gcc_version": "13.3.0", "data_format": fmt,
     "source_path": root, "functions_seen": w + f, "functions_written": w, "functions_failed": f,
     "functions_skipped": {"outside_source_path": 0, "skip_functions": 0, "no_source_file": 0}, "errors": []}
json.dump(r, open(pa["receipt_file"], "w"))
'''


def run_cli(args):
    buf = io.StringIO()
    err = io.StringIO()
    old = sys.stderr
    sys.stderr = err
    try:
        with redirect_stdout(buf):
            rc = cli.main(args)
    finally:
        sys.stderr = old
    last = buf.getvalue().strip().splitlines()[-1]
    return rc, json.loads(last)


class Base(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.mkdtemp()
        self.bin = os.path.join(self.tmp, "bin"); os.makedirs(self.bin)
        for n in ("gcc", "g++"):
            p = os.path.join(self.bin, n)
            open(p, "w").write(FAKE); os.chmod(p, 0o755)
        self.plugin = os.path.join(self.tmp, "plugin.so"); open(self.plugin, "w").write("x")
        self.src = os.path.join(self.tmp, "src"); os.makedirs(self.src)
        self.out = os.path.join(self.tmp, "out")
        self.work = os.path.join(self.tmp, "work", "proj")
        self.old_path = os.environ["PATH"]
        os.environ["PATH"] = self.bin + os.pathsep + self.old_path

    def tearDown(self):
        os.environ["PATH"] = self.old_path
        shutil.rmtree(self.tmp, ignore_errors=True)

    def write(self, name, text):
        p = os.path.join(self.src, name); os.makedirs(os.path.dirname(p), exist_ok=True)
        open(p, "w").write(text)

    def recipe(self, text):
        os.makedirs(self.out, exist_ok=True)
        p = os.path.join(self.out, "eptakode-extract.toml"); open(p, "w").write(text)

    def run_(self, *extra):
        return run_cli(["run", "--src", self.src, "--out", self.out, "--work", self.work, "--plugin", self.plugin, *extra])


REPLAY = '''
[project]
name = "demo"
[build]
inject = "replay"
compile_db = "file:cc.json"
build = """python3 -c "import json,os;r=os.getcwd();json.dump([{'directory':r,'file':f,'command':'gcc -c -O2 -Werror -MD -MF x.d -o x.o '+f} for f in ['a.c','b.c','lib/c.cc','tests/t.c']],open('cc.json','w'))" """
[extract]
format = "json"
'''


class TestReplay(Base):
    def test_pass(self):
        self.write("a.c", "int foo(int x) {}\nint bar() {}\n")
        self.write("b.c", "int baz() {}\n")
        self.write("lib/c.cc", "int qux() {}\n")
        self.write("tests/t.c", "int t() {}\n")
        self.recipe(REPLAY)
        rc, v = self.run_()
        self.assertEqual(rc, 0, v)
        self.assertEqual(v["units"]["total"], 3)  # tests/ excluded
        self.assertEqual(v["functions"]["written"], 4)
        self.assertEqual(v["files_on_disk"], 4)
        m = json.load(open(os.path.join(self.out, "_eptakode", "manifest.json")))
        self.assertEqual(m["status"], "pass")
        # the data dir contains only data
        self.assertEqual(sorted(os.listdir(os.path.join(self.out, "data"))), ["a_c", "b_c", "lib/c_cc".split("/")[0]])

    def test_rerun_keeps_recipe_and_clears_old_data(self):
        self.write("a.c", "int a() {}\n"); self.write("b.c", "int b() {}\n")
        self.write("lib/c.cc", "int c() {}\n"); self.write("tests/t.c", "")
        self.recipe(REPLAY)
        self.assertEqual(self.run_()[0], 0)
        stale = os.path.join(self.out, "data", "stale.json"); open(stale, "w").close()
        self.assertEqual(self.run_()[0], 0)
        self.assertTrue(os.path.exists(os.path.join(self.out, "eptakode-extract.toml")))
        self.assertFalse(os.path.exists(stale))

    def test_msgpack_pack_passes(self):
        self.write("a.c", "int a() {}\n"); self.write("b.c", "int b() {}\n")
        self.write("lib/c.cc", "int c() {}\n"); self.write("tests/t.c", "")
        self.recipe(REPLAY.replace('format = "json"', 'format = "msgpack"'))
        rc, v = self.run_()
        self.assertEqual(rc, 0, v)

    def test_failed_function_needs_attention(self):
        self.write("a.c", "int foo() {}\nint bad_one() {}\n")
        self.write("b.c", "int baz() {}\n"); self.write("lib/c.cc", "int q() {}\n"); self.write("tests/t.c", "")
        self.recipe(REPLAY)
        rc, v = self.run_()
        self.assertEqual(rc, 2, v)
        self.assertTrue(any("failed inside the plugin" in p for p in v["problems"]))

    def test_plugin_never_ran_fails(self):
        for f in ("a.c", "b.c", "lib/c.cc", "tests/t.c"):
            self.write(f, "int x() {}\nPLUGIN_CRASH\n")
        self.recipe(REPLAY)
        rc, v = self.run_()
        self.assertEqual(rc, 3, v)

    def test_missing_header_hint(self):
        for f in ("a.c", "b.c", "lib/c.cc", "tests/t.c"):
            self.write(f, "COMPILE_ERROR\n")
        self.recipe(REPLAY)
        rc, v = self.run_()
        self.assertEqual(rc, 3, v)
        self.assertTrue(any("libssl-dev" in n for n in v["next"]), v["next"])

    def test_build_failure_reports_stage(self):
        self.write("a.c", "int a() {}\n")
        self.recipe('[build]\ncompile_db = "file:cc.json"\nbuild = "echo boom >&2; exit 5"\n')
        rc, v = self.run_()
        self.assertEqual(rc, 3)
        self.assertEqual(v["stage"], "build")

    def test_verify_detects_corrupt_file(self):
        self.write("a.c", "int a() {}\n"); self.write("b.c", "int b() {}\n")
        self.write("lib/c.cc", "int c() {}\n"); self.write("tests/t.c", "")
        self.recipe(REPLAY)
        self.assertEqual(self.run_()[0], 0)
        f = next(os.path.join(dp, x) for dp, _, fs in os.walk(os.path.join(self.out, "data")) for x in fs)
        open(f, "w").write("not json")
        rc, v = run_cli(["verify", "--out", self.out])
        self.assertEqual(rc, 3, v)


SHIM = '''
[build]
inject = "shim"
compile_db = "none"
build = "gcc -c a.c -o a.o && g++ -c lib/c.cc -o c.o && gcc -E a.c > /dev/null && gcc -c conftest.c -o /dev/null"
[extract]
format = "json"
'''


class TestShim(Base):
    def test_shim(self):
        self.write("a.c", "int foo() {}\n"); self.write("lib/c.cc", "int bar() {}\n")
        self.write("conftest.c", "int main() {}\n")
        self.recipe(SHIM)
        rc, v = self.run_()
        self.assertEqual(rc, 0, v)
        self.assertEqual(v["units"]["total"], 2)  # probe and -E skipped
        self.assertEqual(v["functions"]["written"], 2)

    def test_shim_is_fail_open(self):
        self.write("a.c", "int foo() {}\nPLUGIN_CRASH\n"); self.write("lib/c.cc", "int bar() {}\n")
        self.write("conftest.c", "")
        self.recipe(SHIM)
        rc, v = self.run_()
        self.assertNotIn("stage", v)  # the build itself succeeded despite the plugin crash
        self.assertIn(rc, (2, 3))
        self.assertEqual(v["units"]["ok"], 1)


class TestDetect(Base):
    def test_detect(self):
        self.write("CMakeLists.txt", ""); self.write("x.c", "")
        rc, v = run_cli(["detect", "--src", self.src])
        self.assertEqual(v["build_system"], "cmake")
        self.assertIn("compile_commands.json", v["recipe"]["build"]["compile_db"])


class TestRecipeErrors(Base):
    def test_inject_error_shows_value_and_hint(self):
        self.recipe('[build]\ninject = "bear"\nbuild = "true"\n')
        rc, v = run_cli(["run", "--src", self.src, "--out", self.out, "--plugin", self.plugin])
        self.assertEqual(rc, 4)
        msg = v["problems"][0]
        self.assertIn("'bear'", msg)
        self.assertIn("build.compile_db", msg)

    def test_compile_db_error(self):
        self.recipe('[build]\ncompile_db = "cmake"\nbuild = "true"\n')
        rc, v = run_cli(["run", "--src", self.src, "--out", self.out, "--plugin", self.plugin])
        self.assertEqual(rc, 4)
        self.assertIn("build.compile_db is 'cmake'", v["problems"][0])


class TestRecipe(unittest.TestCase):
    def test_mini_toml_matches(self):
        from eptakode_extract import recipe
        text = '[project]\nname = "p"\n[deps]\napt = [\n "a", # c\n "b",\n]\n[build]\nwork_copy = false\nbuild = """make\n-j4"""\n'
        d = recipe._mini_toml(text)
        self.assertEqual(d["deps"]["apt"], ["a", "b"])
        self.assertIs(d["build"]["work_copy"], False)
        self.assertEqual(d["build"]["build"], "make\n-j4")


if __name__ == "__main__":
    unittest.main()
