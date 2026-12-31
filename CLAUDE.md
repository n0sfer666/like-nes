# like-nes — правила репозитория

Контекст проекта: [`.context/`](.context/) (README, stack, architecture, conventions, specs,
decisions, notes). Читать перед началом любой задачи. Стиль кода —
[`.context/conventions.md`](.context/conventions.md).

## Ветки

| Ветка | Роль | Правила |
|---|---|---|
| `main` | Дефолтная, релизная. Отражает подтверждённое состояние движка. | Прямые коммиты **запрещены**. Только merge из PR. |
| `dev` | Рабочая: код, PoC, проверка гипотез, промежуточные коммиты. | Коммитим сюда. Может быть шумной. |

Фича-ветки (`feat/*`, `fix/*`, `poc/*`) — по желанию, от `dev`, вливаются в `dev`.
Долгоживущих параллельных веток не заводить: одна линия `dev` → `main`.

## Раунд → PR

**Раунд** = завершённая веха: закрытая спека из roadmap, отдельная вертикаль PoC,
или согласованный блок работ с зафиксированным DoD.

После **каждого раунда** — обязательно PR `dev` → `main`:

1. Проверки пройдены, CI зелёный на всех 3 ОС (`.github/workflows/ci.yml`).
2. `.claude/.verify-state.json` и `.claude/.review-state.json` — свежие, `result: pass`.
3. `gh pr create --base main --head dev` — заголовок в стиле conventional commits,
   тело: что сделано / DoD и как проверено / ссылки на спеку и ADR.
4. Merge (по умолчанию `--squash` не использовать — история раундов линейная и осмысленная,
   merge-commit сохраняет границу раунда).
5. После merge — `git checkout dev && git merge main` (синхронизация), продолжаем работу.

Промежуточные коммиты внутри раунда в `main` не попадают отдельно — только через PR раунда.

## SDK — граница движка (ADR 0021)

Игра отвечает за цикл драки, прыжок, бросок, волны врагов, цепочки ударов и ИИ с жетонами атаки.
SDK предоставляет физику, расписание
систем, корутины и циклы, клипы и шкала времени, реплей и откат, камера с политиками, тайлмап,
параллакс, ввод (раскладки, профили падов, тач). Новое в `engine/` проходит вопрос «понадобится ли
это игре другого жанра как есть?» — нет → в `games/<игра>/`. Граница и разбор старого —
[`engine/framework/README.md`](engine/framework/README.md), правило 7.

## Ручная проверка владельцем (правило 18 глобального CLAUDE.md)

Владелец гоняет живое железо сам: **macOS**, **Linux** (Nobara, evdev, X11 и Wayland) и
**Windows** (MSVC, XInput) — плюс реальные пад, мышь, трекпад, наушники. VM тут не предлагать:
половина находок этих раундов (Wayland-поверхность, знак сырой оси Y, шум покоящегося XInput)
недостижима ни на раннере, ни в виртуалке.

Артефакты этой проверки — **код задачи, а не документация «потом»**:
[`docs/owner-verification.md`](docs/owner-verification.md) (сценарии гейтов, каждый закрытый — с
баннером `Closed` и уликами), [`docs/owner-setup.txt`](docs/owner-setup.txt) (чистая машина →
прогон, с ОЖИДАЕМЫМ выводом построчно), [`docs/first-run.md`](docs/first-run.md),
[`scripts/win-dev.bat`](scripts/win-dev.bat) (обёртка, владеющая vcvars),
`scripts/owner_check.sh`. Меняется поведение или имя цели — процедура
обновляется **в том же коммите**: устаревший сценарий не падает, он молча проверяет вчерашний код.
Так уже было — `./build/game_sidescroller` в runbook'е без шага сборки этой цели.

## Повестка (agenda)

Раз в неделю, **в воскресенье** (или первой задачей после него, если воскресенье пропущено), —
запись `~/wiki/dev-log/like-nes/agenda/<YY-MM-DD>-<о-чём-неделя>.md`: готовность в % с основанием,
что готово на 100%, 3-5 трудностей, 2-4 предложения с ценой. **Кратко — требование**: экран, а не
простыня; разбор живёт в `.context/` и dev-log, повестка на них ссылается. Первая (`26-09-23-baseline.md`)
полная, каждая следующая — ДИФФ к предыдущей, со ссылкой на неё, когда для ссылки есть причина
(закрылось то, что там стояло; вернулось то, что там закрыли; цифра сдвинулась не туда). Пункт,
ждущий решения владельца, ссылается на `~/wiki/dev-log/like-nes/checks/<спека>.md`. Задним числом
повестки не пишутся. Формат целиком — `agenda/README.md`.

## Гейты

Устройство каждого гейта, история его находок и позитивный контроль живут своим файлом в
[`.context/gates/`](.context/gates/). **Задача трогает гейт — открыть его файл до кода.**

