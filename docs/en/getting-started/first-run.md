# First run

English · [Русский](../../ru/getting-started/first-run.md)

You have [built the tree](build.md). The repository provides an editor and engine checks; it does
not provide a sample game target.

## Open the editor

<!-- container: run -->
```sh
./build/editor_shell          # Windows: build\editor_shell.exe
```

The target exists when `PLUGIN_UI` is enabled (the default). A headless configure does not create
it.

## Run the editor checks

<!-- container: check ide-build-loop: PASS -->
```sh
./build/build_loop_test       # Windows: build\build_loop_test.exe
```

The check writes and builds a small source file, then reloads it in the editor host. It prints
`ide-build-loop: PASS` when the edit reaches the loaded module without restarting the host. For the
compiler-warning gate, run `bash scripts/build_check.sh` as described in [Build](build.md).

## Next

- [Documentation index](../index.md)
- [SDK setup and your game](../guide/sdk-and-your-game.md)
