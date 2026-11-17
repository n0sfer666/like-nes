# Проверка игрового потребителя SDK

Pilot из `games/pilot` конфигурируется отдельным CMake-проектом с установленными
компонентами `sdk` и `local_lobby`. Игра и её пекарь используют установленный
SDK с модулем В3. Скрипт проверяет новый префикс, сборку игры, детерминированный
бейк, перенос комплекта запуска, повторы бот-прогона и правки в живом процессе.

Из корня репозитория, Nushell:

```nu
let engine = '/absolute/path/to/engine-build'
^python3 scripts/check_pilot_sdk.py --engine-build $engine
```

Для отдельного ручного запуска используйте установленный префикс:

```nu
let sdk = '/absolute/path/to/installed/sdk'
let out = '/absolute/path/to/pilot-build'
^cmake -S games/pilot -B $out -G Ninja -DCMAKE_BUILD_TYPE=Release $"-DCMAKE_PREFIX_PATH=($sdk)"
^cmake --build $out
^($out | path join 'game_pilot') --headless --bot --frames 600
^($out | path join 'game_pilot') --scenario grab
^($out | path join 'game_pilot') --tuning-dir games/pilot/tuning
```

На Windows файл называется `game_pilot.exe`. `pilot.bundle` и `library.bundle`
размещаются рядом с программой. В режиме тюнинга сначала действуют запечённые
значения. Корректная правка вступает в силу на границе тика, ошибочная оставляет
последний применённый набор. F5 перезапускает волну с текущими значениями.

Матрица CI проверяет одни и те же хеши из `games/pilot/golden.txt` на macOS,
Linux и Windows. Ручная приёмка — [§41](../../docs/owner-verification.md#41-gate-2-of-29--pilot-scaffold-on-a-keyboard-and-pad).
[SDK 0.1](https://github.com/n0sfer666/like-nes/blob/865d83f28758c5c25154740f98ac6dc066bdc40c/.context/gates/sdk-game.md)
хранит прежние процедуры для Neon Rumble и игровых стендов.
