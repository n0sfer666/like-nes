# like-nes

English · [Русский](README.ru.md)

A C++20 2D game engine and SDK. It provides deterministic simulation, rendering through WebGPU,
asset baking, input, physics, tilemaps, animation, audio, and an editor shell. A game supplies its
own art, rules, and application entry point.

## Status

**In development; no release yet.** The SDK package is `0.2.0-dev` (CMake package version `0.2`).
Its public API can change before the first tagged release. The repository builds the editor and
engine checks; it does not ship a current sample game.

## Quick start

```sh
git clone https://github.com/n0sfer666/like-nes.git
cd like-nes
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/editor_shell          # Windows: build\editor_shell.exe
```

On Windows, run this from an *x64 Native Tools Command Prompt for VS*. See
[prerequisites](docs/en/getting-started/prerequisites.md), [build](docs/en/getting-started/build.md),
and [first run](docs/en/getting-started/first-run.md).

## Documentation

- [Documentation index](docs/en/index.md)
- [SDK setup and CMake integration](docs/en/guide/sdk-and-your-game.md)
- [Contributing](CONTRIBUTING.md)

Design notes are in [`.context/`](.context/); they are development material, not required reading.

## License

Dual-licensed under **MIT OR Apache-2.0**, at your option:
[`LICENSE-MIT`](LICENSE-MIT), [`LICENSE-APACHE`](LICENSE-APACHE), summary in [`LICENSE`](LICENSE).

Third-party libraries retain their own licenses. See [`THIRD-PARTY.md`](THIRD-PARTY.md) and the
`THIRD-PARTY-NOTICES*.txt` files for notices to ship with a binary.
