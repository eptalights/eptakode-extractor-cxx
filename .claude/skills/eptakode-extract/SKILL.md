---
name: eptakode-extract
description: Extract Eptakode GIMPLE data from a C/C++ project using the Docker-based eptakode-extract pack. Use when asked to prepare, build or extract a C/C++ project for Eptakode analysis.
---
Follow `AGENTS.md` at the repository root: `make extract-image`, then `extract-init`, edit the
recipe, `extract-run`, and iterate on the JSON verdict (last stdout line) using its `next[]` hints.
Report the final `status`, counts, and pack path; stop after ~5 failed iterations.
