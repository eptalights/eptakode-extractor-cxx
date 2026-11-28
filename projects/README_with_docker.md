# Manual Extraction in Docker

> **Most projects should use the [Quick Start](../README.md#quick-start-extract-a-cc-project)** (`make extract-run`). It builds
> the project in a container, runs the plugin only on real compiles, and verifies the result.
> Use this manual guide to develop or debug the plugin, or to run it by hand on one file or one command.

In this workflow you enter the plugin's Docker development container and pass the GCC plugin flags yourself.

## Contents

- [How it differs from `make extract-run`](#how-it-differs-from-make-extract-run)
- [Setup](#setup)
- [Build a project with the plugin](#build-a-project-with-the-plugin)
- [Compile a single file](#compile-a-single-file)
- [Plugin options](#plugin-options)
- [Directory layout](#directory-layout)

---

# How it differs from `make extract-run`

| | Manual (this guide) | `make extract-run` |
| --- | --- | --- |
| Plugin runs on | every `gcc` call, including `configure` and CMake probe compiles | real compiles only (replayed or shimmed) |
| Result check | none; look in `output/` yourself | receipts, file counts, decode sample, JSON verdict |
| Output | shared `/extractor_cxx/output` | one pack per project |
| Source tree | built in place (writes into it) | read-only mount, built in a copy |
| Build systems | plain Makefile works best; CMake ignores a `CC=` override | CMake, Meson, autotools, Make |

---

# Setup

Put the project under `projects/` (git-ignored), then pick a supported GCC version from
[Supported GCC Versions](../README.md#supported-gcc-versions):

```sh
cd projects
git clone https://github.com/example/project.git      # or: curl -L <url> -o p.zip && unzip p.zip
cd ..

make docker-build-<gcc-version>     # builds bin/eptakode_extractor_cxx.so with that GCC
make docker-shell-<gcc-version>     # opens a shell in the container
```

Inside the container the repository is mounted at `/extractor_cxx`:

| Host path | Container path |
| --- | --- |
| `./bin` | `/extractor_cxx/bin` (plugin: `eptakode_extractor_cxx.so`) |
| `./projects` | `/extractor_cxx/projects` |
| `./src` | `/extractor_cxx/src` |

```sh
cd /extractor_cxx
ls bin          # expect eptakode_extractor_cxx.so
ls projects     # your projects
```

---

# Build a project with the plugin

For a Makefile project, pass the plugin through the compiler variable:

```sh
cd /extractor_cxx/projects/my-project

make CC="gcc \
-fplugin=/extractor_cxx/bin/eptakode_extractor_cxx.so \
-fplugin-arg-eptakode_extractor_cxx-source_path=/extractor_cxx/projects/my-project \
-fplugin-arg-eptakode_extractor_cxx-output_path=/extractor_cxx/output/my-project"
```

Extracted data appears under `/extractor_cxx/output/my-project` (`./output/my-project` on the host).

Notes for projects with `configure` or CMake:

* Run `make clean` first. Objects that are already built are not compiled again, so they produce no data.
* `./configure CC="$CC"` also runs the plugin on its probe compiles. Prefer `make extract-run`, which avoids this.
* Nothing checks the result here. Count the files in the output folder, and use `make extract-verify` on a pack if you want a check.

---

# Compile a single file

```sh
gcc \
    -fplugin=/extractor_cxx/bin/eptakode_extractor_cxx.so \
    -fplugin-arg-eptakode_extractor_cxx-source_path=/extractor_cxx/projects/my-project \
    -fplugin-arg-eptakode_extractor_cxx-output_path=/extractor_cxx/output/my-project \
    -c src/helloworld.cpp
```

---

# Plugin options

These are documented once, in the main README:

* [Output format](../README.md#output-format) (`data_format=msgpack|json`)
* [Extracting specific source paths](../README.md#extracting-specific-source-paths) (`source_path`)
* [Skipping specific functions](../README.md#skipping-specific-functions) (`skip_functions`)
* [Building projects with Makefiles](../README.md#building-projects-with-makefiles)

---

# Directory layout

```text
eptakode-extractor-cxx/
├── bin/
│   └── eptakode_extractor_cxx.so
├── src/
├── projects/                 # git-ignored scratch space
│   ├── README.md
│   └── my-project/
├── output/                   # git-ignored
└── README.md
```
