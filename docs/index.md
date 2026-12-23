# Goose and libgoose

Goose is the CLI for building C projects. Libgoose is the C library that powers
it. Use the CLI for your C projects, or use the library to write a package
manager for a language, a collection of templates, or the finest bundle of
treasure maps ever tagged in Git.

## [Package Manager](packagemanager/index.md)

The `goose` CLI — a Cargo-inspired build tool and package manager for C. Start here if you want to use goose to build C projects.

- [Getting Started](packagemanager/start.md) — your first project in two minutes
- [Build Goose with Goose](packagemanager/selfhost.md) — build the CLI and static library from a checkout
- [Commands](packagemanager/commands.md) — every subcommand with options
- [Configuration](packagemanager/configuration.md) — the `goose.yaml` schema
- [Dependencies](packagemanager/dependencies.md) — git deps, path deps, lock files
- [Packages](packagemanager/packages.md) — authoring and publishing libraries
- [Source transforms](packagemanager/plugins.md) — C pipes, lexer generators, and custom transpilers

## [libgoose](library/index.md)

Link `libgoose.a` to use manifests, Git and local dependencies, lock files, and
CLI dispatch in your own tool. Register callbacks to define what your packages
do when someone builds, tests, or installs them.

- [Build your own package manager](library/create.md) — write a CLI that catalogs reusable template packs
- [Nimp tutorial](library/nimp/index.md) — use and extend a Node.js package manager built with Goose
- [Overview](library/index.md) — what ships, when to use it
- [Getting Started](library/start.md) — a minimal working consumer
- [Framework](library/framework.md) — `GooseFramework`, callbacks, lifecycle
- [API Reference](library/api.md) — config, pkg, lock, fs, build, cmake modules
- [Examples](library/examples.md) — dependency auditor, project scaffolder, custom verb

## Examples

Working code lives in [`examples/`](../examples/):

- `examples/mathlib/` — library package with `include/` + `src/` split
- `examples/stringlib/` — another library package
- `examples/mathapp/` — app consuming both libraries, with tests
- `examples/gdexample/` — app depending on a CMake-based library (libgd)
- `examples/pipes/` — Elixir-style pipes in ordinary C files
