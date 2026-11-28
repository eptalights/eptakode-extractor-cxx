#!/usr/bin/env bash
set -euo pipefail

cd /extractor_cxx
make clean
make
make check
echo "done ..."