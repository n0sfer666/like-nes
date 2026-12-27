<!-- en-sha256: 2957b328a26724478c62360ffbca40c640edec9b9516785f2a775166fad72439 -->

# SDK и своя игра

[English](../../en/guide/sdk-and-your-game.md) · Русский

Игра — отдельный CMake-проект, который линкуется с установленным like-nes SDK. Сначала
соберите движок на машине сборки. Штамп SDK — `0.2.0-dev`, версия пакета CMake — `0.2.0`.

## Установка SDK в префикс

Выполните команды в рабочей копии движка после установки
[зависимостей](../getting-started/prerequisites.md). Вместо `/absolute/path/to/sdk`
подставьте пустой каталог.

```sh
cmake -S . -B build-sdk-release -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build-sdk-release --target like_nes_sdk
cmake --install build-sdk-release --config Release --component sdk --prefix /absolute/path/to/sdk
```

Release устанавливает публичные заголовки, статические библиотеки, пакет CMake,
рантайм WebGPU, десктопный `assetc` и библиотеку материалов и света
`share/like-nes/library.bundle`. В отдельной сборке с `-DCMAKE_BUILD_TYPE=Debug`
соберите ту же цель и установите `--config Debug --component sdk` в тот же префикс.
Используйте одинаковые опции возможностей в обеих сборках.

В проекте игры вызовите `find_package(like-nes 0.2 CONFIG REQUIRED)` и подключите
`like-nes::engine`. Для десктопного окна и нативного ввода добавьте `like-nes::window`,
для базовых сетевых функций — `like-nes::net_core`. После создания десктопной цели
вызовите `like_nes_add_game(target)`. Функция кладёт рантайм WebGPU рядом с программой
и согласует рантайм MSVC с SDK.

[Минимальный потребитель](../../examples/sdk/) использует установленные файлы.

```sh
cmake -S docs/examples/sdk -B build-sdk-consumer -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=/absolute/path/to/sdk
cmake --build build-sdk-consumer
./build-sdk-consumer/sdk_consumer
```

На Windows настройка и сборка выполняются из среды x64 Visual Studio. Запускайте
`sdk_consumer.exe`.

## Дополнительные компоненты Lobby

Соберите целевой Lobby одноимённой целью `local_lobby` или `net_lobby`. Установите его
соответствующим `--component` в префикс SDK. Если в префиксе есть Release и Debug,
установите оба архива компонента. Потребитель запрашивает его через
`find_package(like-nes 0.2 CONFIG REQUIRED COMPONENTS local_lobby)` и линкует
`like-nes::local_lobby`. Для сетевого компонента укажите `net_lobby` в обоих местах.
Минимальный потребитель принимает `-DLIKE_NES_COMPONENT=local_lobby` или `net_lobby`.

[Локальный Lobby](hotseat.md) принимает явные назначения устройств и сообщает о событиях.
Сетевой согласует сессию. Настройки игры и правила их совместимости задаёт игра.
Базовые примитивы ввода и сети доступны из основного пакета.

## Мобильный префикс

Сначала установите десктопный SDK **той же версии и ревизии Git**. Укажите его абсолютный
путь при настройке мобильного SDK через `-DLIKE_NES_HOST_PREFIX=/absolute/path/to/sdk`.
В мобильную сборку копируется проверенный `library.bundle`. Для каждой цели нужен
свой префикс.

Для iOS Simulator укажите `-DCMAKE_SYSTEM_NAME=iOS -DCMAKE_OSX_SYSROOT=iphonesimulator
-DCMAKE_OSX_ARCHITECTURES=arm64 -DCMAKE_OSX_DEPLOYMENT_TARGET=17.0`. Для устройства укажите
`-DCMAKE_OSX_SYSROOT=iphoneos`. Для Android задайте `CMAKE_TOOLCHAIN_FILE` из файла NDK
`build/cmake/android.toolchain.cmake`, `-DANDROID_ABI=arm64-v8a` или `x86_64` и
`-DANDROID_PLATFORM=android-29`. Соберите `like_nes_sdk` и установите `--component sdk`
для выбранной цели.

