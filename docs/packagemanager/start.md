# Getting Started

## Install

**Homebrew (macOS):**

```sh
brew tap wess/goose https://github.com/wess/goose.git
brew install wess/goose/goose
```

**Shell script (macOS / Linux):**

```sh
curl -fsSL https://github.com/wess/goose/releases/latest/download/install.sh | sh
```

Install to a custom location:

```sh
curl -fsSL https://github.com/wess/goose/releases/latest/download/install.sh | GOOSE_INSTALL_DIR="$HOME/.local" sh
```

**asdf:**

```sh
asdf plugin add goose https://github.com/wess/goose.git
asdf install goose latest
asdf set goose latest
```

**From source:**

```sh
git clone https://github.com/wess/goose.git
cd goose
make
make install                  # → /usr/local
make install PREFIX=~/.local  # custom prefix
```

To remove: `make uninstall`.

See [Build Goose with Goose](selfhost.md) to build and test Goose from a checkout.

## Your first project

```sh
goose new hello
cd hello
```

This creates:

```
hello/
  goose.yaml       ← project config
  src/
    main.c         ← "Hello from hello!" template
  .gitignore       ← ignores build/, packages/, goose.lock
```

## Build and run

```sh
goose build        # debug   → build/debug/hello
goose build -r     # release → build/release/hello
goose run          # build (debug), then execute
goose run -r       # build (release), then execute
goose run -- foo   # pass args to your binary
```

## The goose.yaml file

```yaml
project:
  name: "hello"
  version: "0.1.0"
  description: "My first goose project"
  author: "Your Name"
  license: "MIT"

build:
  cc: "cc"
  cflags: "-Wall -Wextra -std=c11"
  includes:
    - "src"

dependencies:
```

See [Configuration](configuration.md) for every field.

## Adding a dependency

```sh
goose add https://github.com/user/somelib.git
```

This clones the repo into `packages/somelib/`, writes it to `goose.yaml`, and pins the commit in `goose.lock`. Then in your code:

```c
#include <somelib.h>
```

Pin a specific tag or branch:

```sh
goose add https://github.com/user/somelib.git --version v1.0.0
```

More in [Dependencies](dependencies.md).

## Tests

Drop `.c` files into `tests/`. Each file is a standalone program; exit code 0 = pass:

```c
// tests/basic.c
#include <assert.h>

int main(void) {
    assert(1 + 1 == 2);
    return 0;
}
```

```sh
goose test
```

Goose 0.3.0 can also build tests that use a source transform. The [C pipes
example](plugins.md#try-c-pipes) shows the same plugin working in `src/` and
`tests/`.

## Clean up

```sh
goose clean   # removes build/
```

## Next

- [Commands](commands.md) — full CLI reference
- [Configuration](configuration.md) — every `goose.yaml` field
- [Dependencies](dependencies.md) — deeper dep management
- [Packages](packages.md) — publish your own library
- [Source transforms](plugins.md) — C pipes, `flex`, and custom transpilers
