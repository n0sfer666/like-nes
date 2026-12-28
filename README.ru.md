<!-- en-sha256: 1a009750883985a4f8de50aeac0ceaaf6d42cfe962805332dcc7cba8b3ebff6b -->

# like-nes

[English](README.md) · Русский

Движок и SDK для 2D-игр на C++20. Включает детерминированную симуляцию, рендеринг через WebGPU,
бейкер ассетов, ввод, физику, тайловые карты, анимацию, звук и оболочку редактора. Игра сама задаёт
графику, правила и точку входа приложения.

## Статус

**Разработка продолжается; релиза пока нет.** Пакет SDK имеет версию `0.2.0-dev` (версия пакета
CMake — `0.2`). До первого тега публичный API может меняться. Репозиторий собирает редактор и
проверки движка; актуальной игры-образца в нём нет.

## Быстрый старт

```sh
git clone https://github.com/n0sfer666/like-nes.git
cd like-nes
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/editor_shell          # Windows: build\editor_shell.exe
```

В Windows запускайте команды из *x64 Native Tools Command Prompt for VS*. См. [требования](docs/ru/getting-started/prerequisites.md),
[сборку](docs/ru/getting-started/build.md) и [первый запуск](docs/ru/getting-started/first-run.md).

## Документация

- [Указатель документации](docs/ru/index.md)
- [Установка SDK и интеграция с CMake](docs/ru/guide/sdk-and-your-game.md)
- [Участие в проекте](CONTRIBUTING.md)

Рабочие заметки находятся в [`.context/`](.context/); для использования проекта читать их не нужно.

## Лицензия

Двойная лицензия **MIT OR Apache-2.0** на ваш выбор: [`LICENSE-MIT`](LICENSE-MIT),
[`LICENSE-APACHE`](LICENSE-APACHE), сводка в [`LICENSE`](LICENSE).

У сторонних библиотек свои лицензии. См. [`THIRD-PARTY.md`](THIRD-PARTY.md) и файлы
`THIRD-PARTY-NOTICES*.txt` с уведомлениями для поставки.
