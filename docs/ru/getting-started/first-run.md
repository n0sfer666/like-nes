<!-- en-sha256: 3bd5783a6cac47915b43359a5545889d4bed953ca106e1fbee5fe95042db5f35 -->

# Первый запуск

[English](../../en/getting-started/first-run.md) · Русский

Вы уже [собрали дерево](build.md). В репозитории есть редактор и проверки движка; цели с игрой-образцом
нет.

## Откройте редактор

<!-- container: run -->
```sh
./build/editor_shell          # Windows: build\editor_shell.exe
```

Цель появляется при включённом `PLUGIN_UI` (по умолчанию). Конфигурация без интерфейса её не создаёт.

## Запустите проверку редактора

<!-- container: check ide-build-loop: PASS -->
```sh
./build/build_loop_test       # Windows: build\build_loop_test.exe
```

Проверка создаёт и собирает небольшой исходный файл, затем перезагружает его в хосте редактора.
`ide-build-loop: PASS` означает, что изменение попало в загруженный модуль без перезапуска хоста.
Для проверки предупреждений компилятора выполните `bash scripts/build_check.sh`, как описано в
[сборке](build.md).

## Дальше

- [Указатель документации](../index.md)
- [Установка SDK и своя игра](../guide/sdk-and-your-game.md)
