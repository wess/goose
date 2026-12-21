# Build your own package manager

The `goose` CLI manages packages for C. Libgoose lets you build a CLI for your
own kind of package. Try templates, shader packs, or treasure maps with a
release process that has gotten slightly out of hand.

This example builds `nest`, a package manager for reusable templates. Its
`build` command resolves dependencies and writes their locations to a catalog.
Libgoose handles the manifest, Git and local paths, pinned Git revisions, named
tasks, and command dispatch. The catalog is the only build logic you need to
write.

## Write the CLI

Install Goose with headers and `libgoose.a` from a release archive, asdf,
Homebrew, or `make install`. Save this as `nest.c`.

```c
#include <goose/goose.h>
#include <stdio.h>

static int catalog(const Config *cfg, int release, const char *build_dir,
                   const char *pkg_dir, const char *config_file, void *userdata) {
    (void)release;
    (void)config_file;
    (void)userdata;

    if (fs_mkdir(build_dir) != 0)
        return 1;

    char path[MAX_PATH_LEN];
    int length = snprintf(path, sizeof(path), "%s/catalog.tsv", build_dir);
    if (length < 0 || (size_t)length >= sizeof(path))
        return 1;

    FILE *file = fopen(path, "w");
    if (!file) {
        perror(path);
        return 1;
    }

    for (int i = 0; i < cfg->dep_count; i++) {
        char directory[MAX_PATH_LEN];
        build_dep_base(&cfg->deps[i], pkg_dir, directory, sizeof(directory));
        fprintf(file, "%s\t%s\n", cfg->deps[i].name, directory);
    }
    int failed = ferror(file);
    return fclose(file) != 0 || failed;
}

int main(int argc, char **argv) {
    GooseFramework fw = {0};
    goose_framework_set_tool_name(&fw, "nest");
    goose_framework_set_tool_version(&fw, "0.1.0");
    goose_framework_set_tool_description(&fw, "A package manager for templates");
    goose_framework_set_config_file(&fw, "nest.yaml");
    goose_framework_set_lock_file(&fw, "nest.lock");
    goose_framework_set_pkg_dir(&fw, "packages");
    goose_framework_set_build_dir(&fw, "build");
    goose_framework_on_build(&fw, catalog);
    return goose_main(&fw, argc, argv);
}
```

Set `prefix` to the directory where Goose is installed. With asdf, use
`prefix="$(asdf where goose)"`.

```sh
prefix=/usr/local
cc -std=c11 -Wall -Wextra -I"$prefix/include" nest.c \
  "$prefix/lib/libgoose.a" -o nest
```

## Catalog a template pack

Run these commands in the directory containing `nest`.

```sh
mkdir -p packs/cover
printf '# Cover page\n' > packs/cover/cover.md
```

Save this as `nest.yaml`.

```yaml
project:
  name: "fieldguide"
  version: "0.1.0"

dependencies:
  cover:
    path: "packs/cover"

tasks:
  list: "cat build/catalog.tsv"
```

```sh
./nest build
./nest task list
```

The catalog contains `cover` and its local path, `packs/cover`. A dependency
with `git:` points to its fetched directory under `packages/`, with its Git
revision tracked in `nest.lock`. The same build callback can handle both.

To take the example further, give `build` a real output format or register an
install callback that copies the catalog and templates into an application.
See the [callback reference](framework.md) and [API reference](api.md).

For a larger project, follow the [Nimp tutorial](nimp/index.md). Nimp uses the
same framework for its native launcher and delegates npm-compatible package
commands to a Node.js engine.
