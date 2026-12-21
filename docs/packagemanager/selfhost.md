# Build Goose with Goose

Goose 0.2.0 can compile its own CLI and static library. You need a C11 compiler,
`ar`, and a POSIX shell. Make is needed for the fallback build on a fresh machine.

## Build from a checkout

```sh
./scripts/build
./build/debug/goose task check
./scripts/build --release
```

The script uses Goose 0.2.0 or newer from `PATH` or the version selected by asdf.
If neither provides a compatible executable, `make cli` builds a bootstrap
binary at `build/goose`. That binary then runs Goose's own build.

With asdf, add the plugin and install the version pinned by the checkout.

```sh
asdf plugin add goose https://github.com/wess/goose.git
asdf install goose
asdf exec goose --version
```

## Build outputs

| Output | Debug | Release |
|--------|-------|---------|
| CLI | `build/debug/goose` | `build/release/goose` |
| Static library | `build/debug/libgoose.a` | `build/release/libgoose.a` |

The root `goose.yaml` compiles `src/main.c` and links it with a local path
dependency declared in `src/goose.yaml`. That manifest lists the framework, C
backend, and vendored libyaml sources. The self-build runs offline and reads the
CLI version from `VERSION`.

## Self-build performance

On the development branch, Goose compiles independent C files in a library
in parallel. Its own build spends most of its time compiling `libgoose.a`,
including vendored libyaml.

| Self-build | Goose 0.2.0 | Development build |
|------------|-------------|-------------------|
| Clean debug | 1.93 s | 0.72 s |
| Repeat debug | 1.90 s | 0.73 s |
| Clean release | 2.69 s | 0.97 s |
| Repeat release | 2.81 s | 0.99 s |

These are medians of five builds on an Apple M3 Max with macOS 27.3 and Apple
Clang 21.0.0. Both executables built the same checkout with `GOOSE_JOBS` unset.
Each run alternated between executables, starting with an empty `build/`
directory for the clean build and rerunning immediately for the repeat.
Goose recompiles the sources on both runs.

Build the development CLI and pass a job limit to reproduce the current build
with a different amount of parallelism.

```sh
make cli
GOOSE_JOBS=4 ./build/goose build --release
```

## Tests and release builds

`./build/debug/goose task check` runs the functional suite with the rebuilt
debug CLI. To test the release CLI, run `sh tests/run.sh build/release/goose`.

The release workflow packages the Goose-built binaries and libraries for macOS
and Linux, with headers and SHA-256 checksums. The asdf plugin verifies the
downloaded archive against the published checksum before installing it.
