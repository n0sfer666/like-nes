# Мобильный экран и тач #26 В2г

> **Больше не нужно (2026-12-28).** Тесты `rumble_*` и `check_sdk_game.sh` удалены вместе с игрой. Живы `touch_verdict.py`
> и пробы тача оболочек. Ниже — история.

Из корня, после сборки:

```
cmake --build build --target rumble_touch_test rumble_touch_quads_test rumble_overlay_gpu_test
./build/rumble_touch_test
./build/rumble_touch_quads_test
./build/rumble_overlay_gpu_test
bash scripts/check_sdk_game.sh
```

- `rumble_touch_test` — настоящие controls/touch.txt, TouchSource, ActionMap, Lobby и command_of.
  Пять кнопок, DZ.3/порог.75/K3, Lost до Free, один экран на место, safe-only cancel. Тест в
  Release/Debug/ASan CI; шесть production-мутантов проверены локально при реализации.
- `rumble_touch_quads_test` — пять кругов внутри hit-областей,22 глифа подписей, плавающий стик,
  held/cancel, точки×плотность1/2.75/3, видимость при любом новом паде/касании/владении местом.
  Без GPU, в Release/Debug/ASan CI.
- `rumble_overlay_gpu_test` — реальные пиксели через QuadRenderer/submit_quads/readback. Красная
  сцена ограничена показанным viewport, зелёный UI — поверх полос. В каждом прогоне также два
  неправильных clip-фикстуры: узкий UI и сцена на весь экран обязаны отличаться. Отдельный
  обязательный шаг CI трёх ОС, без continue-on-error. Два production clip-мутанта проверены
  локально, оба отвергнуты.
- `sdk_game_mobile_cpu.sh` внутри sdk-game — настоящий MobileRumble и общие sources.cmake,
  engine из desktop prefix, переносимый mobile::Game из дерева, мок только mobile_host.
  Поверхность не подключается, GPU не инициализируется. Семь сценариев: demo480=desktop,
  idle/move/cancel с разными sim-hash, rotate=suspend=cancel, поздний вход Joining61/Present62. Проверяются реальные
  pointer/scale/cancel и NaN до fix32. Скрипт поверх тача, потерянный pointer, demo off-by-one
  и пропуск позднего входа при сохранении ownership локальными production-мутантами не проходят. Строгая сборка; скрипт использует native-пути
  на Windows. UIKit/JNI и GPU этим не проверяются.
- Пакеты installed SDK дополнительно проверяют compiled Android theme/manifest и iOS plist;
  JNI mock26 исключений и сломанный NewStringUTF — в удалённом гейте `sdk-game`.

Результат 2026-11-02: CPU Release/Debug и полный инструментированный ASan+UBSan граф PASS;
GPU PASS в локальном Linux-контейнере на Vulkan/llvmpipe LLVM19, GCC14.2,6 production cpp + test
и обычная pinned wgpu-native библиотека. Это не полный Linux game/CI и не аппаратный GPU.
На Mac native WebGPU не находит адаптер, CoreSimulatorService не отвечает, Android AVD падает
до приложения (SIGILL init_cache_info, GUI Qt processor/neon), в том числе вне sandbox.
Ни живой тач, ни повороты на телефоне не засчитаны; долг — `~/wiki/dev-log/like-nes/checks/26.md`.
В2д: `python3 scripts/touch_verdict.py --selftest` проверяет общий вердикт без платформенных
зависимостей (CI трёх ОС, preflight). Восемь корректных историй,29 сломанных,6 неверных раскладок
и2 CLI-политики:
нонс, обе landscape-ориентации1/3 и смена выреза, раздельные safe-эпохи, реальные Down/Up и
владельцы, движение ручки источника и независимое отпускание огня в одной lifetime-паре,
геометрия из touch.txt. iOS допускает симметричную ненулевую safe area UIKit; Android cutout
overlay обязан менять сторону. Шесть сломанных реализаций правил отвергнуты самопроверкой.
Совпадение id32 информационное; общий удерживаемый native id — ошибка. iOS-обёртка вызывает
тот же модуль с раскладкой шутера; XCTest читает её оригинал как ресурс и снимает4 кадра.
Android-сценарий двух пальцев реализован в [android-emu](android-emu.md): task-owned AVD,
protocol B, оба landscape, Vulkan/SwiftShader, PID/foreground/кадры, CI Linux/KVM. Его pure
контроли и raw→настоящий MobileRumble CPU PASS; живой запуск требует avdmanager и рабочего AVD.

Физическая В2е — [гейт владельца§38](../../docs/owner-verification.md#38-gate-2-of-26--the-touch-layout-on-a-phone),
[сценарий en/ru](../../docs/ru/guide/mobile-touch.md). Команды запуска для Nushell проверены с
fake adb: явный serial, уникальный nonce, новый процесс без demo и запись лога. Реальные
телефоны в adb отсутствуют; удобство/прохождение уровня1 не проверены. Решение владельца
2026-11-02: ближайшая приёмка перед В3 — живое движение и атака в эмуляторе от виртуальных
контролов без demo. Физическая эргономика остаётся отдельным долгом§38, CPU этот критерий не заменяет.

Дополнение приёмки в эмуляторе: probe MobileRumble называет фактические tick/demo/player
position/pose/jab_tick. Android-сценарий сначала присоединяет P1 отдельным A; CPU-декодер
шагает игру по sleep. Игровой вердикт требует движение после Move и новую атаку после A Down.
2026-11-02 через GUI Device Hub удалось загрузить iOS27 simulator, установить свежий пакет
Neon Rumble, получить настоящую сцену и присоединить P1 тапом PUNCH. CLI CoreSimulatorService
по-прежнему недоступен. После ручных мышиных жестов в симуляторе владелец подтвердил:
«Персонаж двигается и атакует». Ближайший критерий перед В3 закрыт проверкой владельца;
полный автогейт двух пальцев/ориентаций и физическая эргономика остаются долгом.
Настройки защиты/блокировки не менялись.
