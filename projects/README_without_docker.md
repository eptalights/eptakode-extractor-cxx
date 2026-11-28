# Manual Extraction Without Docker

> **Most projects should use the [Quick Start](../README.md#quick-start-extract-a-cc-project)** (`make extract-run`), which needs only
> Docker. Use this guide if you must run the plugin with a local GCC.

## Requirements

* GCC of a [supported version](../README.md#supported-gcc-versions), and GNU Make
* GCC plugin development headers that match your GCC (for example `gcc-13-plugin-dev` on Debian/Ubuntu)
* The target project's own build dependencies

## Build the plugin

```sh
cd /path/to/eptakode-extractor-cxx
make
```

The plugin is written to `bin/eptakode_extractor_cxx.so`. The GCC that builds the plugin must be the same GCC that later
loads it.

## Run it on a project

Put the project under `projects/` (git-ignored), run `make clean` in it, then pass the plugin through the compiler variable:

```sh
cd projects/my-project

make CC="gcc \
-fplugin=/path/to/eptakode-extractor-cxx/bin/eptakode_extractor_cxx.so \
-fplugin-arg-eptakode_extractor_cxx-source_path=/path/to/eptakode-extractor-cxx/projects/my-project \
-fplugin-arg-eptakode_extractor_cxx-output_path=/path/to/output"
```

Or for a single file:

```sh
gcc \
    -fplugin=/path/to/eptakode-extractor-cxx/bin/eptakode_extractor_cxx.so \
    -fplugin-arg-eptakode_extractor_cxx-source_path=/path/to/project \
    -fplugin-arg-eptakode_extractor_cxx-output_path=/path/to/output \
    -c src/example.cpp
```

Nothing verifies the result here. Check that the output folder contains `.msgpack` (or `.json`) files for your sources.

## Plugin options

Documented once, in the main README:

* [Output format](../README.md#output-format)
* [Extracting specific source paths](../README.md#extracting-specific-source-paths)
* [Skipping specific functions](../README.md#skipping-specific-functions)
* [Building projects with Makefiles](../README.md#building-projects-with-makefiles)
