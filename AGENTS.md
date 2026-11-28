# Extracting a C/C++ project with Eptakode (for coding agents)

Goal: turn a C/C++ project into an **extract pack** (GIMPLE per function, `.msgpack` or `.json`)
that the Eptakode engine can lift. Everything runs in Docker; the host needs only `docker`.

## The two arguments

Every `extract-*` command takes two paths. `<dir>` and `<out>` below are placeholders; replace
them with real folders.

| Variable  | Meaning | Example |
|-----------|---------|---------|
| `PROJECT` | The C/C++ project to extract (its source root). Mounted **read-only**, never modified. | `PROJECT=~/code/zlib` |
| `PACK`    | Where results go. Created if missing. Holds the recipe, `data/` and `_eptakode/`. Use one pack folder per project. | `PACK=~/packs/zlib` |

Extra flags go in `ARGS`, for example `ARGS=--resume`.

Worked example, from a fresh checkout to a verified pack:

```
git clone https://github.com/madler/zlib ~/code/zlib
make extract-image GCC_VERSION=13.3.0                          # once per GCC version
make extract-init  PROJECT=~/code/zlib PACK=~/packs/zlib      # writes ~/packs/zlib/eptakode-extract.toml
$EDITOR ~/packs/zlib/eptakode-extract.toml                     # check configure/build, add deps.apt
make extract-run   PROJECT=~/code/zlib PACK=~/packs/zlib       # last stdout line: JSON verdict
```

Each new project is the same two commands with its own `PROJECT` and `PACK`. If the recipe
is already in the pack, `extract-init` is not needed again.

## Commands

```
make extract-image GCC_VERSION=13.3.0            # once; 10.4–13.3 supported, 14 is not
make extract-detect PROJECT=<dir> PACK=<out>     # guess build system, print a starting recipe
make extract-init   PROJECT=<dir> PACK=<out>     # write <out>/eptakode-extract.toml
make extract-run    PROJECT=<dir> PACK=<out>     # build + extract + verify
make extract-verify PROJECT=<dir> PACK=<out>     # re-check an existing pack
```

`PROJECT` is mounted read-only; the build happens in a copy. Progress goes to stderr, logs to
`<out>/_eptakode/logs/build.log`. **The last line of stdout is a JSON verdict** — read only that.

## Choosing the GCC version

`make extract-run` does not detect a GCC version. It uses the image
`eptakode-extract:gcc$(GCC_VERSION)`, and `GCC_VERSION` defaults to `13.3.0`.

```
make extract-image GCC_VERSION=12.4.0                      # build once per version; images coexist
make extract-run   GCC_VERSION=12.4.0 PROJECT=... PACK=...
make extract-run   EXTRACT_IMAGE=my/image:tag PROJECT=... PACK=...   # any image by exact name
```

Supported: GCC 10.4 to 13.3 (14 does not build). A version you have not built fails with
"image not found": run `extract-image` for it first. Use a project's required GCC if it has one,
and keep one version per project, since the generated GIMPLE differs between versions. Receipts
record the GCC version they ran under.

## Extracting only part of a project

Set `extract.include` (globs relative to the project root; empty means everything). `exclude`
is applied after it.

```toml
[extract]
include = ["src/**", "contrib/minizip/**"]
exclude = ["**/test/**"]
```

- The project still builds in full; only the plugin pass is limited to matching files, which saves
  extraction time but not build time. To limit the build too, set `build.subdir` (only works if
  that folder builds on its own).
- `**` crosses directories. A bare name like `inflate.c` matches only at the root; use
  `**/inflate.c` for any depth.
- The filter works per file. To drop individual functions use `skip_functions`.
- If the filter matches nothing the verdict is `fail` ("no compile units were recorded"); compare
  your patterns with `_eptakode/units_planned.json` from an earlier run.
- A rerun clears `data/` and `_eptakode/` first (the recipe is kept), so the pack matches the filter.

## Loop

1. `extract-init`, open `<out>/eptakode-extract.toml`, fix the build commands if the guess is wrong.
2. `extract-run`. Parse the last stdout line.
3. `exit_code` 0 → done, the pack is `<out>/data` plus `<out>/_eptakode/manifest.json`.
   2 → needs attention, 3 → failed, 4 → bad usage/recipe. Follow `next[]` (concrete suggestions:
   apt package for a missing header, tool to install, functions to skip), edit the recipe, rerun.
   Use `ARGS=--resume` to skip units already extracted.
4. Stop and report to the user after ~5 failed iterations with the verdict and the last log tail.

## Recipe (`eptakode-extract.toml`)

```toml
[project]  name = "demo"
[deps]     apt = ["libssl-dev", "zlib1g-dev"]            # installed in the container before the build
[build]
inject = "replay"        # replay (default) | shim
configure = "./configure"
build = "make -j$(nproc)"
clean = "make clean"
compile_db = "bear"      # bear | file:build/compile_commands.json | none (shim)
subdir = ""              # build root inside the project
env = { CC = "gcc" }
[extract]
format = "msgpack"       # or json
skip_functions = []      # names the plugin crashes on
include = ["src/**"]     # globs relative to the project; empty = everything (see "Extracting only part")
exclude = ["**/test/**"]
timeout_per_file = 300
```

## Choosing the build commands

| Project has            | configure                                              | build                       | compile_db |
|------------------------|--------------------------------------------------------|-----------------------------|------------|
| `CMakeLists.txt`       | `cmake -S . -B build -G Ninja -DCMAKE_EXPORT_COMPILE_COMMANDS=ON` | `cmake --build build` | `file:build/compile_commands.json` |
| `meson.build`          | `meson setup build`                                    | `ninja -C build`            | `file:build/compile_commands.json` |
| `configure`            | `./configure`                                          | `make -j$(nproc)`           | `bear`     |
| `configure.ac` only    | `autoreconf -fi && ./configure`                        | `make -j$(nproc)`           | `bear`     |
| plain `Makefile`       | —                                                      | `make -j$(nproc)`           | `bear`     |
| kernel / Kbuild / bazel| as the project documents; use `inject = "shim"`        |                             | `none`     |

Use **replay** by default: the project builds normally and each compile unit is then re-run once
with the plugin (parallel, per-file timeout). Use **shim** when no compile database can be
produced; the build calls shimmed `gcc`/`g++` which run the real compiler first (so the build
never breaks) and the plugin second.

## Pitfalls

- Needs a **clean** build (stale objects mean no compile commands). Don't use ccache or LTO.
- GCC only. If the project insists on clang, set `CC=gcc CXX=g++` or give up with a clear report.
- Missing headers: `next[]` maps common headers to apt packages; otherwise `apt-file search`.
- `-Werror` is stripped for the plugin pass only; the normal build is untouched.
- Tests, examples and vendored code: put them in `exclude` to keep the pack small.
- A plugin crash on one function: add it to `skip_functions`; do not drop the whole file.

## What a good pack looks like

`_eptakode/manifest.json` has `status: "pass"`, `units.failed == 0`, and `functions.written ==
files_on_disk`. Hand the `data/` directory to the lifter; `_eptakode/` is metadata only.
