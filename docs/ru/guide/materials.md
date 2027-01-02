<!-- en-sha256: fdab1ac797b8d2285cbc552a93e64982a190de052778c9ed78ffa6e3a13ac03a -->

# Материалы и свои эффекты

[English](../../en/guide/materials.md) · Русский

Материал — это эффект для спрайта: вспышка, контур, полосы сканирования. Вершинную стадию,
привязки и кодирование цвета на выходе даёт движок. Игра пишет по одной функции WGSL на эффект и
файл `.mat` с именами и параметрами. Готовый проект лежит в
[docs/examples/sdk/materials](../../examples/sdk/materials/).

## Эффект

<!-- snippet: docs/examples/sdk/materials/game.wgsl#scanlines -->
```wgsl
fn fs_scanlines(s: Sprite) -> vec4f {
    let c = sprite_color(s);
    let light = mix(1.0, aux_at(s).r, s.p0.x);
    return vec4f(c.rgb * light, c.a);
}
```
<!-- /snippet -->

| Имя | Что даёт |
|---|---|
| `sprite_color(s)` | тексель спрайта, умноженный на оттенок квада |
| `sprite_at(s, off)` | тексель на расстоянии `off` текселей, без оттенка; за клеткой спрайта прозрачно |
| `aux_at(s)` | текстура слота 1, тексель в тексель от угла клетки, с повтором |
| `to_linear(rgb)` | цвет, заданный в sRGB, в линейном свете |
| `s.p0`, `s.p1` | восемь значений параметров |
| `s.tint` | оттенок квада как задан: sRGB, не умножен на альфу |

Цвет спрайта приходит линейным и умноженным на альфу, и функция возвращает цвет в том же виде.
`sprite_color` уже учёл оттенок. Цвета в параметрах и `s.tint` заданы в sRGB: переведите их `rgb`
через `to_linear` и умножьте на альфу.

## Файл материалов

<!-- snippet: docs/examples/sdk/materials/game.mat -->
```text
material | scanlines | fs_scanlines | alpha
param | strength | scalar | fraction | 0.5
tex | pattern | scanline_pattern | 1 | data

material | melt | fs_melt | alpha
param | threshold | scalar | fraction | 0
tex | noise | noise_rgba | 1 | data
```
<!-- /snippet -->

`material` задаёт имя материала, его функцию и смешивание: `alpha`, `opaque` или `additive`.
`param` объявляет `color`, `vec4`, `vec2` или `scalar` со значением по умолчанию. Единица — `raw`, `fraction`,
`pixels` или `degrees`. Пиксели здесь — тексели арта, градусы приходят в эффект радианами. Числа
одного значения разделяйте запятыми:

```text
param | edge_color | color | raw | 1, 0.6, 0.2, 1
```

`tex` кладёт текстуру в слот 1.

Параметры заполняют `p0`, затем `p1` в порядке объявления, без выравнивания. Цвет и `vec4`
объявляйте первыми: после скаляра они разойдутся между `p0` и `p1`, и пекарь об этом не сообщит.
После одного цвета первый скаляр — `s.p1.x`, без цвета — `s.p0.x`. Вариант с другими значениями по
умолчанию — это `instance`:

```text
instance | faint_scanlines | scanlines
set | strength | 0.2
```

## Вторая текстура

Эффект читает её через `aux_at`. Свои текстуры игра перечисляет в манифесте:

<!-- snippet: docs/examples/sdk/materials/textures.manifest -->
```text
texture|scanline_pattern|pixel|scanlines.png|data
```
<!-- /snippet -->

Пометка `data` говорит, что в байтах числа, а не цвет. Эффект получает их без изменений. Ставьте
одинаковую пометку в манифесте и в `.mat`: несовпадение — ошибка. Без пометки текстура считается
цветом, и эффект получает её линейной и умноженной на альфу.

Текстура, которой нет в бандле игры, берётся из бандла библиотеки, переданного в `add_materials`.
Если её нет и там, загрузка откажет; пекарь этого не проверяет. Так `melt` получает `noise_rgba`: в
шуме поровну текселей каждого уровня, поэтому порог 0,5 убирает ровно половину спрайта 64×64.

## Бейк

<!-- snippet: docs/examples/sdk/materials/CMakeLists.txt#bake -->
```cmake
like_nes_bake_materials(sdk_materials MATERIALS game.mat EFFECTS game.wgsl
                        OUT game.bundle TEXTURES textures.manifest)
```
<!-- /snippet -->

`TEXTURES` необязателен. Бандл ложится рядом с программой вместе с `library.bundle`, а на мобильных
платформах — в `assets/`. Правка `.mat`, эффектов, манифеста или PNG перепекает его. Имя в `OUT`
должно отличаться от других бандлов этой цели. Ошибка в эффекте указывает строку файла игры:
`game.wgsl:3:13: error: …`.

Без CMake запустите пекарь напрямую:

```sh
/absolute/path/to/sdk/bin/assetc --materials game.mat game.wgsl game.bundle --textures textures.manifest
```

## Загрузка и рисование

Подключите `material_set.hpp` и `quad_batch.hpp`. В библиотеке есть `flash`, `outline` и
`dissolve`, они загружаются вторым набором. `Bundle` здесь отображает файл рядом с программой в
память и открывает его как `asset::BundleView`.

