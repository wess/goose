# Build and extend Nimp

Nimp is a working example of embedding libgoose in a package manager for
another runtime. This chapter builds the native launcher, walks through its
dispatch path, and adds a command that reads the current project's manifest.

## Build the native launcher

On macOS or Linux, start with a C compiler, Node.js, and an installed Goose
0.2.0 CLI with headers and `libgoose.a`. If you use asdf, add Goose once
with `asdf plugin add goose https://github.com/wess/goose.git`.

Check out Nimp and install its bootstrap dependencies:

```sh
git clone https://github.com/wess/nimp.git nimp
cd nimp
asdf install goose
npm ci --ignore-scripts --no-audit --no-fund
./scripts/build
./bin/nimp engine
```

The source checkout pins Goose in `.tool-versions`. With an existing Nimp
installation, use `nimp ci --ignore-scripts --no-audit --no-fund` in the
checkout in place of the bootstrap npm command.

If you use Goose outside asdf, set `GOOSE_PREFIX` to the installation that
contains `include/goose/goose.h` and `lib/libgoose.a`. Set `GOOSE_BIN` if the
Goose executable is outside PATH. You can also fetch the pinned release
into the checkout. The script verifies the archive against the release
checksums before extracting it.

```sh
./scripts/fetchgoose "$PWD/build/gooseprefix"
GOOSE_PREFIX="$PWD/build/gooseprefix" \
  GOOSE_BIN="$PWD/build/gooseprefix/bin/goose" ./scripts/build
```

`./scripts/build` invokes `goose build --release` using
[Nimp's manifest](https://github.com/wess/nimp/blob/main/goose.yaml). The
result links against `libgoose.a` and is copied into `bin/native/` under your
platform and architecture. `./bin/nimp engine` should report
`"launcher":"libgoose"`.

## Follow a command through the launcher

```text
bin/nimp
  native launcher: src/main.c
    nimp task check -> libgoose reads nimp.yaml and runs the task
    nimp install    -> libgoose dispatches packages -> Node.js executes install
```

1. [`bin/nimp`](https://github.com/wess/nimp/blob/main/bin/nimp) finds the
   native binary for the current platform and passes it the Node executable,
   the JavaScript entry file, and the user arguments.
2. [`src/main.c`](https://github.com/wess/nimp/blob/main/src/main.c) sets the
   framework's tool identity and config file. `goose_main` handles the native
   `task` command. For package commands, it calls the registered `packages`
   callback, which uses `execv` to hand off to Node.
3. [`src/node/entry.js`](https://github.com/wess/nimp/blob/main/src/node/entry.js)
   parses the Nimp flags and invokes the npm command engine. It expands
   workspace selectors and validates immutable installs before dispatch.
   The engine reads `package.json`, `.npmrc`, and `package-lock.json`.

This layout gives the two runtimes clear jobs. Libgoose supplies the native
dispatch and task system. Node supplies npm lockfile and registry behavior,
including the user and project configuration that npm projects already use.

## Add a manifest command

Open `src/node/entry.js` and add this import with the others:

```js
import { readFile } from 'node:fs/promises'
```

Inside `main(argv)`, insert this block just before the call to `runEngine`:

```js
if (argv[0] === 'manifest') {
  const pkg = JSON.parse(await readFile('package.json', 'utf8'))
  console.log(`${pkg.name}@${pkg.version}`)
  return
}
```

Run the new command from the Nimp checkout:

```sh
./bin/nimp manifest
```

It prints `@wesscope/nimp@0.1.0`. The built launcher already hands package commands
to that JavaScript file. A change to the native C launcher goes through
`./scripts/build` again.

Now add the following line to the existing `tasks:` mapping in
`nimp.yaml`:

```yaml
  inspect: "node bin/nimp manifest"
```

```sh
./bin/nimp task inspect
```

The call enters libgoose's task dispatcher, which runs your custom Node
command and prints the same manifest line.

## Verify and package

Nimp can reinstall the dependencies for its own source checkout. The
bootstrap install populated the cache used by this command.

```sh
./bin/nimp ci --offline --ignore-scripts --no-audit --no-fund
./bin/nimp task check
mkdir -p build/dist
./scripts/pack --ignore-scripts --pack-destination build/dist
```

The integration suite uses a local registry to test resolution, immutable
installs, workspaces, executables, and publication. The archive contains the
Node engine and the native launcher you built. From the Nimp checkout, extract
the archive into a separate directory and run your command:

```sh
mkdir -p build/unpacked
tar -xzf build/dist/wesscope-nimp-0.1.0.tgz -C build/unpacked
node build/unpacked/package/bin/nimp manifest
```

The extracted program prints `@wesscope/nimp@0.1.0`. It reads the manifest in the
working directory.

See [Nimp's repository](https://github.com/wess/nimp) for source, tests, and
downloads. To start a smaller C CLI without a Node.js engine, follow
[Build your own package manager](../create.md).
