<!-- en-sha256: 1212e5439d1e111bcd0322bd31f59225a0819d6cee473a6b3d48e32892a5eb8b -->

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
inline constexpr uint32_t MAX_RIBBONS = 8;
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
| `dash` | пунктир: длина штриха, пропуск и сдвиг, о нём ниже |
| `texture` | кладёт текстуру из `fill` вдоль пути, о ней ниже |
| `closed` | соединяет последнюю точку с первой |
| `soft` | гладкие края, по умолчанию включены |

Лента тоньше пикселя не рвётся, а становится прозрачнее.

Градиент и текстура ложатся на ленту так же, как на любую фигуру: в её координатах, а не вдоль пути. Чтобы
цвет менялся вдоль пути, используйте профиль. Чтобы вдоль пути легла текстура, задайте поле `texture`.

### Профиль

В профиле до четырёх точек. `at` — место от 0 до 1, `width` умножает толщину ленты, `rgba` умножает цвет
краски. Между точками значения меняются равномерно. Точки идут по возрастанию `at`.

Ведите `to` от 0 до 1, и лента нарисует себя сама. С `RibbonProfile::Visible` профиль сжимается вместе с
видимой частью, и острый хвост остаётся острым. С `RibbonProfile::Whole` каждое место пути сохраняет свою
толщину и цвет.

### Пунктир

`dash = {8, 4}` разбивает ленту на штрихи длиной 8 с пропусками 4, в единицах ленты. Третье число сдвигает узор:
меняйте его каждый кадр, и штрихи побегут вдоль пути. Растущий сдвиг ведёт их к началу.

- Каждый штрих кончается так же, как лента, по `cap`. `Square` и `Round` удлиняют штрих на полтолщины с каждой
  стороны, поэтому пропуск делайте шире ленты.
- Штрих нулевой длины с концом `Round` — точка, с `Square` — квадрат. С `Butt` рисовать нечего.
- Узор начинается от начала всего пути, даже если `from` его скрывает.
- На замкнутой ленте штрих и пропуск немного растягиваются или сжимаются, чтобы уместиться целое число раз:
  на стыке нет обрывка.
- Штрихи чаще пикселя сливаются в ровный тон.

### Текстура вдоль пути

`texture = {.along_path = true}` повторяет текстуру из `fill` вдоль пути и изгибает её вместе с лентой: так
рисуют верёвку, цепь, дорогу. Высота картинки равна толщине ленты. Правая сторона картинки смотрит вперёд по ходу
пути, верх — влево.

- Обычно картинка сохраняет пропорции. Чтобы задать длину одного повтора в единицах ленты, напишите
  `.repeat = 16`. Повтор короче пикселя рисуется длиной в пиксель.
- Из `paint_texture` берутся только текстура, её прямоугольник в текселях и оттенок. Место и размер на рисунок
  не влияют, но размер должен быть больше нуля.
- Узор начинается от начала всего пути, даже если `from` его скрывает. Концы `Square` и `Round` его продолжают.
- На замкнутой ленте повтор немного растягивается или сжимается, чтобы уместиться целое число раз: стыка не видно.
- Там, где профиль сужает ленту, картинка сжимается поперёк. Длина повтора не меняется.
- Штрихи вырезают куски текстуры, но не сдвигают её.

### Когда лента не рисуется

- `push` вернул `false`, выросло `rejected()`: негодное значение, например отрицательная толщина или длина
  штриха, больше четырёх точек профиля, `from` больше `to` или `along_path` без текстуры в `fill`.
- `push` вернул `false`, выросло `dropped()`: не хватило места в массивах. Если полон список отрисовки,
  ленту считает `draws.dropped()`.
- `push` вернул `true`, но рисовать нечего: толщина равна нулю, `from` равно `to`, все точки совпали
  или у штрихов нет ни длины, ни концов. Это не ошибка.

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

## Живая лента

След за кораблём или качающаяся верёвка меняются каждый кадр. `render::LiveRibbon` хранит точки такой линии между
кадрами. Наибольшее число точек назовите при создании: память берётся один раз, и сверх неё лента не растёт.

<!-- snippet: docs/examples/sdk/shapes/live.hpp#room -->
```cpp
render::LiveRibbon wake_{4};
render::LiveRibbon cord_{9};
```
<!-- /snippet -->

Для следа добавляйте по одной точке. Когда место кончилось, уходит самая старая:

