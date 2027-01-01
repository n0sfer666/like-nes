<!-- en-sha256: e26b01d288c01165e2fb499e10cee7288112a334acb26859c4ad27f75a46f1dd -->

# Ленты

[English](../../en/guide/ribbons.md) · Русский

Рисуйте широкую линию вдоль пути: следы, верёвки, молнии, контуры. Лента плавно изгибается, меняет по
дороге толщину и цвет и может показывать только часть пути. Код на этой странице взят из
[docs/examples/sdk/shapes](../../examples/sdk/shapes/), проекта страницы
[Фигуры и свой проход рендера](shapes.md). Начните с неё: ленты идут в тот же список отрисовки.

## Подготовка

Памятью, как и у других фигур, владеет игра. Один массив — для лент, второй — для точек всех лент кадра:

<!-- snippet: docs/examples/sdk/shapes/ribbons.hpp#room -->
```cpp
inline constexpr uint32_t MAX_RIBBONS = 4;
inline constexpr uint32_t MAX_RIBBON_POINTS = 256;

struct Ribbons {
    render::RibbonPoint points[MAX_RIBBON_POINTS];
    render::RibbonShape shapes[MAX_RIBBONS];
    render::RibbonList list{points, shapes};
    render::RibbonRenderer renderer;

    bool start(const GpuContext& gpu, const render::PassFormat& format);
    bool fill(render::DrawList& draws);
    bool upload(const render::DrawList& draws, const render::QuadRenderer& quads);
};
```
<!-- /snippet -->

Создайте рендер один раз, с тем же форматом, что у остальных рендеров:

<!-- snippet: docs/examples/sdk/shapes/ribbons.cpp#start -->
```cpp
return renderer.init(gpu.device, gpu.queue, format, MAX_RIBBONS, MAX_RIBBON_POINTS);
```
<!-- /snippet -->

Обе ёмкости считают всё, что есть в списке, вместе с лентами за экраном. Если в списке больше, `upload`
вернёт `false` и не нарисуется ни одна лента.

## Лента по кривой

<!-- snippet: docs/examples/sdk/shapes/ribbons.cpp#trail -->
```cpp
const render::Point controls[] = {{-20, 20}, {-20, -28}, {20, -28}, {20, 20}};
render::Point path[64];
uint32_t count = 0;
if (!render::ribbon_bezier(controls, 0.25f, path, count)) return false;

const render::RibbonStop profile[] = {{.at = 0, .width = 0.25f}, {.at = 1, .width = 1}};
const render::RibbonStyle style = {
    .fill = render::paint_solid(LEAF), .width = 8, .join = render::RibbonJoin::Round,
    .cap = render::RibbonCap::Round, .profile = profile};
return list.push(draws, BACK, std::span(path).first(count), {.at = {288, 32}}, style);
```
<!-- /snippet -->

