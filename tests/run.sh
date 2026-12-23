#!/usr/bin/env sh
# Functional test suite for goose. Exercises the CLI end-to-end against
# the bundled examples and a scratch workspace. No network access required.
set -u

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
GOOSE=${1:-"$ROOT/build/goose"}
case "$GOOSE" in
    /*) ;;
    *) GOOSE="$PWD/$GOOSE" ;;
esac
WORK="$(mktemp -d 2>/dev/null || mktemp -d -t goosetest)"

PASS=0
FAIL=0

cleanup() {
    rm -rf "$WORK"
    rm -rf "$ROOT/examples/mathapp/build" \
           "$ROOT/examples/mathapp/packages" \
           "$ROOT/examples/mathapp/goose.lock"
}
trap cleanup EXIT INT TERM

ok() {
    PASS=$((PASS + 1))
    printf '  ok   %s\n' "$1"
}

bad() {
    FAIL=$((FAIL + 1))
    printf '  FAIL %s\n' "$1"
}

check() {
    # check <description> <command...>
    desc="$1"
    shift
    if "$@" >/dev/null 2>&1; then
        ok "$desc"
    else
        bad "$desc"
    fi
}

if [ ! -x "$GOOSE" ]; then
    echo "error: build $GOOSE before running the functional tests" >&2
    exit 1
fi

echo "goose functional tests"
echo "binary: $GOOSE"
echo

# --- version ---
"$GOOSE" --version | grep -q '^goose ' && ok "version reports goose" || bad "version reports goose"

# --- new / run / clean ---
( cd "$WORK" && "$GOOSE" new hello ) >/dev/null 2>&1
check "new creates goose.yaml" test -f "$WORK/hello/goose.yaml"
check "new creates src/main.c" test -f "$WORK/hello/src/main.c"
check "new creates .gitignore" test -f "$WORK/hello/.gitignore"

( cd "$WORK/hello" && "$GOOSE" build ) >/dev/null 2>&1
check "build produces debug binary" test -x "$WORK/hello/build/debug/hello"

RUNOUT="$( cd "$WORK/hello" && "$GOOSE" run 2>/dev/null )"
echo "$RUNOUT" | grep -q "Hello from hello" && ok "run executes the binary" || bad "run executes the binary"

( cd "$WORK/hello" && "$GOOSE" build --release ) >/dev/null 2>&1
check "release build produces release binary" test -x "$WORK/hello/build/release/hello"

( cd "$WORK/hello" && "$GOOSE" clean ) >/dev/null 2>&1
check "clean removes build dir" test ! -d "$WORK/hello/build"

# --- convert (CMake -> goose.yaml) ---
mkdir -p "$WORK/conv"
cat > "$WORK/conv/CMakeLists.txt" <<'CMAKE'
cmake_minimum_required(VERSION 3.10)
project(demo VERSION 1.2.3)
add_executable(demo src/main.c)
target_include_directories(demo PRIVATE include)
CMAKE
( cd "$WORK/conv" && "$GOOSE" convert CMakeLists.txt ) >/dev/null 2>&1
check "convert writes goose.yaml" test -f "$WORK/conv/goose.yaml"
grep -q 'name: "demo"' "$WORK/conv/goose.yaml" && ok "convert carries project name" || bad "convert carries project name"
grep -q 'version: "1.2.3"' "$WORK/conv/goose.yaml" && ok "convert carries version" || bad "convert carries version"

# --- path dependency resolution via the mathapp example ---
APP="$ROOT/examples/mathapp"
rm -rf "$APP/build" "$APP/packages" "$APP/goose.lock"
( cd "$APP" && "$GOOSE" build ) >/dev/null 2>&1
check "path-dep example builds offline" test -x "$APP/build/debug/mathapp"

APPRUN="$( cd "$APP" && "$GOOSE" run 2>/dev/null )"
echo "$APPRUN" | grep -q "2 + 3 = 5" && ok "path-dep example runs" || bad "path-dep example runs"

# --- test runner exercises tests/ against path deps ---
TESTOUT="$( cd "$APP" && "$GOOSE" test 2>&1 )"
echo "$TESTOUT" | grep -q "2 passed, 0 failed" && ok "example test runner reports 2 passed" || bad "example test runner reports 2 passed"

# --- library mode: type "lib" produces a static archive ---
LIB="$WORK/greet"
mkdir -p "$LIB/src/detail" "$LIB/include"
cat > "$LIB/goose.yaml" <<'YAML'
project:
  name: "greet"
  version: "1.0.0"
  type: "lib"

build:
  cc: "cc"
  cflags: "-Wall -Wextra -std=c11"
  includes:
    - "include"

dependencies:
YAML
cat > "$LIB/include/greet.h" <<'H'
#ifndef GREET_H
#define GREET_H
int greet_value(void);
#endif
H
cat > "$LIB/src/greet.c" <<'C'
#include "greet.h"
int detail_value(void);
int greet_value(void) { return detail_value(); }
C
cat > "$LIB/src/detail/greet.c" <<'C'
int detail_value(void) { return 42; }
C
( cd "$LIB" && "$GOOSE" build ) >/dev/null 2>&1
check "lib build produces static archive" test -f "$LIB/build/debug/libgreet.a"

# --- binary consuming a path-dep lib builds and runs ---
CONS="$WORK/greetapp"
mkdir -p "$CONS/src"
cat > "$CONS/goose.yaml" <<'YAML'
project:
  name: "greetapp"
  version: "0.1.0"

build:
  cc: "cc"
  cflags: "-Wall -Wextra -std=c11"
  includes:
    - "src"
  sources:
    - "src/main.c"

dependencies:
  greet:
    path: "../greet"
YAML
cat > "$CONS/src/main.c" <<'C'
#include <stdio.h>
#include <greet.h>
int main(void) {
    printf("greet=%d\n", greet_value());
    return 0;
}
C
cat > "$CONS/src/unused.c" <<'C'
#error This source is excluded by the manifest
C
( cd "$CONS" && "$GOOSE" build ) >/dev/null 2>&1
check "lib consumer builds with explicit sources" test -x "$CONS/build/debug/greetapp"
CONSRUN="$( cd "$CONS" && "$GOOSE" run 2>/dev/null )"
echo "$CONSRUN" | grep -q "greet=42" && ok "archive links sources with the same basename" || bad "archive links sources with the same basename"

cp "$LIB/build/debug/libgreet.a" "$WORK/original.a"
printf '#error A source failed to compile\n' > "$LIB/src/broken.c"
if ( cd "$LIB" && GOOSE_JOBS=2 "$GOOSE" build ) >/dev/null 2>&1; then
    bad "parallel library build rejects a failed compile"
else
    ok "parallel library build rejects a failed compile"
fi
check "failed library build preserves the previous archive" cmp "$WORK/original.a" "$LIB/build/debug/libgreet.a"

# --- workspace: builds all members in dependency order ---
WS="$WORK/ws"
mkdir -p "$WS/corelib/src" "$WS/corelib/include" "$WS/tool/src"
cat > "$WS/goose.yaml" <<'YAML'
workspace:
  members:
    - "tool"
    - "corelib"

project:
  name: "ws"
  version: "0.1.0"

build:
  cc: "cc"
  cflags: "-Wall -Wextra -std=c11"
  includes:
    - "src"

dependencies:
YAML
cat > "$WS/corelib/goose.yaml" <<'YAML'
project:
  name: "corelib"
  version: "1.0.0"
  type: "lib"

build:
  cc: "cc"
  cflags: "-Wall -Wextra -std=c11"
  includes:
    - "include"

dependencies:
YAML
cat > "$WS/corelib/include/corelib.h" <<'H'
#ifndef CORELIB_H
#define CORELIB_H
int core_answer(void);
#endif
H
cat > "$WS/corelib/src/corelib.c" <<'C'
#include "corelib.h"
int core_answer(void) { return 7; }
C
cat > "$WS/tool/goose.yaml" <<'YAML'
project:
  name: "tool"
  version: "0.1.0"

build:
  cc: "cc"
  cflags: "-Wall -Wextra -std=c11"
  includes:
    - "src"

dependencies:
  corelib:
    path: "../corelib"
YAML
cat > "$WS/tool/src/main.c" <<'C'
#include <stdio.h>
#include <corelib.h>
int main(void) {
    printf("answer=%d\n", core_answer());
    return 0;
}
C
WSOUT="$( cd "$WS" && "$GOOSE" build 2>&1 )"
if printf '%s\n' "$WSOUT" | grep -q "2 ok, 0 failed"; then
    ok "workspace reports all members built"
else
    printf '%s\n' "$WSOUT" >&2
    bad "workspace reports all members built"
fi
check "workspace built lib member archive" test -f "$WS/corelib/build/debug/libcorelib.a"
check "workspace built binary member" test -x "$WS/tool/build/debug/tool"

# --- source transforms ---
PIPES="$WORK/pipes"
mkdir -p "$PIPES"
cp -R "$ROOT/examples/pipes/src" "$ROOT/examples/pipes/tests" \
      "$ROOT/examples/pipes/tools" "$ROOT/examples/pipes/goose.yaml" \
      "$ROOT/examples/pipes/port.txt" "$PIPES"
PIPERUN="$( cd "$PIPES" && "$GOOSE" run 2>&1 )"
if [ "$?" -eq 0 ] && printf '%s\n' "$PIPERUN" | grep -q '^port=8080$'; then
    ok "run transforms ordinary .c on a clean checkout"
else
    printf '%s\n' "$PIPERUN" >&2
    bad "run transforms ordinary .c on a clean checkout"
fi
check "generated C is available without overwriting the input" \
    grep -F 'validate_port(' "$PIPES/build/gen/project/c/src/main.c"
check "original C keeps its pipe expression" grep -F '|>' "$PIPES/src/main.c"
if ( cd "$PIPES" && "$GOOSE" test && "$GOOSE" install --prefix "$WORK/install" ) >/dev/null 2>&1; then
    ok "test and install transform ordinary .c"
else
    bad "test and install transform ordinary .c"
fi

mv "$PIPES/src/main.c" "$PIPES/src/main.cp"
mv "$PIPES/tests/port.c" "$PIPES/tests/port.cp"
printf '    ext: ".cp"\n' >> "$PIPES/goose.yaml"
if ( cd "$PIPES" && "$GOOSE" build && "$GOOSE" test ) >/dev/null 2>&1; then
    ok "custom extension transforms project and test files alongside ordinary C"
else
    bad "custom extension transforms project and test files alongside ordinary C"
fi
check "a new build clears outputs for the old extension" \
    test ! -e "$PIPES/build/gen/project/c/src/main.c"

TRANSFORM="$WORK/transforms"
mkdir -p "$TRANSFORM/src/first" "$TRANSFORM/src/second"
cat > "$TRANSFORM/goose.yaml" <<'YAML'
project:
  name: "transforms"
  version: "0.1.0"
build:
  cflags: "-Wall -Wextra -std=c11 -x c"
plugins:
  copy:
    command: "cat -u"
YAML
cat > "$TRANSFORM/src/main.c" <<'C'
int first(void), second(void);
int main(void) { return first() != 11 || second() != 22; }
C
printf '#define VALUE 11\n' > "$TRANSFORM/src/first/value.h"
printf '#define VALUE 22\n' > "$TRANSFORM/src/second/value.h"
printf '#include "value.h"\nint first(void) { return VALUE; }\n' > "$TRANSFORM/src/first/value.c"
printf '#include "value.h"\nint second(void) { return VALUE; }\n' > "$TRANSFORM/src/second/value.c"
printf 'int old(void) { return 0; }\n' > "$TRANSFORM/src/old.c"
if ( cd "$TRANSFORM" && "$GOOSE" run ) >/dev/null 2>&1; then
    ok "same basenames keep separate outputs and local headers"
else
    bad "same basenames keep separate outputs and local headers"
fi
rm "$TRANSFORM/src/old.c"
if ( cd "$TRANSFORM" && "$GOOSE" build ) >/dev/null 2>&1 &&
   [ ! -e "$TRANSFORM/build/gen/project/c/src/old.c" ]; then
    ok "deleting an input removes its generated output"
else
    bad "deleting an input removes its generated output"
fi

cp "$TRANSFORM/build/debug/transforms" "$WORK/previous"
cat > "$TRANSFORM/reject" <<'SH'
cat "$1"
exit 1
SH
cat >> "$TRANSFORM/goose.yaml" <<'YAML'
  reject:
    command: "sh ./reject"
YAML
if ( cd "$TRANSFORM" && "$GOOSE" build ) >/dev/null 2>&1; then
    bad "build rejects a plugin that fails after writing C"
else
    ok "build rejects a plugin that fails after writing C"
fi
check "plugin failure preserves the previous binary" \
    cmp "$WORK/previous" "$TRANSFORM/build/debug/transforms"
check "plugin failure removes partial outputs" test ! -e "$TRANSFORM/build/gen"

echo
echo "results: $PASS passed, $FAIL failed"
[ "$FAIL" -eq 0 ]
