# Build

English · [Русский](../../ru/getting-started/build.md)

Start with [prerequisites](prerequisites.md). On Windows, use an *x64 Native Tools* prompt.

<!-- container: build -->
```sh
git clone https://github.com/n0sfer666/like-nes.git
cd like-nes
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

The first configure downloads pinned dependencies and needs network access. Later builds reuse them.

## Options

| Option | Default | Effect |
|---|---|---|
| `PLUGIN_UI` | `ON` | Builds the editor shell. `OFF` configures a headless tree. |
| `AUDIO_MINIAUDIO` | `ON` | Enables the audio backend; `OFF` leaves a silent device. |
| `PLUGIN_WASM` | `ON` | Enables the WebAssembly plugin host; requires the wasmtime C API in `deps/`. |
| `IDE_POC` | `ON` | Builds editor foundation checks, including scene document round-trip and undo. |
| `LINUX_WAYLAND` | `OFF` | Selects native Wayland on Linux instead of X11/XWayland. |

A build directory remembers its options. Reconfigure it or use a separate directory to change them.

## Build check

```sh
bash scripts/build_check.sh
```

This gate builds with warnings treated as errors and checks the build log for toolchain warnings.

## Next

[First run](first-run.md) — open the editor and run its build-loop check.
