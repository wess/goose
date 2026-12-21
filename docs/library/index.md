# libgoose

Goose is the build tool and package manager for C. Libgoose is the framework
behind it, shipped as `libgoose.a` with public C headers. The `goose` executable
wires a C toolchain into the same framework your own CLI can use.

Use libgoose to build a package manager for your language, your template
library, or a stockpile of suspiciously portable treasure maps. It handles
manifests, Git and local dependencies, lock files, and the command loop. Your
callbacks decide what building or installing a package means.

## Who this is for

### Tool builders

You want to write a small tool that reads `goose.yaml`, audits dependencies, scaffolds projects, or wraps goose with some project-specific logic. You'll use the module APIs directly — `config_load`, `pkg_fetch_all`, `lock_find_sha`, `fs_collect_sources`, etc.

→ Start with [Quickstart](start.md) and [API Reference](api.md).

### Language plugin authors

Fill in a `GooseFramework` to give your project its own command name, manifest,
and build rules. Libgoose supplies dependency and task commands. Register the
callbacks for operations your packages support, such as `build`, `run`, `test`,
and `install`.

Start with [Build your own package manager](create.md), then use the
[Framework reference](framework.md) to add callbacks.

For a working package manager you can use on Node.js projects, follow the
[Nimp tutorial](nimp/index.md). It shows how to embed libgoose in a native
launcher and hand package commands to a separate runtime.

## Install

Build from source — `make install` drops the binary, static lib, and headers:

```sh
git clone https://github.com/wess/goose.git
cd goose
make
make install                  # /usr/local
make install PREFIX=~/.local  # custom prefix
```

Layout:

| Path | |
|------|---|
| `PREFIX/bin/goose` | CLI binary |
| `PREFIX/lib/libgoose.a` | Static library |
| `PREFIX/include/goose/goose.h` | Umbrella header |
| `PREFIX/include/goose/headers/*.h` | Module headers |

Link with:

```sh
cc myprogram.c -I/usr/local/include -L/usr/local/lib -lgoose -o myprogram
```

`libgoose.a` includes vendored libyaml. Homebrew, asdf, and the release archives
also include the library and headers.

## Architecture at a glance

```
                                  ┌──────────────────────────┐
                                  │  your tool / main()      │
                                  └────────────┬─────────────┘
                                               │
                       ┌───────────────────────▼───────────────────────┐
                       │              libgoose.a                        │
                       │                                                │
                       │  framework.c   ← GooseFramework, goose_main    │
                       │  cmd/*.c       ← generic verbs (build, run…)   │
                       │                                                │
                       │  config.c      ← YAML parse/write              │
                       │  pkg.c  lock.c ← deps + lock file              │
                       │  build.c       ← shared build helpers          │
                       │  fs.c          ← filesystem utilities          │
                       │  cmake.c       ← CMakeLists.txt converter      │
                       │                                                │
                       │  libyaml       ← vendored                      │
                       └────────────────────────────────────────────────┘
                                               ▲
                                               │ callbacks
                                  ┌────────────┴─────────────┐
                                  │  language plugin         │
                                  │  (e.g. src/cc/)          │
                                  └──────────────────────────┘
```

The framework handles everything language-agnostic. Language plugins plug in via callbacks stored on a `GooseFramework`. The standard `goose` binary is just the framework + the C language plugin.

## Contents

- [Build your own package manager](create.md) — a working CLI for reusable template packs
- [Quickstart](start.md) — the minimal consumer
- [Framework](framework.md) — `GooseFramework`, the 11 callbacks, lifecycle
- [API Reference](api.md) — `config`, `pkg`, `lock`, `fs`, `build`, `cmake`, `color`
- [Examples](examples.md) — dependency auditor, project scaffolder, custom verb