`push` принимает ломаную: две точки или больше. Кривые превращают в точки отдельные функции, о них раздел
[Кривые](#кривые). Если точки у вас уже есть, например последние положения снаряда, передайте их сразу.

Точки задаются в единицах ленты. На экран их ставит `ShapePlace`: `at` — в пикселях, `y` смотрит вниз,
`dir` поворачивает ленту, а `scale` увеличивает её вместе с толщиной.

| Поле `RibbonStyle` | Что делает |
|---|---|
| `fill` | краска: `paint_solid`, `paint_gradient` или `paint_texture` |
| `width` | полная толщина в единицах ленты |
| `join` | углы: `Miter` (острый, по умолчанию), `Bevel` (срезанный) или `Round` (круглый) |
| `miter` | наибольшая длина острого угла в толщинах ленты; угол длиннее срезается. По умолчанию 4 |
| `cap` | концы: `Butt` (срез по последней точке, по умолчанию), `Square` (длиннее на полтолщины) или `Round` |
| `from`, `to` | видимая часть пути, от 0 до 1 по длине |
| `profile` | толщина и цвет вдоль ленты, о нём ниже |
| `along` | на что растянут профиль: на видимую часть (`Visible`, по умолчанию) или на весь путь (`Whole`) |
| `closed` | соединяет последнюю точку с первой |
| `soft` | гладкие края, по умолчанию включены |

Лента тоньше пикселя не рвётся, а становится прозрачнее.

Градиент и текстура ложатся на ленту так же, как на любую фигуру: в её координатах, а не вдоль пути. Чтобы
цвет менялся вдоль пути, используйте профиль.

### Профиль

В профиле до четырёх точек. `at` — место от 0 до 1, `width` умножает толщину ленты, `rgba` умножает цвет
краски. Между точками значения меняются равномерно. Точки идут по возрастанию `at`.

Ведите `to` от 0 до 1, и лента нарисует себя сама. С `RibbonProfile::Visible` профиль сжимается вместе с
видимой частью, и острый хвост остаётся острым. С `RibbonProfile::Whole` каждое место пути сохраняет свою
толщину и цвет.

### Когда лента не рисуется

- `push` вернул `false`, выросло `rejected()`: негодное значение, например отрицательная толщина, больше
  четырёх точек профиля или `from` больше `to`. Материалы со своими эффектами с лентами пока не работают и
  тоже получают отказ.
- `push` вернул `false`, выросло `dropped()`: не хватило места в массивах. Если полон список отрисовки,
  ленту считает `draws.dropped()`.
- `push` вернул `true`, но рисовать нечего: толщина равна нулю, `from` равно `to` или все точки совпали.
  Это не ошибка.

Соседние точки ближе 1/256 пикселя сливаются в одну, убранные считает `coincident()`.

### Полупрозрачные ленты

Углы полупрозрачной ленты не темнеют. Темнеют места, где лента пересекает саму себя. Если путь
закручен в узел туже половины толщины, там возможны мелкие просветы.

## Кривые

`ribbon_bezier` принимает цепочку кубических кривых: начальную точку и по три точки на каждую кривую.
`ribbon_catmull_rom` проводит плавную кривую через заданные точки:

<!-- snippet: docs/examples/sdk/shapes/ribbons.cpp#ring -->
```cpp
const render::Point through[] = {{0, -10}, {10, 0}, {0, 10}, {-10, 0}};
render::Point path[64];
uint32_t count = 0;
if (!render::ribbon_catmull_rom(through, 0.25f, path, count, true)) return false;

const render::RibbonStyle style = {.fill = render::paint_solid(GOLD), .width = 4, .closed = true};
return list.push(draws, BACK, std::span(path).first(count), {.at = {288, 42}}, style);
```
<!-- /snippet -->

У замкнутой кривой не повторяйте первую точку в конце. Передайте функции `true` и поставьте `closed` в
стиле.

Второй аргумент — допуск: насколько ломаная может отойти от кривой, в единицах ленты. `0.25f`, делённое на
`scale`, — это четверть пикселя, на глаз незаметная. Число точек функции выбирают сами.

Для широкой ленты по кривой берите `RibbonJoin::Round`: он держит эту точность и на краю ленты. У острого
угла ошибка на краю растёт вместе с толщиной.

Обе функции возвращают `false` в двух случаях:

- `count` равен 0: негодный вход. Допуск не больше нуля, среди чисел есть бесконечность или NaN, либо в
  цепочке не 3n + 1 точек.
- `count` больше 0: буфер мал, а `count` — нужный размер. В буфер ничего не записано.

Буфер не должен пересекаться с входными точками.

## Нарисовать кадр

Вызовите `upload` после `draws.build` с размером области, в которую рисуете:

<!-- snippet: docs/examples/sdk/shapes/ribbons.cpp#upload -->
```cpp
return renderer.upload(list, draws, quads, WIDTH, HEIGHT);
```
<!-- /snippet -->

Затем передайте рендер кадру последним полем `FrameDraws`:

<!-- snippet: docs/examples/sdk/shapes/main.cpp#frame -->
```cpp
timer.begin_frame();
target.submit([&](WGPUCommandEncoder encoder) {
    const render::FrameDraws draws = {screen.quads, screen.fields, screen.meshes, runs, &ribbons.renderer};
    count = render::draw_frame(encoder, target.frame(), draws, passes, copy, &timer);
});
timer.end_frame();
```
<!-- /snippet -->

Без этого поля ленты пропускаются, их считает `FrameCount::ribbons_skipped`.

Внутри своего прохода рендера вызывайте ту `draw_runs`, которая принимает `FrameDraws`: пропущенные ленты
она считает в `RunsSkipped::ribbons`. Та `draw_runs`, что принимает рендеры по одному, про ленты не знает:
пропускает их и не сообщает об этом.

## Ленты за экраном

`upload` пропускает ленты, которые целиком за экраном, проверять это самим не нужно. Сколько их было,
говорит `culled()`. Лента берётся или пропускается целиком: если у длинной ленты виден один конец,
передаются все её точки.

`untextured()` считает ленты, чьей текстуры нет, вместе с лентами за экраном.

## Старые GPU

GPU сам строит ленту по точкам. Для этого ему нужны storage-буферы в вершинном шейдере, а на части
устройств, в основном на телефонах с OpenGL ES, их нет. Там эту работу делает процессор. Рендер выбирает
способ сам, картинка та же. Какой способ выбран, говорит `built_on_cpu()`.

Чтобы проверить второй способ на своём компьютере, передайте `render::RibbonBuild::Cpu` последним
аргументом `init`.

Если storage-буферов нет и во фрагментном шейдере, `init` возвращает `false`.
