#!/bin/bash
# Host-side wrapper: the only host requirement is docker.
#   docker/extract.sh <command> <project-dir> <pack-dir> [extra eptakode-extract args]
# command: detect | init | run | verify
set -euo pipefail
GCC_VERSION="${GCC_VERSION:-13.3.0}"
IMAGE="${EPTAKODE_IMAGE:-eptakode-extract:gcc${GCC_VERSION}}"
cmd="$1"; src="$(cd "$2" && pwd)"; mkdir -p "$3"; out="$(cd "$3" && pwd)"; shift 3
if ! docker image inspect "$IMAGE" >/dev/null 2>&1; then
    echo "error: image $IMAGE does not exist on this machine (it is built locally, not pulled)." >&2
    echo "build it first:  make extract-image GCC_VERSION=${GCC_VERSION}" >&2
    printf '{"status": "usage_error", "exit_code": 4, "problems": ["image %s not built"], "next": ["make extract-image GCC_VERSION=%s"]}
' "$IMAGE" "$GCC_VERSION"
    exit 4
fi
exec docker run --rm \
    -v "$src":/src:ro -v "$out":/out \
    --tmpfs /work:exec,mode=1777,size="${EPTAKODE_WORK_SIZE:-8g}" \
    ${EPTAKODE_DOCKER_ARGS:-} "$IMAGE" "$cmd" "$@"
