#!/bin/bash
# Runs inside the container, started by run.sh: the app folder is /app, this folder
# is /check, and the current directory is the only writable one.
set -euo pipefail

app=/app/EmbeddedCompiler
step="starting"

trap 'status=$?; ((status == 0)) || echo "FAILED: $step" >&2' EXIT

begin() {
    step="$1"
    echo "-- $step"
}

fail() {
    echo "$1" >&2
    exit 1
}

expect() {
    [[ "$1" == "$2" ]] || fail "Expected '$2', got '$1'"
}

# What the app builds must not need the C++ libraries that the image has for the app.
expect_only_c_library() {
    local libraries
    libraries="$(ldd "$1")"

    [[ "$libraries" == *libc.so.6* ]] || fail "$1 does not use libc.so.6: $libraries"

    if grep -E 'not found|libstdc\+\+|libgcc_s|libc\+\+|libunwind' <<< "$libraries"; then
        fail "$1 needs more than the C library"
    fi
}

begin "the user is not root, the network is off and the app folder is read-only"
[[ "$(id -u)" != 0 ]] || fail "Running as root"
expect "$(ls /sys/class/net)" "lo"
grep -qE '^[^ ]+ /app [^ ]+ ro[, ]' /proc/mounts || fail "/app is not mounted read-only"

begin "the image has no compiler, linker or development files"
for tool in gcc g++ cc c++ c89 c99 cpp clang clang++ tcc as ld ld.bfd ld.gold ld.lld \
            lld mold; do
    if found="$(type -P "$tool")"; then
        fail "Found $found"
    fi
done

[[ ! -e /usr/include/stdio.h ]] || fail "Found /usr/include/stdio.h"

# find's own errors are about folders this user cannot read.
found="$(find / \( -path /app -o -path /proc -o -path /sys \) -prune -o \
    \( -name 'crt*.o' -o -name '?crt1.o' -o -name libc.so -o -name libc.a \
       -o -name libc_nonshared.a -o -name 'libgcc*.a' -o -name libstdc++.so \
       -o -name stdio.h -o -name iostream \
       -o -name cc1 -o -name cc1plus -o -name collect2 \) -print 2> /dev/null || true)"
[[ -z "$found" ]] || fail "Found $found"

begin "a C++ shared library is built with one command"
"$app" c++ -shared /check/answer.cpp -o libanswer.so
expect_only_c_library ./libanswer.so

begin "the shared library is loaded and returns 42"
"$app" cc /check/load.c -o load
expect "$(./load ./libanswer.so)" "42"

begin "a C++ program is built and runs"
"$app" c++ -std=c++20 -O2 /check/program.cpp -o program-cpp
expect_only_c_library ./program-cpp
expect "$(./program-cpp)" "C++ 42"

begin "a C program is built and runs"
"$app" cc /check/program.c -o program-c
expect_only_c_library ./program-c
expect "$(./program-c)" $'C 42\nleft'

begin "two compiles run at the same time"
"$app" c++ -shared /check/answer.cpp -o libanswer-parallel.so &
first=$!
"$app" c++ /check/program.cpp -o program-parallel &
second=$!
wait "$first"
wait "$second"
expect "$(./load ./libanswer-parallel.so)" "42"
expect "$(./program-parallel)" "C++ 42"

step="finished"
echo "All container checks passed, with $(ldd --version | head -n 1)"
