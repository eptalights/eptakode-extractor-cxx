# eptakode-extractor-cxx

An [Eptakode](http://eptakode.com) GCC plugin for exporting GIMPLE IR instructions from C/C++ source code into JSON or MessagePack format.

The extractor works by loading into GCC during compilation and collecting information from the compiler's intermediate representation.

---

# Quick Start: Extract a C/C++ Project

The recommended way to extract a project. The only thing you need on your machine is [Docker](https://www.docker.com/).
Everything else (GCC, the plugin, CMake, Meson, autotools, `bear`) runs inside the container, and the
project you point it at is mounted read-only and never modified.

```sh
# 1. Build the image once per GCC version (default 13.3.0)
make extract-image GCC_VERSION=13.3.0

# 2. Write a starting recipe, then check the build commands in it
make extract-init PROJECT=/path/to/project PACK=/path/to/pack
$EDITOR /path/to/pack/eptakode-extract.toml

# 3. Build, extract and verify
make extract-run  PROJECT=/path/to/project PACK=/path/to/pack
```

* `PROJECT` is the C/C++ source folder to extract (mounted read-only).
* `PACK` is the output folder for that project. It is created if missing; use one per project.
* Both must be real paths. Extra flags go in `ARGS`, for example `ARGS=--resume`.

The last line of stdout is a JSON verdict (`status`, `exit_code`, counts, `problems`, `next`).
Exit code `0` means the pack is verified; `2` means it needs attention; `3` means it failed. The
`next` hints say what to change in the recipe (for example the apt package for a missing header).

The result is an **extract pack**:

```text
<PACK>/
├── eptakode-extract.toml   # the recipe you edit
├── data/                   # GIMPLE files, one per function (hand this to the lifter)
└── _eptakode/              # metadata only: manifest.json, receipts/, units.jsonl, logs/
```

Common needs:

| I want to...                                  | Do this                                                                 |
| --------------------------------------------- | ----------------------------------------------------------------------- |
| Extract only part of a project                | `extract.include = ["src/**"]` in the recipe                            |
| Use another GCC version                       | `make extract-image GCC_VERSION=12.4.0`, then pass the same to `extract-run` |
| Skip functions the plugin crashes on          | `extract.skip_functions = ["name", ...]`                                |
| Add system libraries the project needs        | `deps.apt = ["libssl-dev", ...]`                                        |
| Re-check an existing pack                     | `make extract-verify PROJECT=... PACK=...`                              |
| Let a coding agent do it                      | See [AGENTS.md](AGENTS.md)                                              |

[AGENTS.md](AGENTS.md) has the full recipe reference, the build-system table (CMake, Meson, autotools,
Make), GCC selection, partial extraction, and the pitfalls. `make extract-test` runs the CLI tests (no Docker needed).

Worked example (zlib, CMake):

```sh
git clone https://github.com/madler/zlib ~/code/zlib
make extract-image
make extract-init PROJECT=~/code/zlib PACK=~/packs/zlib
make extract-run  PROJECT=~/code/zlib PACK=~/packs/zlib
```

---

# Which Workflow Should I Use?

| Situation                                                              | Use                                                                 |
| ---------------------------------------------------------------------- | ------------------------------------------------------------------- |
| Extract a project and be told whether it worked                        | **Quick Start** above (`make extract-*`)                            |
| Debug the plugin, or run it on one file or one command by hand         | [Manual extraction in Docker](projects/README_with_docker.md)       |
| No Docker; you have a matching GCC and its plugin headers locally      | [Manual extraction without Docker](projects/README_without_docker.md) |

The manual workflows pass `-fplugin=...` straight to `gcc`. That is fine for a single file or a plain
Makefile, but on projects that run `configure` or CMake the plugin also runs on their probe compiles, and
nothing checks that the extraction worked. `make extract-*` handles both.

---

# Supported GCC Versions

| GCC Version | Status        | Docker Build Make Target        | Docker Shell Make Target        |
| ----------- | ------------- | ------------------------------- | ------------------------------- |
| `14.1.0`    | Not supported | `make docker-build-14.1.0`      | `make docker-shell-14.1.0`      |
| `13.3.0`    | Supported     | `make docker-build-13.3.0`      | `make docker-shell-13.3.0`      |
| `13.2.0`    | Supported     | `make docker-build-13.2.0`      | `make docker-shell-13.2.0`      |
| `12.4.0`    | Supported     | `make docker-build-12.4.0`      | `make docker-shell-12.4.0`      |
| `11.4.0`    | Supported     | `make docker-build-11.4.0`      | `make docker-shell-11.4.0`      |
| `10.5.0`    | Supported     | `make docker-build-10.5.0`      | `make docker-shell-10.5.0`      |
| `10.4.0`    | Supported     | `make docker-build-10.4.0`      | `make docker-shell-10.4.0`      |

---

# Building the Plugin

The extractor can be built either using Docker or directly on your host system.

## Using Docker

### Requirements

* [Docker](https://www.docker.com/)

Clone the repository:

```sh
git clone https://github.com/eptalights/eptakode-extractor-cxx

cd /path/to/eptakode-extractor-cxx
```

Build the plugin for a supported GCC version:

```sh
make docker-build-<gcc-version>
```

Example:

```sh
make docker-build-13.3.0
```

The generated plugin will be available at:

```text
bin/eptakode_extractor_cxx.so
```

---

## Building Without Docker

### Requirements

* [GCC](https://gcc.gnu.org/)
* [GNU Make](https://www.gnu.org/software/make/)
* GCC plugin development headers (`gcc-plugin-dev`) matching your GCC version

Clone the repository:

```sh
git clone https://github.com/eptalights/eptakode-extractor-cxx

cd /path/to/eptakode-extractor-cxx
```

Build:

```sh
make
```

The generated plugin will be available at:

```text
bin/eptakode_extractor_cxx.so
```

---

# Using the Plugin

The extractor is enabled by passing the plugin path to GCC using:

```text
-fplugin=/path/to/eptakode_extractor_cxx.so
```

The source directory should be provided using:

```text
-fplugin-arg-eptakode_extractor_cxx-source_path
```

This allows extracted data to preserve the original source directory structure.

The extraction output directory is specified using:

```text
-fplugin-arg-eptakode_extractor_cxx-output_path
```

---

## Compile a Single Source File

Example:

```sh
gcc \
    -fplugin=/path/to/eptakode_extractor_cxx.so \
    -fplugin-arg-eptakode_extractor_cxx-source_path=/path/to/source \
    -fplugin-arg-eptakode_extractor_cxx-output_path=/path/to/output \
    -c src/helloworld.cpp
```

---

## Output Format

The extractor supports two output formats:

* `msgpack` (default)
* `json`

To generate JSON output:

```sh
gcc \
    -fplugin=/path/to/eptakode_extractor_cxx.so \
    -fplugin-arg-eptakode_extractor_cxx-source_path=/path/to/source \
    -fplugin-arg-eptakode_extractor_cxx-output_path=/path/to/output \
    -fplugin-arg-eptakode_extractor_cxx-data_format=json \
    -c src/helloworld.cpp
```

---

# Building Projects with Makefiles

For projects that already use a Makefile, pass the plugin configuration through the compiler variable.

Example:

```sh
make CC="gcc \
-fplugin=/path/to/eptakode_extractor_cxx.so \
-fplugin-arg-eptakode_extractor_cxx-source_path=/path/to/source \
-fplugin-arg-eptakode_extractor_cxx-output_path=/path/to/output"
```

---

# Extracting Specific Source Paths

Large projects may contain many directories, but only a specific part of the source tree may need to be analyzed.

Use:

```text
-fplugin-arg-eptakode_extractor_cxx-source_path
```

to restrict extraction to a specific source path.

Example:

```sh
g++ \
    -fplugin=/path/to/eptakode_extractor_cxx.so \
    -fplugin-arg-eptakode_extractor_cxx-source_path=/path/to/selected/source/path \
    -fplugin-arg-eptakode_extractor_cxx-output_path=/path/to/output \
    -c src/helloworld.cpp
```

---

# Skipping Specific Functions

If extraction fails due to unsupported code patterns in specific functions, those functions can temporarily be skipped.

This allows extraction to continue while fixes are developed.

Example:

```sh
gcc \
    -fplugin=/path/to/eptakode_extractor_cxx.so \
    -fplugin-arg-eptakode_extractor_cxx-source_path=/path/to/source \
    -fplugin-arg-eptakode_extractor_cxx-output_path=/path/to/output \
    -fplugin-arg-eptakode_extractor_cxx-data_format=json \
    -fplugin-arg-eptakode_extractor_cxx-skip_functions=function1,function2 \
    -c src/helloworld.cpp
```

---

# Extracting From C/C++ Projects

* **Recommended:** [Quick Start](#quick-start-extract-a-cc-project), which builds the project in Docker, extracts it, and verifies the result.
* **Manual, in Docker** (plugin development, one-off commands): [Extracting From C/C++ Projects](projects/README_with_docker.md)
* **Manual, without Docker** (local GCC and plugin headers): [Extracting From C/C++ Projects Without Docker](projects/README_without_docker.md)

---

# Output Data

The extractor writes one file per function, in the configured output directory (`msgpack` by default, or `json`).
Each file has three top-level keys: `function_info`, `basicblocks` and `gimples`.

Files are laid out as `<output>/<source path with "." replaced by "_">/<function>-<unique id>.<format>`.

With `make extract-*` the output directory is `<PACK>/data/`, next to `<PACK>/_eptakode/` (manifest, per-unit
receipts, logs), which is metadata only. The extracted data can then be consumed by Eptakode tooling for code analysis.

---

# License

See the repository license for details.
