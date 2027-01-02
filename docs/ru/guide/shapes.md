<!-- en-sha256: 97b478124326bbb77bb78ad6d3f60985643e9ec0df0c8471787bb1915667a1b6 -->

# Фигуры и свой проход рендера

[English](../../en/guide/shapes.md) · Русский

Рисуйте фигуры без текстур: круги, полосы, значки, плавные капли. Затем поставьте между слоями свой
проход рендера и посмотрите, сколько времени каждый проход занимает на GPU. Готовый проект —
[docs/examples/sdk/shapes](../../examples/sdk/shapes/). Он рисует кадр без окна и сверяет его пиксели.

Фигуры бывают трёх видов:

| Вид | Откуда берётся | Для чего |
|---|---|---|
| поле | собирается в коде каждый кадр | то, что меняется: полосы здоровья, сливающиеся капли |
| сетка | контур в файле `.shape`, испечён | значки и сложные контуры с дырами |
| лента | путь из точек, собирается каждый кадр | следы, верёвки, линии; о них [отдельная страница](ribbons.md) |

Все они гладкие при любом масштабе и повороте.

## Подготовка

Создайте рендеры один раз. `format` — формат цели, о нём раздел [Глубина](#глубина). Числа — это
ёмкость. Дайте каждому рендеру не меньше, чем его списку: если в списке фигур больше, `upload` вернёт
`false` и не нарисуется ни одна из них.

<!-- snippet: docs/examples/sdk/shapes/screen.cpp#start -->
```cpp
return quads.init(gpu.device, gpu.queue, format, 1) &&
       fields.init(gpu.device, gpu.queue, format, MAX_SHAPES, MAX_FIELDS) &&
       meshes.init(gpu.device, gpu.queue, format, MAX_MESHES);
```
<!-- /snippet -->

Списки памятью не владеют. Массивы даёт игра:

<!-- snippet: docs/examples/sdk/shapes/scene.hpp#capacity -->
```cpp
inline constexpr uint32_t MAX_ITEMS = 16;
inline constexpr uint32_t MAX_SHAPES = 8;
inline constexpr uint32_t MAX_FIELDS = 16;
inline constexpr uint32_t MAX_MESHES = 4;

struct Lists {
    render::DrawItem items[MAX_ITEMS];
    uint64_t keys[MAX_ITEMS];
    render::DrawRun runs[MAX_ITEMS];
    render::FieldCell cells[MAX_FIELDS];
    render::ShapeInstance shapes[MAX_SHAPES];
    render::MeshInstance instances[MAX_MESHES];

    render::DrawList draws{items, keys};
    render::FieldList fields{cells, shapes};
    render::MeshList meshes{instances};
};
```
<!-- /snippet -->

`DrawList` хранит порядок всего, что есть в кадре. `FieldList` и `MeshList` хранят сами фигуры. В начале
кадра очистите все три.

## Первая фигура

<!-- snippet: docs/examples/sdk/shapes/scene.cpp#field -->
```cpp
const render::ShapeStyle style = {
    .fill = render::paint_solid(SKY), .stroke = 4, .stroke_rgba = WHITE};
return lists.fields.push(lists.draws, BACK, render::field_circle({}, 20), {.at = {32, 32}}, style);
```
<!-- /snippet -->

Число после списка — слой. Меньший слой рисуется раньше, внутри слоя решает порядок `push`. Функции из
`field_make.hpp` собирают круг, эллипс, кольцо, дугу, сектор, капсулу, прямоугольник, скруглённый
прямоугольник и правильный многоугольник. Место задаётся в пикселях экрана, `y` смотрит вниз. В
`ShapePlace` есть ещё `dir`, единичное направление, и `scale`.

Краска — `paint_solid`, `paint_gradient`, `paint_texture` или `paint_none`. Обводка идёт внутрь от края.
Её толщина измеряется в единицах фигуры, поэтому растёт вместе со `scale`.

`push` возвращает `false`, если фигура не будет нарисована. `rejected()` считает фигуры с негодными
значениями, например с нулевым радиусом, `dropped()` — те, которым не хватило места. У списка отрисовки
ёмкость своя: когда он полон, `push` возвращает `false`, а фигуру считает `draws.dropped()`.

## Слияние полей

Одну фигуру могут составить до 16 полей. `merge` — радиус, в пределах которого их края перетекают друг
в друга; 0 даёт обычное объединение:

<!-- snippet: docs/examples/sdk/shapes/scene.cpp#merge -->
```cpp
const render::Field drops[] = {render::field_circle({-13, 0}, 12), render::field_circle({13, 0}, 12)};
const render::ShapeStyle style = {.fill = render::paint_solid(ROSE), .merge = 16};
return lists.fields.push(lists.draws, BACK, drops, {.at = {96, 32}}, style);
```
<!-- /snippet -->

## Испечённая фигура

Нарисуйте контур в любом векторном редакторе и перенесите атрибут `d` его пути в файл `.shape`:

<!-- snippet: docs/examples/sdk/shapes/badge.shape -->
```text
recipe|gold|solid|ffcc00

scale|1|4
shape|badge|evenodd|gold
path|M-24 -24H24V24H-24Z M-8 -8H8V8H-8Z
```
<!-- /snippet -->

Команды — только абсолютные (заглавные), каждый контур заканчивается на `Z`. `scale` называет наименьший
и наибольший масштаб, при котором вы будете рисовать: по нему бейк выбирает точность кривых. `evenodd`
делает внутренний контур дырой, `nonzero` — второе правило SVG. `recipe` хранит краску под именем;
другие её виды описаны в [Материалах](materials.md#фигуры).

Впишите файл в манифест и испеките его:

<!-- snippet: docs/examples/sdk/shapes/shapes.manifest -->
```text
shapes|badge|badge.shape
```
<!-- /snippet -->

<!-- snippet: docs/examples/sdk/shapes/CMakeLists.txt#bake -->
```cmake
like_nes_bake(sdk_shapes MANIFEST shapes.manifest OUT shapes.bundle)
```
<!-- /snippet -->

Загрузите бандл один раз. `Bundle` здесь отображает файл рядом с исполняемым и находит таблицу по имени:

<!-- snippet: docs/examples/sdk/shapes/screen.cpp#load -->
```cpp
framework::graphics::RecipeTable table;
if (!bundle.open("shapes.bundle")) return false;
if (!bundle.table("shapes", shapes) || !bundle.table("recipes", table)) return false;
if (!framework::graphics::load_shapes(meshes, shapes)) return false;
std::string error;
if (!recipes.load(table, {.textures = {}, .materials = {}, .shapes = &shapes}, error)) {
    std::printf("%s\n", error.c_str());
    return false;
}
```
<!-- /snippet -->

Затем подайте фигуру. `Look` — копия рецепта: если нужен другой цвет, поменяйте его перед `push`.

<!-- snippet: docs/examples/sdk/shapes/scene.cpp#badge -->
```cpp
const uint32_t badge = screen.shapes.index_of("badge");
const framework::graphics::ShapeRow* row = screen.shapes.shape(badge).row;
if (!row) return false;
const framework::graphics::Look look = screen.recipes.look(row->recipe, framework::graphics::shape_box(*row));
return lists.meshes.push(lists.draws, FRONT, badge, {.at = {160, 32}}, look.fill, look.soft, look.material);
```
<!-- /snippet -->

У сетки нет своей обводки: испеките её строкой `stroke`, см. [Ленты](ribbons.md#ленты-из-файла). Чтобы покрасить фигуру своим эффектом, пометьте материал словом `shapes`, см.
[Материалы](materials.md#фигуры).

## Нарисовать кадр

Когда всё подано, отсортируйте список и передайте фигуры на GPU:

<!-- snippet: docs/examples/sdk/shapes/scene.cpp#close -->
```cpp
const uint32_t count = lists.draws.build(lists.runs);
if (!screen.fields.upload(lists.fields, lists.draws, screen.quads, WIDTH, HEIGHT)) return {};
if (!screen.meshes.upload(lists.meshes, lists.draws, screen.quads, WIDTH, HEIGHT)) return {};
return std::span<const render::DrawRun>(lists.runs).first(count);
```
<!-- /snippet -->

Размер в `upload` — это размер области, в которую вы рисуете, в пикселях. Спрайты идут в тот же список
прогонами `DrawKind::Quads`, их передаёт `QuadRenderer::upload`.

`draw_frame` сама открывает и закрывает проходы рендера. Последнее поле `FrameDraws` — для
[лент](ribbons.md), без них его не пишут:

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

Цель называет текстуру, её виды и цвет очистки:

<!-- snippet: docs/examples/sdk/shapes/target.cpp#target -->
```cpp
return {.texture = color_, .color = color_view_, .depth = depth_view_, .clear = {0, 0, 0, 1}};
```
<!-- /snippet -->

Если ваш проход читает кадр, текстуре нужен `CopySrc`. Поверхность окна обычно копировать нельзя:
рисуйте в свою текстуру, а её — на экран. Чтобы рисовать в часть цели, задайте `FrameTarget::area`;
размер в `upload` должен равняться размеру области.

Если у игры уже есть свой проход рендера и фигуры нужны только внутри него, вызовите там
`render::draw_runs`. Проходы игры она вызвать не может: пропускает их и считает в последнем аргументе.

## Глубина

По умолчанию глубина выключена. С глубиной движок сначала рисует непрозрачные середины сеток, от
ближних к дальним, и GPU не красит пиксели, которые потом закроются. Картинка остаётся той же. Выигрыш
возможен там, где крупные испечённые фигуры перекрываются; измерьте его на своей сцене
[таймером](#сколько-занимает-проход).

Передайте формат глубины всем рендерам:

<!-- snippet: docs/examples/sdk/shapes/main.cpp#format -->
```cpp
const render::PassFormat format(WGPUTextureFormat_RGBA8Unorm, WGPUTextureFormat_Depth24Plus);
```
<!-- /snippet -->

и добавьте текстуру глубины того же размера:

<!-- snippet: docs/examples/sdk/shapes/target.cpp#textures -->
```cpp
WGPUTextureDescriptor desc = {};
desc.dimension = WGPUTextureDimension_2D;
desc.size = WGPUExtent3D{width, height, 1};
desc.mipLevelCount = 1;
desc.sampleCount = 1;
desc.format = format.color;
desc.usage = WGPUTextureUsage_RenderAttachment | WGPUTextureUsage_CopySrc;
color_ = wgpuDeviceCreateTexture(gpu.device, &desc);
desc.format = format.depth;
desc.usage = WGPUTextureUsage_RenderAttachment;
depth_ = wgpuDeviceCreateTexture(gpu.device, &desc);
```
<!-- /snippet -->

`draw_frame` очищает глубину сама. С `draw_runs` очищайте её до 1 в начале прохода и рисуйте на одну
очистку только один список с сетками: шкала глубины у каждого списка своя, и второй спрячется за первым. Если в
формате есть трафарет, очищайте и его, до 0: им пользуются [ленты](ribbons.md#полупрозрачные-ленты).

## Свой проход

Проход игры — запись в том же списке: у него есть слой, и он видит то, что нарисовали слои под ним.
Опишите проходы один раз:

<!-- snippet: docs/examples/sdk/shapes/main.cpp#passes -->
```cpp
const Wave wave(gpu, format.color);
const render::GamePass passes[] = {
    {.name = "wave", .reads_frame = true, .writes_frame = true,
     .draw = [&wave](const render::PassContext& context) { wave.draw(context); }}};
render::FrameCopy copy;
copy.init(gpu.device);
```
<!-- /snippet -->

Поставьте проход между слоями. Число — его номер в `passes`:

<!-- snippet: docs/examples/sdk/shapes/scene.cpp#layers -->
```cpp
return lists.fields.push(lists.draws, BACK, render::field_rect({}, 8, 32), middle, bar) &&
       render::push_pass(lists.draws, WAVE, wave) &&
       lists.fields.push(lists.draws, ABOVE, render::field_rect({}, 2, 32), middle, line);
```
<!-- /snippet -->

Здесь волна изгибает полосу под собой, а линию над собой оставляет прямой. Функция записывает команды:

<!-- snippet: docs/examples/sdk/shapes/wave.cpp#wave -->
```cpp
void Wave::draw(const render::PassContext& context) const {
    WGPUBindGroupEntry frame = {};
    frame.textureView = context.frame;
    WGPUBindGroupDescriptor desc = {};
    desc.layout = layout_;
    desc.entryCount = 1;
    desc.entries = &frame;
    WGPUBindGroup group = wgpuDeviceCreateBindGroup(device_, &desc);

    WGPURenderPassEncoder pass = context.begin();
    wgpuRenderPassEncoderSetPipeline(pass, pipeline_);
    wgpuRenderPassEncoderSetBindGroup(pass, 0, group, 0, nullptr);
    wgpuRenderPassEncoderSetScissorRect(pass, CELL * 3, 0, CELL, CELL);
    wgpuRenderPassEncoderDraw(pass, 3, 1, 0, 0);
    wgpuRenderPassEncoderEnd(pass);
    wgpuRenderPassEncoderRelease(pass);
    wgpuBindGroupRelease(group);
}
```
<!-- /snippet -->

Что функция получает в `PassContext`:

| Поле | Что это |
|---|---|
| `frame` | копия уже нарисованного кадра, только с `reads_frame` |
| `target` | цель, в которую рисовать, только с `writes_frame` |
| `encoder` | энкодер кадра: для проходов в свои текстуры и для compute |
| `format`, `width`, `height` | формат и размер цели |
| `area` | область из `FrameTarget`; все нули — вся цель |

Вы получаете ровно то, что объявили. Без `reads_frame` поле `frame` пустое, без `writes_frame` пустое
`target`, и `begin()` возвращает пустой указатель.

- `begin()` открывает проход, который сохраняет картинку под собой. Глубины в нём нет. Область вывода —
  вся цель: свою область задайте сами.
- `begin(desc)` открывает проход с вашим описанием, например в свою текстуру. Таймер меряет проходы,
  открытые обоими способами. Не заполняйте в описании `timestampWrites`: в кадрах, которые таймер меряет,
  он ставит туда свои метки.
- Закрывайте каждый проход, который открыли, и не завершайте энкодер.
- Каждый проход с `reads_frame` стоит одной копии кадра. Текстура у них общая. Её вид меняется вместе с
  размером или форматом цели, поэтому не храните bind group с ним дольше кадра.
- Проход с неверным номером или без функции пропускается, читающий — ещё и тогда, когда кадр нельзя
  скопировать. Без `FrameTarget::texture` пропускаются все проходы. Их считает `FrameCount::skipped`.

## Сколько занимает проход

Попросите метки времени до `init`:

<!-- snippet: docs/examples/sdk/shapes/main.cpp#gpu -->
```cpp
GpuContext gpu;
gpu.timestamps = true;
if (!gpu.init(nullptr)) {
    std::printf("sdk-shapes: FAIL: no GPU adapter\n");
    return 1;
}
```
<!-- /snippet -->

Создайте таймер один раз. Число — сколько проходов рендера бывает в кадре. Каждый ваш проход может
разрезать рисование движка надвое, поэтому возьмите с запасом:

<!-- snippet: docs/examples/sdk/shapes/main.cpp#timer -->
```cpp
render::PassTimer timer;
if (!timer.init(gpu.device, gpu.queue, MAX_PASSES)) std::printf("sdk-shapes: this GPU gives no pass times\n");
```
<!-- /snippet -->

Вызывайте `begin_frame` перед записью и `end_frame` после отправки, как показано выше, и передайте
таймер в `draw_frame`. Результат можно прочитать в любой момент:

<!-- snippet: docs/examples/sdk/shapes/main.cpp#times -->
```cpp
for (const render::PassTime& time : timer.times()) std::printf("sdk-shapes: GPU: %s %.3f ms\n", time.name, time.ms);
```
<!-- /snippet -->

Время приходит с опозданием в несколько кадров, потому что таймер никогда не ждёт GPU. Участки самого
движка называются `draw`, ваши проходы — так, как вы их назвали. Таймер хранит указатель на имя, а не
копию: берите строковый литерал или строку, которая живёт не меньше таймера. `frame_ms()` — время от
начала первого измеренного прохода до конца последнего, вместе с паузами. Прохода, который только чистит и ничего не рисует, в списке может не быть:
некоторые GPU не дают ему времени.

Если GPU не умеет мерить время, `init` возвращает `false`, список остаётся пустым, а кадр рисуется как
обычно. Сам `init` занимает не меньше 100 мс: он сверяет часы GPU с часами компьютера. Проходы compute не
меряются.

`unmeasured()` считает проходы текущего кадра, которым не хватило места, а `times()` относится к более
раннему кадру. Либо проходов больше, чем вы попросили, либо таймер ещё ждёт прошлые кадры. Второе
обычно, когда GPU отстаёт на два кадра и больше: часть кадров не меряется, а `times()` хранит последний
результат. Закрывайте таймер раньше устройства.
