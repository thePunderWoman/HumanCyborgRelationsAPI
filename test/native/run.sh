#!/bin/sh
# Build and run the host-side tests. Needs only a C++ compiler.
# Each test_*.cpp is its own program with its own main().
set -e
here=$(cd "$(dirname "$0")" && pwd)
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
for test in "$here"/test_*.cpp; do
    name=$(basename "$test" .cpp)
    echo "== $name"
    ${CXX:-c++} -std=c++14 -DARDUINO=100 -Wall \
        -I"$here/shim" -I"$here/../../src" \
        "$test" "$here/../../src/hcr.cpp" -o "$out/$name"
    "$out/$name"
done
