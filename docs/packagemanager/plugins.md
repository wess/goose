# Source transforms

Goose runs a shell command from the project directory once per matching file.
The command can be a script, a binary, or an interpreter with arguments.
Goose appends the source path as the final argument. The command writes C to
standard output and diagnostics to standard error. A nonzero exit status stops
the build.

## Configure a plugin

Omit the extension to transform ordinary `.c` files.

```yaml
plugins:
  pipes:
    command: "python3 tools/cpipe.py"
```

Set `ext` to opt in by file extension. With this configuration, `main.cp`
uses the pipes plugin and ordinary `.c` files compile directly.

```yaml
plugins:
  pipes:
    ext: ".cp"
    command: "python3 tools/cpipe.py"
```

| Field | Default | Description |
|-------|---------|-------------|
| `ext` | `.c` | Input suffix, including the leading dot |
| `command` | Required | Shell command followed by the input path |

For example, `flex -t` writes the generated lexer to standard output.

```yaml
plugins:
  lex:
    ext: ".l"
    command: "flex -t"
```

## How Goose builds transformed sources

`goose build`, `run`, `test`, and `install` transform matching files in the
current project. Workspace builds apply each member's own configuration.
`goose test` also transforms matching files under `tests/`. Plugins apply to
the project being built, so packages consumed as dependencies should ship
compiler-ready C sources.

Goose respects `build.sources` when picking ordinary C inputs. It also
discovers custom plugin extensions recursively under `build.src_dir` (`src/`
by default). If several plugins match one file, the commands run in manifest
order and each successive command receives the previous command's C output.

Goose compiles each generated C file in place of its original input and keeps
the original source directory in the quoted-header search path. Generated
sources are available under `build/gen/` and regenerated for each build.
Goose stops before compilation if a transform fails. `goose clean` removes
the generated files along with other build outputs.

If you used plugins with Goose 0.2.0, keep the extension in your configuration
to retain the same inputs. Goose 0.3.0 organizes generated files by their input
paths, so tools that read the old flat `build/gen/` layout need to follow the
new paths.

## Try C pipes

The [pipes example](../../examples/pipes/) uses Python 3 for the plugin and a C
compiler for the application. Build Goose from this checkout with
`./scripts/build`. Then run the example from the repository root.

```sh
cd examples/pipes
../../build/debug/goose run
../../build/debug/goose test
cat build/gen/project/c/src/main.c
```

The program reads `port.txt`, parses the number, and validates its range. It
prints `port=8080`.

```c
int port = read_setting(path, setting, sizeof(setting))
    |> parse_port()
    |> validate_port(1024, 65535);
```

Each stage passes the previous result as the first argument of a named
function call. The example plugin lowers the expression to ordinary C.

```c
int port = validate_port(parse_port(read_setting(path, setting, sizeof(setting))),
                         1024, 65535);
```

The example accepts named function calls as pipe stages in C expressions
outside preprocessor directives. Wrap a pipeline in parentheses when using its
result with a following arithmetic or comparison operator.