<!-- snippet: docs/examples/sdk/shapes/live.cpp#wake -->
```cpp
if (!wake_.add_point(ship)) return false;
const render::RibbonStyle style = {.fill = render::paint_solid(SKY), .width = 8, .dash = {6, 3}};
return list.push(draws, BACK, wake_.path(), {.at = {390, 16}}, style);
```
<!-- /snippet -->

Лента помнит длину ушедшей части. Штрихи, текстура вдоль пути и `s.path.x` эффекта считаются от самой первой точки,
поэтому узор незамкнутой ленты стоит там, где его нарисовали, и не ползёт за кораблём. С `closed` он сдвигается:
штрихи и текстура каждый раз заново подгоняются под длину кольца.

Для верёвки каждый кадр задавайте все точки заново. Узор тогда считается от первой из них:

<!-- snippet: docs/examples/sdk/shapes/live.cpp#cord -->
```cpp
std::array<render::Point, 9> points;
for (uint32_t i = 0; i < points.size(); ++i) {
    const float t = static_cast<float>(i) / 8;
    points[i] = {48 * t, sag * 4 * t * (1 - t)};
}
if (!cord_.set_points(points)) return false;
const render::RibbonStyle style = {.fill = render::paint_solid(ROSE), .width = 6, .join = render::RibbonJoin::Round};
return list.push(draws, BACK, cord_.path(), {.at = {392, 36}}, style);
```
<!-- /snippet -->

- `add_point` возвращает `false`, если координата бесконечна или NaN. `set_points` возвращает `false` и в этом случае,
  и когда точек больше, чем места. Прежние точки ленты остаются.
- Точка берётся при каждом вызове, даже если корабль стоит: след догоняет корабль и исчезает. Чтобы след
  остался, не добавляйте точку, пока корабль не сдвинется.
- Длина следа зависит от расстояния между точками. Добавляйте их на каждом шаге симуляции, а не в каждом кадре, и
  след будет одинаков при любой частоте кадров.
- `clear()` забывает и точки, и длину. Вызывайте его, когда корабль переносится в другое место, иначе через экран
  протянется линия.
- После каждого изменения берите `path()` заново: он указывает на память ленты, а не копирует её. Если передать в
  `push` `points()`, линия будет та же, но длина потеряется и узор поползёт.
- `s.path.x` растёт вместе со всем пройденным путём и не говорит, далеко ли до конца следа. Чтобы конец угасал,
  задайте профиль.
- На очень длинном пути `s.path.x` теряет точность: после миллиона единиц он округляется до 1/16. Штрихов и
  текстуры это не касается.

