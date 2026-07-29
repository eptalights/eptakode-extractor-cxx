#!/usr/bin/env bash

cd /extractor_cxx
make clean
make
make check
echo "done ..."