Настройте игру с теми же параметрами цели и укажите
`-Dlike-nes_DIR=/absolute/mobile/prefix/lib/cmake/like-nes`. Для бейка передайте также
десктопный префикс в `LIKE_NES_HOST_PREFIX`. Функция пакета `like_nes_mobile_app`
создаёт платформенную цель. Игра определяет `mobile::make_game()` и реализует `mobile::Game`.

## Бейк бандлов

SDK собирает `library.bundle`. Игра задаёт свой манифест и собирает свой бандл:

```sh
/absolute/path/to/sdk/bin/assetc --manifest game.manifest game.bundle
```

Пути в манифесте относительны к нему. `like_nes_bake(target MANIFEST game.manifest OUT game.bundle)`
добавляет бейк в граф CMake, отслеживает исходники и кладёт оба бандла с целевой программой.
На мобильных сборках используется десктопный инструмент, а бандлы упаковываются в `assets/`.

У эффектов спрайтов своя функция, `like_nes_bake_materials`: см. [Материалы и свои
эффекты](materials.md).

Для своих видов записей соберите десктопный инструмент с установленным SDK. Подключите
`assetc_manifest_mode.hpp` и передайте таблицу видов в `asset::manifest::run_manifest`.
Свяжите `like-nes::assetc_core` и `like-nes::engine`. Цель движка предоставляет каталоги
заголовков и параметры C++20. Примените `like_nes_add_game` к инструменту для настройки рантайма.

В той же десктопной сборке передайте имя цели в `TOOL`. При кросс-сборке соберите инструмент
на хосте с префиксом той же сборки. Для цели `game_assetc` сгенерируйте файл штампа пакета
вызовом `file(GENERATE OUTPUT "$<TARGET_FILE:game_assetc>.like-nes-build" CONTENT "${_ln_build}\n")`.
Передайте абсолютный путь к этому бинарнику в `TOOL`.

При переходе с секций клипов или карт v1 пересоберите бандл из исходников. Подробности в
руководствах [об анимациях Aseprite](aseprite-animations.md), [уровнях Tiled](tiled-levels.md)
и [проверке состава SDK](../../../.context/gates/sdk-composition.md).

## Файлы тюнинга

Используйте один файл `.tune` на тему. Игра задаёт список обязательных ключей
для каждой темы. Комментарий начинается с `#` на отдельной строке.

```text
# Движение
walk_speed | 2.5 | 0..8 step 0.5 | Скорость на земле
jump_speed | 8.5 | 0..16 step 0.5 | Начальная скорость прыжка
```

Ключ начинается со строчной ASCII-буквы и может содержать цифры и подчёркивания.
Каждый обязательный ключ встречается один раз. Описание идёт до конца строки,
символы `|` и `#` в нём запрещены. Значение, границы и шаг — десятичные числа
Q16.16. Шаг положительный, значение попадает в диапазон и на сетку с началом
в минимуме. На тему допускается до 4096 ключей и 1 МиБ исходного текста.

Зарегистрируйте вид `.tune` в десктопном пекаре игры. Вызовите
`asset::manifest::bake_tune` из `assetc_tune.hpp` со схемой для логического
имени ассета. При запуске передайте ту же схему в `framework::tune::open`
из `tune.hpp`, чтобы проверить и прочитать версионированную секцию.

Для живого тюнинга запустите `framework::tune::Reload` из `tune_reload.hpp`
и вызывайте `poll_at_tick` на границе тика. При перезагрузке проверяются все
настроенные файлы. Ошибка оставляет последний применённый набор значений.
В обычном режиме загружайте запечённые значения. В режиме тюнинга игра
отключает сеть и запись реплея.

Редактор может вызывать `save_value`, когда он единственный писатель файла.
Функция проверяет новое значение и атомарно заменяет файл, сохраняя байты
вокруг значения.