Чтобы след сужался к концу, задайте [профиль](#профиль): точка `at = 0` — самая старая.

## Ленты из файла

Линию, которая не меняется, можно нарисовать в векторном редакторе и испечь, как фигуру. Её вид хранится
рядом, в рецепте:

<!-- snippet: docs/examples/sdk/shapes/lines.shape -->
```text
recipe|rope|solid|ffcc00
material|dash
width|8

recipe|rim|solid|e04060
width|4
join|round

scale|1|4
ribbon|rope|rope
path|M-24 0H24

shape|plate|nonzero
stroke|rim
path|M-12 -12H12V12H-12Z
```
<!-- /snippet -->

`ribbon|<имя>|<рецепт>` начинает ленту, строки `path` под ней — её контуры. Контур с `Z` в конце замкнут, без
`Z` — открыт. Каждый контур — отдельная линия со своими концами.

`stroke|<рецепт>` под `shape` печёт обводку этой фигуры, одну на фигуру. Линия идёт по границе: половина
толщины внутри, половина снаружи. Ищите обводку по имени фигуры.

Строка `width` делает рецепт ленточным, поэтому она обязательна. Ленточным рецептом нельзя залить фигуру, а
рецептом без `width` — покрасить ленту: в обоих случаях бейк откажет и назовёт место. Остальные строки — по
желанию:

| Строка | Что задаёт |
|---|---|
| `width\|8` | полную толщину в единицах ленты |
| `join\|miter\|4`, `join\|bevel`, `join\|round` | углы; число — наибольшая длина острого угла |
| `cap\|butt`, `cap\|square`, `cap\|round` | концы |
| `pattern\|dash\|8\|4`, `pattern\|dash\|8\|4\|2` | пунктир: длину штриха, пропуск и сдвиг |
| `pattern\|texture`, `pattern\|texture\|16` | текстуру рецепта вдоль пути; число — длина повтора |
| `profile\|visible\|0,0.25\|1,1,ff0000` | профиль: `visible` или `whole`, затем до четырёх точек `место,толщина` или `место,толщина,цвет` |

`scale|<min>|<max>` поставьте выше первой ленты или фигуры. Остальные строки рецепта описаны в
[Материалах](materials.md#фигуры), сам бейк — в [Фигурах](shapes.md#испечённая-фигура).

Рецепт `rope` называет материал, поэтому бандлов два: с линиями и с эффектами.

<!-- snippet: docs/examples/sdk/shapes/CMakeLists.txt#lines -->
```cmake
like_nes_bake(sdk_shapes MANIFEST lines.manifest OUT lines.bundle)
like_nes_bake_materials(sdk_shapes MATERIALS lines.mat EFFECTS lines.wgsl OUT effects.bundle)
```
<!-- /snippet -->

Загрузите таблицы лент и рецептов. `Bundle` тот же, что в [Фигурах](shapes.md#испечённая-фигура):

<!-- snippet: docs/examples/sdk/shapes/lines.cpp#load -->
```cpp
framework::graphics::RecipeTable table;
if (!bundle.open("lines.bundle") || !effects.open("effects.bundle")) return false;
if (!bundle.table("ribbons", ribbons) || !bundle.table("recipes", table)) return false;
if (!quads.add_materials(effects.view, materials)) return false;
const render::MaterialSet* const sets[] = {&materials};
std::string error;
if (!recipes.load(table, {.textures = {}, .materials = sets, .shapes = nullptr, .ribbons = &ribbons}, error)) {
    std::printf("%s\n", error.c_str());
    return false;
}
```
<!-- /snippet -->

Чтобы нарисовать ленту, найдите её по имени, возьмите вид из рецепта и вызовите `push_ribbon`:

<!-- snippet: docs/examples/sdk/shapes/lines.cpp#push -->
```cpp
const framework::graphics::RibbonView ribbon = ribbons.find(name);
if (ribbon.row == nullptr) return false;
const render::FieldBounds box = framework::graphics::ribbon_box(*ribbon.row);
const framework::graphics::RibbonLook look = recipes.ribbon_look(ribbon.row->recipe, box);
return framework::graphics::push_ribbon(list, draws, BACK, ribbon, place, look);
```
<!-- /snippet -->

Лента и обводка фигуры рисуются одинаково:

<!-- snippet: docs/examples/sdk/shapes/lines.cpp#names -->
```cpp
return push(list, draws, "rope", {.at = {352, 8}}) && push(list, draws, "plate", {.at = {352, 40}});
```
<!-- /snippet -->

`push_ribbon` копирует точки в ваш `RibbonList`, поэтому оставьте для них место; в массиве лент каждый контур
занимает одну запись. Если функция вернула `false`, часть контуров могла уже попасть в список.

`look.style` — это `RibbonStyle`. Цвет, `from` и `to` при необходимости меняйте перед вызовом.

**Берите вид заново после каждого `load` книги рецептов.** `RibbonLook` указывает на точки профиля внутри
книги, а `load` их заменяет. Проще всего брать вид каждый кадр, как в примере.

## Свой эффект

Материал с пометкой `shapes` красит и ленты, см. [Материалы](materials.md#фигуры). Назовите его в рецепте
строкой `material`, как у `rope` выше, или передайте `render::ShapeMaterial` последним аргументом `push`.

На ленте эффект знает ещё и своё место вдоль линии. `s.path.x` — расстояние от начала пути, `s.path.y` —
расстояние от средней линии, оба в единицах ленты. Обычный пунктир эффекта не требует, его
рисует поле `dash`. Этот пример показывает, как пользоваться местом:

<!-- snippet: docs/examples/sdk/shapes/lines.wgsl#dash -->
```wgsl
fn fs_dash(s: Sprite) -> vec4f {
    let place = fract((s.path.x + s.p0.y) / s.p0.x);
    return sprite_color(s) * step(place, 0.5);
}
```
<!-- /snippet -->

Расстояние считается от начала всего пути, даже если `from` скрывает его начало: пока лента рисует себя,
штрихи стоят на месте. Чтобы их сдвигать, меняйте параметр `shift` каждый кадр. `s.path.y` положителен
справа, если смотреть по ходу пути. У [живой ленты](#живая-лента) в расстояние входит и ушедшая часть.

Ленты с материалом без пометки не рисуются, их считает `unshaded()` рендера.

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
аргументом `init`. Если на лентах есть эффекты, передайте его и в `QuadRenderer::init`: эффект готовится
только под один способ. Ленты, чей эффект подготовлен под другой, не рисуются, их считает `unshaded()`.

Если storage-буферов нет и во фрагментном шейдере, `init` возвращает `false`.
