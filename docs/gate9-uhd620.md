# Замер на Intel UHD 620: что сделать

Нужно узнать, держит ли движок 60 кадров в секунду в 1920×1080 на слабой видеокарте. Программа `render_load` сама рисует всё,
что нужно проверить, и печатает, сколько времени это заняло. Играть и настраивать ничего не надо: запустить и прислать текст.

За один запуск она меряет:

- **сцену без фигур** — фон из 10 слоёв, 1500 спрайтов, 5 источников света, 2 размытия;
- **ту же сцену с фигурами** — добавлены 300 лент, 300 полей (круги, кольца, скруглённые прямоугольники) и 500 сеток.
  У половины фигур включён эффект игры;
- **цену каждого вида по отдельности** — например, сколько стоит тысяча лент с эффектом и без него;
- **загрузку эффектов** — сколько миллисекунд игра ждёт, пока видеокарта подготовит первый эффект и каждый следующий.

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

**2. Замерьте Intel.** Запускайте по одной команде и не трогайте ноутбук, пока она работает. Первые две на слабой карте
могут идти несколько минут, это нормально. Третья откроет окно со сценой с фигурами: обычно на 30–40 секунд, на слабой
карте до двух минут. Не сворачивайте и не закрывайте его, оно закроется само.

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
на экране будет пусто. Один запуск может идти несколько минут. Дождитесь, пока снова появится приглашение ввода.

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
| `[load] shapes: 300 ribbons …` | строка есть. Если её нет, собрана старая версия: повторите `git pull` и сборку |
| `target 16.6 ms at p99, scene without shapes: …` | `met` — цель достигнута, `missed` — нет |
| `target 16.6 ms at p99, scene with shapes: …` | то же самое для сцены с лентами, полями и сетками |
| `price list, …` | ниже пять строк с ценами частей сцены |
| `the first effect of the run …` | одна строка с миллисекундами. Важнее всего она в самом первом запуске: потом видеокарта берёт готовое из своего кэша |
| `price list of shapes, …` | ниже шесть строк: ленты, поля и сетки, без эффекта и с эффектом |
| `loading effects of a game …` | ниже четыре строки с миллисекундами. Порога пока нет, нужны сами числа |
| `window: 1800 frames … missed 60 Hz …` | сколько кадров опоздало, пока было открыто окно. Если кадров меньше 1800, повторите эту команду |

`missed` — тоже результат, переделывать не нужно.

Пока открыто окно, посмотрите на картинку. Запишите ответы отдельно для Nobara, для Windows с Vulkan и для Windows
с DirectX 12 (окно открывается дважды, DirectX 12 второй):

1. Движение плавное или дёргается?
2. Видны ли белые изогнутые ленты, цветные круги, кольца и прямоугольники? На части фигур должны быть полосы: это эффект.
3. Нет ли мусора: мигающих треугольников, разорванных лент, чёрных квадратов вместо фигур?

## Когда повторить

Посмотрите на 11 строк с ценами в двух списках: `… from A to B, line fit off by N%`. Если хотя бы в одной строке
`B` больше `A` в полтора раза или `N` больше 20, видеокарта меняла частоту и цена неточная. Запустите ещё раз ту же команду,
в отчёте которой это случилось. Строка `not measurable` повтора не требует. Первый результат не удаляйте: нужны оба.

## Если что-то не так

- **`no adapter matches "UHD"`** или **`more than one adapter matches "UHD"`** — ниже программа перечислит карты, которые
  видит. Пришлите этот список.
- **`GPU time: not supported`** или **`the GPU clock is not steady`** — повторять не нужно, пришлите как есть.
- **`could not be …`** или **`this card did not accept the effect`** — ошибка движка на этой карте. Остальные команды всё
  равно выполните и пришлите весь текст.
- **Программа упала или зависла** — закройте её и переходите к следующей команде. Всё, что она успела измерить, уже в файле.
- **Не собирается** — пришлите последние 30 строк вывода.

## Что прислать

1. Из папки `build`: `uhd-linux.txt`, `uhd-windows.txt`, `mx150-linux.txt`, `mx150-windows.txt`.
2. Оттуда же три картинки `overdraw-….png`.
3. Ответы на три вопроса про окно. Если увидели мусор, приложите фото экрана.
