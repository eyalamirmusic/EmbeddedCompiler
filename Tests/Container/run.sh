#!/bin/bash
# Checks that the app compiles, links and runs C and C++ on a machine with no
# compiler and no development packages. Needs podman, and a download the first time.
#
# usage: run.sh <folder with the EmbeddedCompiler executable>
set -euo pipefail

if (($# != 1)) || [[ ! -x "$1/EmbeddedCompiler" ]]; then
    echo "usage: $0 <folder with the EmbeddedCompiler executable>" >&2
    exit 2
fi

app="$(realpath "$1")"
checks="$(dirname "$(realpath "$0")")"
image=localhost/embedded-compiler-check

if ! podman build --tag "$image" "$checks"; then
    echo "FAILED: building the image" >&2
    exit 1
fi

# Label separation is off because the folders would otherwise need relabelling.
podman run --rm \
    --user 1000:1000 \
    --network none \
    --read-only \
    --cap-drop all \
    --security-opt no-new-privileges \
    --security-opt label=disable \
    --volume "$app:/app:ro" \
    --volume "$checks:/check:ro" \
    --tmpfs /work:rw,exec,mode=1777 \
    --env TMPDIR=/work \
    --workdir /work \
    "$image" bash /check/check.sh
