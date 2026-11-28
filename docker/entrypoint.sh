#!/bin/bash
# Runs as root only to install the recipe's apt packages, then drops to the `extract` user.
# /src is mounted read-only; the build happens in a copy under /work; results go to /out.
set -u
RECIPE="${EPTAKODE_RECIPE:-/out/eptakode-extract.toml}"
cmd="${1:-run}"; shift || true

if [ "$(id -u)" = "0" ]; then
    if [ -f "$RECIPE" ] && [ -z "${EPTAKODE_NO_APT:-}" ]; then
        want=$(python3 -m eptakode_extract deps --recipe "$RECIPE" 2>/dev/null)
        pkgs=""
        for p in $want; do
            dpkg -s "$p" >/dev/null 2>&1 || pkgs="$pkgs $p"   # skip what the image already has
        done
        if [ -n "${pkgs// /}" ]; then
            echo "[entrypoint] apt-get install$pkgs (timeout ${EPTAKODE_APT_TIMEOUT:-300}s)" >&2
            (timeout "${EPTAKODE_APT_TIMEOUT:-300}" sh -c "apt-get update -qq && apt-get install -y --no-install-recommends $pkgs") >&2 \
                || echo "[entrypoint] WARNING: apt install failed or timed out; continuing without it" >&2
        else
            echo "[entrypoint] all deps already installed" >&2
        fi
    fi
    chown -R extract /work /out 2>/dev/null || true
    exec runuser -u extract -- env PYTHONPATH="$PYTHONPATH" PATH="$PATH" \
        python3 -m eptakode_extract "$cmd" "$@"
fi
exec python3 -m eptakode_extract "$cmd" "$@"