Сюда идёт только то, что нужно в каждом запросе: этот файл грузится в КАЖДЫЙ запрос. Описания
гейтов, выросшие в нём до 211 KB (≈ 60k токенов), к 2026-09-15 оставляли на работу ~35k контекста —
авто-компакт каждые 10–30 запросов. **Описание нового гейта пишется в `.context/gates/<гейт>.md`, а
сюда — одна строка таблицы.**

Перед КАЖДЫМ коммитом обязательны `types` и `lint` из [`.context/checks.json`](.context/checks.json):
их читает pre-commit hook, и без зелёного прогона коммит запрещён. Сборка — ноль ошибок и ноль
предупреждений; предупреждение не глушится `-Wno-…`, скрипты зовутся через `bash`, а не по exec-биту.

| гейт | команда | когда | файл |
|---|---|---|---|
| сборка без предупреждений | `bash scripts/build_check.sh` | коммит | [build](.context/gates/build.md) |
| линтер workflow | `python3 scripts/ci_lint.py` | коммит | [ci-lint](.context/gates/ci-lint.md) |
| все тесты сборки | `python3 scripts/ci_tests.py [--build <каталог>]` | CI × 3 ОС · preflight | [ci](.context/gates/ci.md) |
| санитайзеры, фаззер под ними, повторяемость | `bash scripts/san_build.sh` · `bash scripts/fuzz_san.sh` · `bash scripts/repro_build.sh` | CI на PR в `main` | [ci](.context/gates/ci.md) |
| бюджет длины файлов | `python3 scripts/line_budget.py` | коммит | [line-budget](.context/gates/line-budget.md) |
| кодировка на швах процесса | `python3 scripts/check_py_utf8.py` | коммит | [py-utf8](.context/gates/py-utf8.md) |
| форма запуска python на швах | `python3 scripts/check_py_seam.py` | коммит | [py-seam](.context/gates/py-seam.md) |
| выбор bash на швах процесса | `python3 scripts/posix_bash_selftest.py` | preflight | [posix-bash](.context/gates/posix-bash.md) |
| документация en/ru | `bash scripts/check_docs.sh` | коммит | [docs](.context/gates/docs.md) |
| код в документации | `bash scripts/check_docs_snippets.sh` · `bash scripts/check_docs_examples.sh <каталог>` | коммит · preflight | [docs-examples](.context/gates/docs-examples.md) |
| установка на чистой машине | `bash scripts/check_docs_start.sh [--live]` | коммит · `--live` руками | [docs-start](.context/gates/docs-start.md) |
| список ручных гейтов | `bash scripts/check_owner_gates.sh` | коммит | [owner-gates](.context/gates/owner-gates.md) |
| скрипт чистой машины §15/§16 | `bash scripts/clean_check_selftest.sh` · `powershell -File scripts/clean_check_selftest.ps1` · `make owner-import ARGS=<отчёт>` | preflight · ps1 — на Windows руками | [clean-check](.context/gates/clean-check.md) |
| константы FNV в примитивах | `python3 scripts/check_hash_seam.py` | коммит | [hash-seam](.context/gates/hash-seam.md) |
| симуляция драки без float | `python3 scripts/check_sim_float.py` | коммит | [sim-float](.context/gates/sim-float.md) |
| состав SDK | `python3 scripts/check_sdk_composition.py` | коммит | [sdk-composition](.context/gates/sdk-composition.md) |
| отчёт о кадрах В7 | `python3 scripts/frame_stats_verdict.py --selftest` · `[--budget] <log>` | preflight · замер руками | [frame-stats](.context/gates/frame-stats.md) |
| файловый ввод-вывод за швом | `python3 scripts/check_fs_seam.py` | коммит | [fs-seam](.context/gates/fs-seam.md) |
| покрытие строк/алфавитов шрифтом | `framework_strings_test` · `framework_strings_limits_test` · assetc | CI × 3 ОС · санитайзеры на PR · бейк | [ui-text](.context/gates/ui-text.md) |
| видимый текст экранов только из strings | `python3 scripts/check_ui_text.py --selftest` · `--strings <tsv> --screens <cpp…>` | коммит · CI (`lint`) · screens с #29 | [ui-text](.context/gates/ui-text.md) |
| заголовки чужих целей голым уникальным именем | `python3 scripts/check_include_seam.py` | коммит | [include-seam](.context/gates/include-seam.md) |
| лицензии чужих ассетов игр | `python3 scripts/check_asset_licenses.py [--write]` | коммит | [asset-licenses](.context/gates/asset-licenses.md) |
| бюджет ассетов игры 30 МиБ | `python3 scripts/check_asset_budget.py` | коммит | [asset-budget](.context/gates/asset-budget.md) |
| читатели секций держат битый файл | `./build-full/fuzz_readers` | preflight | [fuzz-readers](.context/gates/fuzz-readers.md) |
| инварианты дерева, копии признака обхода | `bash scripts/tree_invariants.sh` · `python3 scripts/check_tree_roots.py` | коммит | [preflight](.context/gates/preflight.md) |
| пин wasmtime C-API в deps/ | `bash scripts/check_wasmtime_pin.sh` | preflight | [wasmtime-pin](.context/gates/wasmtime-pin.md) |
| пин wgpu-native по релизу upstream | `bash scripts/check_wgpu_pin.sh [<build>]` · конфигурирование | preflight | [wgpu-pin](.context/gates/wgpu-pin.md) |
| минимальный потребитель установленного SDK | [docs/examples/sdk](docs/examples/sdk/) | локальная приёмка | [sdk-composition](.context/gates/sdk-composition.md) |
| синтетический потребитель установленного SDK | `python3 scripts/check_sdk_probe.py --engine-build build` | CI × 3 ОС · preflight | [sdk-probe](.context/gates/sdk-probe.md) |
| эффекты игры против установленного SDK | `python3 scripts/check_sdk_materials.py --engine-build build` | CI × 3 ОС · preflight | [sdk-materials](.context/gates/sdk-materials.md) |
| релизный пакет | `bash scripts/check_release.sh` | preflight | [release](.context/gates/release.md) |
| пакет Linux с машины macOS | `bash scripts/check_release_container.sh [--live]` | preflight · `--live` руками | [release-container](.context/gates/release-container.md) |
| образ macOS | `bash scripts/check_release_dmg.sh` | preflight | [release-dmg](.context/gates/release-dmg.md) |
| образ Linux | `bash scripts/check_release_appimage.sh` | preflight | [release-appimage](.context/gates/release-appimage.md) |
| установщик Windows | `bash scripts/check_release_msi.sh` | preflight | [release-msi](.context/gates/release-msi.md) |
| пакет Windows без VC++ Redistributable | `bash scripts/check_release_crt.sh` | preflight | [release-crt](.context/gates/release-crt.md) |
| всё до CI | `bash scripts/preflight.sh` | руками, не перед push | [preflight](.context/gates/preflight.md) |
| аудит чужим компилятором | `python3 scripts/tu_sweep.py <каталог>` | руками | [tu-sweep](.context/gates/tu-sweep.md) |
| прогоны CI коммита | `bash scripts/ci_watch.sh [<sha>]` | после push | [ci-watch](.context/gates/ci-watch.md) |

