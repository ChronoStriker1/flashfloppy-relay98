#!/bin/bash
root=$(cd "$(dirname "$(readlink -f "$0")")/../.." && pwd)
exec docker run --rm --init -u "$(id -u):$(id -g)" -e HOME=/tmp -v "$root":/src -w /src "${IMAGE:-flashfloppy-relay98}" "$@"
