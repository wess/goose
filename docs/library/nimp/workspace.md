# Build a Node workspace with Nimp

In this chapter, a shared module adds numbers and an app uses it. Install
[Nimp](index.md#install-nimp) first. Use a new directory so the install
commands only affect the tutorial project.

## Create the workspace

```sh
mkdir nimptutorial
cd nimptutorial
mkdir -p packages/core packages/app

cat > package.json <<'JSON'
{
  "name": "nimptutorial",
  "version": "1.0.0",
  "private": true,
  "workspaces": ["packages/*"]
}
JSON

cat > packages/core/package.json <<'JSON'
{
  "name": "@workshop/core",
  "version": "1.0.0",
  "type": "module",
  "exports": "./index.js",
  "scripts": {
    "test": "node --test test.js"
  }
}
JSON

cat > packages/core/index.js <<'JS'
import isNumber from 'is-number'

export function sum(values) {
  if (!values.every(isNumber)) throw new TypeError('Every value must be numeric')
  return values.reduce((total, value) => total + Number(value), 0)
}
JS

cat > packages/core/test.js <<'JS'
import assert from 'node:assert/strict'
import test from 'node:test'
import { sum } from './index.js'

test('adds numbers and numeric strings', () => {
  assert.equal(sum([20, '22']), 42)
  assert.throws(() => sum([20, 'honk']), TypeError)
})
JS

cat > packages/app/package.json <<'JSON'
{
  "name": "@workshop/app",
  "version": "1.0.0",
  "type": "module",
  "dependencies": {
    "@workshop/core": "1.0.0"
  },
  "scripts": {
    "start": "node index.js",
    "test": "node --test test.js"
  }
}
JSON

cat > packages/app/index.js <<'JS'
import { sum } from '@workshop/core'

console.log(sum([20, '22']))
JS

cat > packages/app/test.js <<'JS'
import assert from 'node:assert/strict'
import test from 'node:test'
import { sum } from '@workshop/core'

test('uses the shared workspace module', () => {
  assert.equal(sum([35, 7]), 42)
})
JS
```

The app's dependency range matches the local core workspace version.
Install `is-number` from the npm registry into the core workspace.

```sh
nimp --filter '@workshop/core' add is-number@7.0.0 --save-exact --ignore-scripts
nimp why is-number
nimp --filter '@workshop/app' run start
```

The last command prints `42`. The add command saves the dependency in
`packages/core/package.json` and writes `package-lock.json` in the workspace
root. Nimp links the local core package so the app can import it by name.

## Run workspace tests in dependency order

```sh
nimp --filter '@workshop/app...' test
```

The suffix `...` selects the app and its workspace dependencies. Nimp tests
`@workshop/core` first, then `@workshop/app`. A plain
`--filter '@workshop/app'` selects just the app. A prefix such as
`--filter '...@workshop/core'` selects the core and packages that depend on it.

To run every workspace test, use `nimp -r test`. You can exclude a workspace
with a quoted filter such as `--filter '!@workshop/app'`.

## Freeze the lockfile and reinstall offline

The first install populated the npm cache. Use that cache to reinstall
without contacting the registry:

```sh
nimp install --immutable --offline --ignore-scripts
nimp --filter '@workshop/app...' test
```

An immutable install checks the manifests against the lockfile before
reinstalling. Try changing the declared range while keeping the same
resolved version:

```sh
nimp --filter '@workshop/core' pkg set 'dependencies.is-number=^7.0.0'
nimp install --immutable --offline --ignore-scripts
```

The install exits with a stale-lockfile error for `packages/core`. Restore
the recorded range and run the check again:

```sh
nimp --filter '@workshop/core' pkg set 'dependencies.is-number=7.0.0'
nimp install --immutable --offline --ignore-scripts
```

If the cache is missing a package, run an online install to populate it,
then repeat the offline install.

## Try the isolated layout

A clean install with `--isolated` uses the engine's experimental linked
layout. Check the store and run the same workspace tests:

```sh
nimp ci --isolated --offline --ignore-scripts
test -d node_modules/.store
nimp --filter '@workshop/app...' test
```

This layout puts registry packages under `node_modules/.store` and links
them where they are used. The project still uses `package-lock.json`.
A subsequent `nimp ci --offline --ignore-scripts` returns to the default
layout if that is the installation strategy configured for the project.

## Add a Goose task

On macOS or Linux with the native launcher, add a root `nimp.yaml`:

```sh
cat > nimp.yaml <<'YAML'
tasks:
  check: "nimp --filter '@workshop/app...' test"
YAML

nimp task
nimp task check
```

`nimp task` lists the YAML task. `nimp task check` dispatches it through
libgoose, which starts Nimp again to run the two Node workspace scripts.
`nimp run` reads scripts from `package.json`.

Next, [build and extend Nimp itself](build.md).
