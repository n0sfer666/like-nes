# Замер на Intel UHD 620: что сделать

Нужно узнать, держит ли движок 60 кадров в секунду в 1920×1080 на слабой видеокарте. Программа `render_load` рисует тяжёлую
сцену и печатает, сколько времени заняла каждая часть кадра. Играть и настраивать ничего не надо: запустить и прислать текст.

Один и тот же замер делается дважды: в Nobara и в Windows. Общее описание — `docs/owner-verification.md`, раздел 42.

## Перед запуском

1. Подключите ноутбук к зарядке и в настройках питания выберите режим высокой производительности.
2. Закройте браузер, видео и всё, что рисует на экране.
3. Если подключён внешний монитор, отключите его.

## Nobara

Откройте терминал в папке движка. Если папки ещё нет:

```
git clone https://github.com/n0sfer666/like-nes
cd like-nes
```

Если на этой машине движок ещё не собирали, поставьте пакеты строкой для Fedora из
[системных требований](ru/getting-started/prerequisites.md).

**1. Соберите программу.** Первый раз дольше: скачиваются зависимости. Команда `bash` нужна, если у вас Nushell.

```
bash
git switch dev
git pull
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --target render_load
```

**2. Замерьте Intel.** Запускайте по одной команде и не трогайте ноутбук, пока она работает. Третья откроет окно
на 30–40 секунд: не сворачивайте и не закрывайте его.

```
git log -1 --oneline | tee build/uhd-linux.txt
./build/render_load --backend vulkan --adapter UHD --overdraw-map build/overdraw-linux.png 2>&1 | tee -a build/uhd-linux.txt
./build/render_load --backend vulkan --adapter UHD 2>&1 | tee -a build/uhd-linux.txt
./build/render_load --backend vulkan --adapter UHD --window 2>&1 | tee -a build/uhd-linux.txt
```

**3. Замерьте NVIDIA, для сравнения.** В зачёт идёт только Intel. Если программа не найдёт карту, пропустите этот шаг.

```
./build/render_load --backend vulkan --adapter MX150 2>&1 | tee build/mx150-linux.txt
```

## Windows

Откройте обычную командную строку (`cmd`) в папке движка. Если папки ещё нет, склонируйте её теми же двумя командами, что
и для Nobara. Если движок на этой машине ещё не собирали, выполните `scripts\win-dev.bat setup` и откройте новое окно `cmd`.

**1. Соберите программу.** После третьей команды появится строка `x64 developer environment is live`: остальное
вводите в этом же окне.

```
git switch dev
git pull
scripts\win-dev.bat shell
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --target render_load
```

**2. Замерьте Intel.** Здесь шесть запусков: три через Vulkan и три через DirectX 12. Текст уходит сразу в файл, поэтому
на экране будет пусто. Дождитесь, пока снова появится приглашение ввода.

```
git log -1 --oneline > build\uhd-windows.txt
build\render_load.exe --backend vulkan --adapter UHD --overdraw-map build\overdraw-windows.png >> build\uhd-windows.txt 2>&1
build\render_load.exe --backend vulkan --adapter UHD >> build\uhd-windows.txt 2>&1
build\render_load.exe --backend vulkan --adapter UHD --window >> build\uhd-windows.txt 2>&1
build\render_load.exe --backend dx12 --adapter UHD --overdraw-map build\overdraw-windows-dx12.png >> build\uhd-windows.txt 2>&1
build\render_load.exe --backend dx12 --adapter UHD >> build\uhd-windows.txt 2>&1
build\render_load.exe --backend dx12 --adapter UHD --window >> build\uhd-windows.txt 2>&1
type build\uhd-windows.txt
```

**3. Замерьте NVIDIA, для сравнения.**

```
build\render_load.exe --backend vulkan --adapter MX150 > build\mx150-windows.txt 2>&1
build\render_load.exe --backend dx12 --adapter MX150 >> build\mx150-windows.txt 2>&1
type build\mx150-windows.txt
```

## Что должно получиться

| Строка в отчёте | Что проверить |
|---|---|
| `[load] adapter: …` | в файлах `uhd-…` здесь `UHD Graphics 620`. Если другая карта, замер не засчитывается |
| `target 16.6 ms at p99: met` | цель достигнута |
| `target 16.6 ms at p99: missed` | цель не достигнута. Это тоже результат, переделывать не нужно |
| `window: … missed 60 Hz …` | сколько кадров опоздало, пока было открыто окно |

Глазами проверьте одно: дёргается ли картинка в открытом окне. Запишите ответ для Nobara и для Windows.

## Когда повторить

В конце отчёта есть пять строк с ценами: `… from A to B, line fit off by N%`. Запустите вторую команду из шага 2 ещё раз,
если хотя бы в одной строке `B` больше `A` в полтора раза или `N` больше 20. Видеокарта меняла частоту, и цена неточная.
Первый результат не удаляйте: нужны оба.

## Если что-то не так

- **`no adapter matches "UHD"`** или **`more than one adapter matches "UHD"`** — ниже программа перечислит карты, которые
  видит. Пришлите этот список.
- **`GPU time: not supported`** или **`the GPU clock is not steady`** — повторять не нужно, пришлите как есть.
- **Не собирается** — пришлите последние 30 строк вывода.

## Что прислать

1. Из папки `build`: `uhd-linux.txt`, `uhd-windows.txt`, `mx150-linux.txt`, `mx150-windows.txt`.
2. Оттуда же три картинки `overdraw-….png`.
3. Дёргалась ли картинка в окне: отдельно в Nobara, отдельно в Windows.
