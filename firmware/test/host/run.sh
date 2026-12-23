#!/bin/sh
# Builds the portable core with the host compiler and runs its tests.
set -e
here=$(cd "$(dirname "$0")" && pwd); out=$(mktemp -d); trap 'rm -rf "$out"' EXIT
g++ -std=gnu++17 -O2 -Wall -Wextra ${FM1_FLAGS:-} -I "$here/../../lib/fm1dsp/src" "$here"/test_host.cpp "$here"/../../lib/fm1dsp/src/*.cpp -o "$out/t"
"$out/t"
