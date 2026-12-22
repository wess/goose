# Nimp tutorial

[Nimp](https://github.com/wess/nimp) is an npm-compatible package manager for
Node.js built with Goose. Its native launcher links `libgoose.a` for command
dispatch and YAML tasks. A pinned npm engine in Node.js handles
`package.json`, `package-lock.json`, registry access, and installation.

You'll set up a two-package workspace, install a real dependency, and run
tests in dependency order. Then you'll build the native launcher from its
source and add a command of your own.

1. [Install Nimp](#install-nimp) and verify the launcher.
2. [Build a Node workspace](workspace.md) and run a frozen install and a Goose task.
3. [Build and extend Nimp](build.md) from source, then package your changes.

## Install Nimp

You need Node.js 20.17 or later in the 20.x line, or Node.js 22.9 and newer.
Install Nimp 0.1.0 from npm with `npm install --global @wesscope/nimp@0.1.0`,
or follow the offline installation below. Download `nimp-0.1.0.tgz` from the
[GitHub release](https://github.com/wess/nimp/releases/tag/v0.1.0) into your
working directory. The tarball already contains its Node dependencies. See
the [Nimp installation guide](https://wess.io/nimp/docs/start.html) for the
release checksum.

The shell examples below use macOS or Linux syntax. In the directory containing
the tarball, run:

```sh
tar -xzf nimp-0.1.0.tgz
node package/bin/nimp --version
node package/bin/nimp engine
```

The version is `0.1.0`. The macOS and Linux builds report
`"launcher":"libgoose"` and `"npm":"11.19.1"` in the engine output.
The Windows artifact runs the same npm-compatible engine directly in Node.js.

For the rest of the tutorial, install the CLI from the local archive into
your user prefix. The installation uses the dependencies bundled with the
archive.

```sh
node package/bin/nimp install --global --offline --ignore-scripts --prefix "$HOME/.local" ./nimp-0.1.0.tgz
export PATH="$HOME/.local/bin:$PATH"
nimp --version
```

On Windows, extract the tarball and run
`node package/bin/nimp install --global --offline --ignore-scripts ./nimp-0.1.0.tgz`
to use your usual Node.js global prefix. Follow the workspace tutorial with
the installed `nimp` command. The native Goose task and C build steps are
for macOS and Linux.

Next, [build a workspace with Nimp](workspace.md).
