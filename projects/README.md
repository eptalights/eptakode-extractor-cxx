# Extracting From C/C++ Projects

`projects/` is a scratch area for target codebases. Its contents are git-ignored (only these READMEs are tracked), so clone or
unpack projects here freely.

Pick a workflow:

| Goal                                                               | Guide                                                                                   |
| ------------------------------------------------------------------ | --------------------------------------------------------------------------------------- |
| Extract a project and get a verified result (**recommended**)      | [Quick Start in the main README](../README.md#quick-start-extract-a-cc-project)         |
| Run the plugin by hand inside the Docker dev container             | [README_with_docker.md](README_with_docker.md)                                          |
| Run the plugin by hand with a local GCC, no Docker                 | [README_without_docker.md](README_without_docker.md)                                    |

The recommended workflow takes a project folder anywhere on your machine; it does not need to live in `projects/`:

```sh
make extract-run PROJECT=$PWD/projects/<project-name> PACK=$PWD/output/<project-name>-pack
```

## Example: zlib (CMake)

```sh
cd projects
git clone https://github.com/madler/zlib
cd ..
make extract-image
make extract-init PROJECT=$PWD/projects/zlib PACK=$PWD/output/zlib-pack
make extract-run  PROJECT=$PWD/projects/zlib PACK=$PWD/output/zlib-pack
```

For other build systems (Meson, autotools, plain Make) see the build-system table in [AGENTS.md](../AGENTS.md).