У каждого гейта своя самопроверка на сломанных фикстурах (`--selftest` или `*_selftest.*`) — её
команды и число контролей в файле гейта.

## Коммиты

Conventional commits, английский: `feat(scope): …`, `fix(ci): …`, `docs: …`.
Без AI-подписей и `Co-Authored-By`. Не коммитить код, не прошедший линтер/типы/сборку.

**Каждый коммит — `git commit -s`.** Подпись DCO судит job `lint` в `ci.yml` на каждый push;
забытая подпись чинится единственным
способом — rebase + force-push, то есть переписыванием ВСЕХ SHA ветки и всех ссылок на них в
`.context/`, dev-log и теле PR. Так уже было 2026-09-23: 26 коммитов, 65 протухших ссылок.
Локально то же утверждение проверяет `bash scripts/check_dco.sh` (первый этап preflight).

## Экономия времени на CI проверках

Решение владельца 2026-12-31: **что CI сделает после push, локально заранее не гонять.**

1. Перед коммитом — `types`, `lint` и тесты того, что менялось. Затем сразу commit и push.
2. `scripts/preflight.sh`, полный прогон тестов и проход чужим компилятором перед push не запускать.
3. После push — `bash scripts/ci_watch.sh` в фоне, работа идёт дальше. CI красный → исправление
   отдельным коммитом.
4. Гейт, которого в CI нет (в таблице «preflight» без «CI»), запускать поимённо, если задача его трогает.

## Push (переопределяет правило 11 глобального CLAUDE.md)

**`git push` в `dev` и фича-ветки — без спроса**, сразу после проверенного коммита. Решение
владельца от 2026-08-10: в этом репозитории единственный способ узнать про MSVC `/W4`, поведение
git-bash на Windows-раннере и lavapipe — прогон CI, а ожидание апрува на push просто отодвигает
находку на несколько часов, ничего не защищая. Проверенный коммит без прогона — это незаконченная
проверка, а не готовая работа.

Границы остаются: **push в `main` запрещён** (только merge из PR раунда), `--force`/`--force-with-lease`
по чужой истории — по-прежнему с явного разрешения, и правило 12 сильнее этого разрешения —
непроверенное не пушится, потому что не коммитится.
