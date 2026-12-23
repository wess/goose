# Goose

A build tool and package manager for C, inspired by Rust's Cargo.

Goose scaffolds C projects, manages Git and local dependencies, and runs builds,
tests, and tasks from `goose.yaml`. Since v0.2.0, Goose can build its own CLI and
static library.

Goose 0.3.0 adds source transforms for regular C files and custom extensions.
[See what's new](CHANGELOG.md#030---2026-12-23) or
[try the C pipes example](docs/packagemanager/plugins.md#try-c-pipes).

**libgoose** is the C framework under the CLI. Link `libgoose.a` to build a
package manager for whatever you need to ship. Give your shaders, templates,
or suspiciously well-organized treasure maps their own `add`, `build`, and
`task` commands. [Build your own package manager](docs/library/create.md).

[Nimp](https://github.com/wess/nimp) uses libgoose to launch an npm-compatible
package manager for Node.js. The [Nimp tutorial](docs/library/nimp/index.md)
walks through a real workspace, a native build, and a small extension.

[![A pixel-art goose explores a jungle at sunset](site/assets/trail.png)](https://wess.io/goose/)

[Project site](https://wess.io/goose/) · [Documentation](docs/index.md) · [Releases](https://github.com/wess/goose/releases)

## Features

- **Project scaffolding** -- `goose new` creates a ready-to-build project
- **Dependency management** -- Add packages from any git repository or local path
- **Path dependencies** -- Use `path:` for local packages (like Cargo's `path = "..."`)
- **Automatic builds** -- Discovers `.c` files, resolves include paths, compiles and links
- **Debug and release modes** -- `-g` by default, `-O2` with `--release`
- **Lock file** -- `goose.lock` pins exact commits for reproducible builds
- **Transitive dependencies** -- Packages can depend on other packages
- **Task runner** -- Define and run named shell commands from `goose.yaml`
- **Test runner** -- Discovers and runs test files from `tests/`
- **Source transforms** -- Use plugins with ordinary C files or custom extensions. [Try Elixir-style pipes in C](docs/packagemanager/plugins.md#try-c-pipes).
- **CMake conversion** -- Auto-converts `CMakeLists.txt` packages to `goose.yaml`
- **Install command** -- Build and install binaries to your system
- **Embeddable framework** -- libgoose provides manifest parsing, Git and local dependencies, lock files, and CLI dispatch. Use callbacks to define how your packages build and run.

## Install

**Homebrew (macOS):**

```sh
brew tap wess/goose https://github.com/wess/goose.git
brew install wess/goose/goose
```

**Shell script:**

```sh
curl -fsSL https://github.com/wess/goose/releases/latest/download/install.sh | sh
```

Custom install directory:

```sh
curl -fsSL https://github.com/wess/goose/releases/latest/download/install.sh | GOOSE_INSTALL_DIR="$HOME/.local" sh
```

**asdf:**

```sh
asdf plugin add goose https://github.com/wess/goose.git
asdf install goose latest
asdf set goose latest
```

In the Goose checkout, `asdf install goose` uses the version pinned in `.tool-versions`.
The asdf package includes the CLI, `libgoose.a`, and public headers.

**Package managers:**

Pre-built packages for each release are available on the [Releases](https://github.com/wess/goose/releases) page, including `.tar.gz`, `.deb`, `.rpm`, and Arch Linux `PKGBUILD`.

**Build from source:**

```sh
git clone https://github.com/wess/goose.git
cd goose
make
make install                  # installs to /usr/local
make install PREFIX=~/.local  # custom prefix
```

### Build Goose with Goose

From the repository root, build and test Goose. The build script uses Goose
0.2.0 or newer on `PATH` and falls back to `make cli` to bootstrap a CLI.

```sh
./scripts/build
./build/debug/goose task check
./scripts/build --release
```

Goose builds the CLI and `libgoose.a` in `build/debug/` or `build/release/`. The root manifest links the CLI against the library declared in `src/goose.yaml`, which includes vendored libyaml. The build runs offline. The `check` task runs the functional suite against the debug binary and uses Python 3 for the pipes example.

See [Build Goose with Goose](docs/packagemanager/selfhost.md) for dependencies, asdf setup, and release artifacts.

## Quick Start

```sh
# Create a new project
goose new myapp
cd myapp

# Build and run
goose run
```

Output:

```
     Created new goose project 'myapp'
    Building myapp v0.1.0 (debug)
   Compiling myapp (debug)
    Finished build/debug/myapp
     Running ./build/debug/myapp

Hello from myapp!
```

## Commands

| Command | Description |
|---------|-------------|
| `goose new <name>` | Create a new project |
| `goose init` | Initialize in current directory |
| `goose build [--release]` | Compile the project |
| `goose run [--release]` | Build and run |
| `goose test [--release]` | Build and run tests |
| `goose clean` | Remove build artifacts |
| `goose add <git-url>` | Add a dependency |
| `goose remove <name>` | Remove a dependency |
| `goose update` | Update all dependencies |
| `goose install [--prefix]` | Install binary to system |
| `goose convert [file]` | Convert CMakeLists.txt to goose.yaml |
| `goose task [name]` | List or run a project task |

## Configuration

Every project has a `goose.yaml`:

```yaml
project:
  name: "myapp"
  version: "0.1.0"
  description: "My application"
  author: "Your Name"
  license: "MIT"

build:
  cc: "cc"
  cflags: "-Wall -Wextra -std=c11"
  ldflags: "-lm"
  includes:
    - "src"
    - "include"
  sources:             # optional: explicit source list (overrides auto-discovery)
    - "src/main.c"
    - "src/util.c"

dependencies:
  mathlib:
    git: "https://github.com/user/mathlib.git"
    version: "v1.0.0"
  locallib:
    path: "libs/locallib"

plugins:
  lex:
    ext: ".l"
    command: "flex -t"

tasks:
  demo: "./build/debug/myapp examples/demo.txt"
  check: "./build/debug/myapp --lint"
```

### Build Section

| Field | Default | Description |
|-------|---------|-------------|
| `cc` | `cc` | C compiler |
| `cflags` | `-Wall -Wextra -std=c11` | Compiler flags |
| `ldflags` | (none) | Linker flags |
| `src_dir` | `src` | Source directory |
| `includes` | `["src"]` | Include directories (become `-I` flags) |
| `sources` | (auto) | Explicit source file list (optional, overrides auto-discovery) |

### Build Modes

```sh
goose build           # Debug:   -g -DDEBUG    -> build/debug/myapp
goose build --release # Release: -O2 -DNDEBUG  -> build/release/myapp
```

## Dependencies

Dependencies can be git repositories or local paths. Git dependencies are cloned into `packages/` while path dependencies reference a local directory directly.

```sh
# Add a git dependency
goose add https://github.com/user/mylib.git

# Add with a specific version tag
goose add https://github.com/user/mylib.git --version v1.0.0

# Add with a custom name
goose add https://github.com/user/repo.git --name mylib

# Remove a dependency
goose remove mylib

# Update all git dependencies to latest
goose update
```

### Path Dependencies

For local development or monorepo setups, use `path:` instead of `git:`:

```yaml
dependencies:
  mylib:
    path: "libs/mylib"
```

Path dependencies skip all git operations (clone, pull, lock). Goose reads the dependency's `goose.yaml` from the specified path and resolves its transitive dependencies. This is useful for:

- Working on a library and its consumer simultaneously
- Embedding a library as a git submodule
- Monorepo layouts with multiple packages

### Include Paths

Package authors specify their public include paths in their `goose.yaml`:

```yaml
# In the library's goose.yaml
build:
  includes:
    - "include"    # public headers live here
```

Consumers then include headers directly:

```c
#include <mathlib.h>
```

Goose reads each package's `goose.yaml` and adds the appropriate `-I` flags automatically.

### Lock File

`goose.lock` records exact git commit SHAs for reproducible builds:

```
[[package]]
name = "mathlib"
git = "https://github.com/user/mathlib.git"
sha = "a1b2c3d4e5f6..."
```

Commit this file for applications. When present, `goose build` ensures dependencies match the locked commits. Path dependencies are not tracked in the lock file.

### Transitive Dependencies

If a package has its own `goose.yaml` with dependencies, goose fetches them recursively. All git packages land in your project's `packages/` directory. Path dependencies resolve transitive deps from the local path.

## Tasks

Define named shell commands in `goose.yaml` and run them with `goose task`:

```yaml
tasks:
  demo: "./build/debug/myapp run examples/demo.txt"
  lint: "./build/debug/myapp --lint src/"
  bench: "hyperfine './build/release/myapp input.txt'"
```

```sh
# List all tasks
goose task

# Run a specific task
goose task demo

# Shorthand: unknown commands fall back to task lookup
goose demo
```

Tasks are simple key-value pairs where the key is the task name and the value is the shell command to execute.

## Testing

Create `.c` files in a `tests/` directory. Each file is compiled and run independently. A test passes if it exits with code 0.

```c
// tests/basic.c
#include <assert.h>
#include <stdio.h>
#include <mylib.h>

int main(void) {
    assert(my_add(2, 3) == 5);
    printf("passed\n");
    return 0;
}
```

```sh
$ goose test
     Testing myapp v0.1.0
      PASS basic
      PASS advanced

     Results 2 passed, 0 failed, 2 total
```

Test files have access to:
- All project source files (except `main.c`)
- All package source files and headers
- Your project's include paths

## Creating a Package

Any git repository can be a goose package. Add a `goose.yaml` to give consumers the best experience.

Recommended layout:

```
mylib/
  goose.yaml
  include/         # public headers
    mylib.h
  src/             # implementation
    mylib.c
  .gitignore
```

```yaml
project:
  name: "mylib"
  version: "1.0.0"
  description: "What it does"
  license: "MIT"

build:
  includes:
    - "include"

dependencies:
```

Push to GitHub and tell others to:

```sh
goose add https://github.com/you/mylib.git
```

See the [examples/](examples/) directory for complete working packages.

## Plugins

Define a command in `goose.yaml` to transform ordinary C files before
compilation.

```yaml
plugins:
  pipes:
    command: "python3 tools/cpipe.py"
```

The command receives a source path and writes C to standard output. Set
`ext: ".cp"` to transform only `.cp` files. Goose keeps the generated C
under `build/gen/`. [Try the pipes example](docs/packagemanager/plugins.md#try-c-pipes).

## Project Structure

```
myapp/
  goose.yaml           # project configuration
  goose.lock           # dependency lock file (auto-generated)
  src/                 # your source files
    main.c
  tests/               # test files (optional)
    test_math.c
  build/               # compiled output (auto-generated)
    debug/
      myapp
    release/
      myapp
  packages/            # downloaded git dependencies (auto-generated)
    mathlib/
    stringlib/
  .gitignore
```

## Examples

The `examples/` directory contains:

- **`mathlib/`** -- A math utility library demonstrating the `include/` + `src/` package convention
- **`stringlib/`** -- A string utility library with trim, upper/lower, starts/ends with
- **`mathapp/`** -- An application that depends on both libraries, with tests
- **`gdexample/`** -- An application depending on libgd (a CMake package; goose auto-converts the manifest on fetch)

## Using Goose as a Library

Goose ships as both a CLI and a static library. `libgoose.a` is the framework itself — YAML parsing, dependency resolution, lock files, the CMake converter, the CLI dispatch loop. Use it to build small tools on top of `goose.yaml`, or to build a Cargo-like package manager for another language.

Minimal audit tool:

```c
#include <goose/goose.h>

int main(void) {
    Config cfg;
    if (config_load("goose.yaml", &cfg, NULL) != 0)
        return 1;

    printf("%s v%s (%d deps)\n", cfg.name, cfg.version, cfg.dep_count);
    return 0;
}
```

Compile:

```sh
cc audit.c -I/usr/local/include -L/usr/local/lib -lgoose -o audit
```

To depend on goose as a library from another goose project:

```yaml
dependencies:
  goose:
    path: "libs/goose"
```

`make install` drops everything into place:

```sh
make install PREFIX=~/.local
# installs:
#   ~/.local/bin/goose
#   ~/.local/lib/libgoose.a
#   ~/.local/include/goose/goose.h
#   ~/.local/include/goose/headers/*.h
```

See [the library docs](docs/library/index.md) for the full framework API — `GooseFramework`, the 11 callbacks, and worked examples including a toy Rust frontend.

## Documentation

Full documentation lives under [`docs/`](docs/index.md), split by audience:

**Package manager (CLI users):**

- [Getting Started](docs/packagemanager/start.md)
- [Commands](docs/packagemanager/commands.md)
- [Configuration](docs/packagemanager/configuration.md)
- [Dependencies](docs/packagemanager/dependencies.md)
- [Authoring Packages](docs/packagemanager/packages.md)
- [Source transforms](docs/packagemanager/plugins.md)

**Library (tool builders, language plugin authors):**

- [Overview](docs/library/index.md)
- [Quickstart](docs/library/start.md)
- [Framework](docs/library/framework.md)
- [API Reference](docs/library/api.md)
- [Examples](docs/library/examples.md)

## License

MIT

♥ [Sponsor this project](https://github.com/sponsors/wess)