<!-- snippet: docs/examples/sdk/materials/main.cpp#load -->
```cpp
Bundle game;
Bundle library;
if (!game.open("game.bundle") || !library.open("library.bundle")) return false;
render::MaterialSet game_effects;
render::MaterialSet library_effects;
if (!renderer.add_materials(game.view, game_effects, &library.view)) return false;
if (!renderer.add_materials(library.view, library_effects)) return false;
```
<!-- /snippet -->

`add_materials` собирает пайплайны, поэтому вызывайте его при загрузке. Если текстуры нет или её
пометка не совпала, он возвращает `false` и печатает причину. Имена ищите один раз и храните номера:

<!-- snippet: docs/examples/sdk/materials/main.cpp#params -->
```cpp
const std::optional<uint32_t> material = set.find(name);
if (!material) return false;
const std::optional<uint32_t> slot = set.slot(*material, param);
if (!slot) return false;
render::QuadParams values = set.defaults(*material);
values.value[*slot] = value;
```
<!-- /snippet -->

`QuadRun::material` — номер материала, `NO_MATERIAL` рисует простой спрайт. `QuadRun::params` —
номер `QuadParams` первого квада прогона; у каждого квада прогона свой.

<!-- snippet: docs/examples/sdk/materials/main.cpp#draw -->
```cpp
if (!renderer.upload(scene.quads, SIDE * CELLS, SIDE, scene.params)) return false;
const std::vector<uint8_t> pixels = draw_offscreen(gpu, renderer, scene.runs, SIDE * CELLS, SIDE);
```
<!-- /snippet -->

Пример рисует один кадр без окна, читает пиксели и сверяет их с ожидаемыми. В игре передайте прогоны
в `QuadRenderer::draw` внутри своего прохода рендера.

## Фигуры

Тем же эффектом можно красить фигуру: испечённую сетку, живое поле или [ленту](ribbons.md#свой-эффект). Добавьте материалу пятое
поле `shapes`:

```text
material | melt | fs_melt | alpha | shapes
```

Пайплайны для фигур получает только материал с пометкой, `instance` берёт её у своей базы. `opaque`
вместе с `shapes` — ошибка: непрозрачный материал затемнил бы сглаженный край. Фигура с материалом
без пометки пропускается, её считает `unshaded()` рендера.

Сам эффект не меняется. Край фигуры движок сглаживает после эффекта. Что функции дают на фигуре:

| Имя | На фигуре |
|---|---|
| `sprite_color(s)` | краска фигуры в этой точке: цвет, градиент или тексель |
| `sprite_at(s, off)` | краска на расстоянии `off`; за габаритом фигуры прозрачно |
| `s.tint` | белый у цвета и градиента, оттенок у текстуры; на ленте умножен на цвет её профиля |
| `s.cell` | габарит фигуры; у текстуры — её прямоугольник в текселях |
| `aux_at(s)` | вторая текстура, повторяется от угла `s.cell` |
| `s.path` | на ленте — расстояние вдоль пути и от его средней линии, в единицах ленты, у [живой](ribbons.md#живая-лента) — вместе с ушедшей частью; на всём остальном нули |

Без текстуры `off` и `s.texel` измеряются в единицах фигуры, до её масштаба, поэтому вторая
текстура растёт вместе с фигурой. С текстурой `s.texel` не округлён и выходит за `s.cell` там, где
прямоугольник текстуры меньше фигуры: узору по целым текселям нужен `floor(s.texel)`.

На ленте с [текстурой вдоль пути](ribbons.md#текстура-вдоль-пути) `sprite_at` сдвигается вдоль пути и переходит из
одного повтора в следующий. Поперёк ленты за краем текстуры прозрачно.

Контура эффект не видит, поэтому `outline` не обведёт фигуру. На поле эффект красит заливку, обводку
движок рисует поверх со смешиванием материала: при `additive` она тоже складывается с фоном.

Краску и материал можно сохранить под именем в файле `.shape`. Это рецепт:

```text
recipe|dusk|gradient|0,0|ff0000|1,0|0000ff
material|melt
edge|soft

scale|1|4
shape|badge|evenodd|dusk
path|M-12 -12H12V12H-12Z
```

Краска — `solid|<цвет>`, `gradient|<x,y>|<цвет>|<x,y>|<цвет>` или
`texture|<имя>|<x,y,w,h в текселях>|<x,y,w,h>|<цвет>`. Ось градиента и последний прямоугольник заданы в
долях габарита фигуры, от 0 до 1. `edge` по умолчанию `soft`. `RecipeBook` из `recipe_book.hpp` при
загрузке находит текстуры и материалы по именам, берёт первый помеченный материал с этим именем в
порядке наборов и отдаёт краску для фигуры; её цвета и параметры меняйте перед каждым `push`.

## Ограничения

- Вторая текстура в манифесте должна быть `pixel`. Сжатая `hd` — отказ.
- Вторая текстура берётся целиком. Одну клетку атласа эффекту не передать.
- Эффект рисует только в пределах клетки спрайта. Контуру нужна прозрачная кайма в арте не уже его
  толщины.
- У материала не больше восьми значений параметров: два цвета или цвет и четыре скаляра.
- Префиксы `quad_`, `shape_`, `mesh_`, `field_` и `ribbon_` в модулях эффектов занимает движок, его типы
  начинаются с `Quad`, `Shape`, `Mesh`, `Field` и `Ribbon`. Не начинайте с них свои имена.
