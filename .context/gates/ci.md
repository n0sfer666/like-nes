# CI — `.github/workflows/ci.yml`

Решение владельца 2026-12-26: в CI только критичное. Прежний `ci.yml` (3538 строк, 35–60 минут)
удалён в ноябре. Остальное — в `scripts/preflight.sh` или в списке пробелов ниже.

| job | когда | что | ОС |
|---|---|---|---|
| `build` | каждый push, кроме `main`; PR в `main` | сборка дерева без предупреждений, все тесты, [синтетический потребитель](sdk-probe.md) и [эффекты](sdk-materials.md) против установленного SDK | 3 |
| `lint` | каждый push, кроме `main`; PR в `main` | `lint` из `checks.json`, подпись DCO | Linux |
| `sanitizers` | PR в `main`, вручную | дерево с ASan/UBSan на clang, все тесты, фаззер по 8 зёрнам | Linux |
| `reproducible` | PR в `main`, вручную | две сборки по разным путям, побайтное сравнение | Linux |

- Новый push отменяет прошлый прогон той же ветки. Правки только `.md` и `.context/` CI не запускают.
- PR в `main` гоняет все четыре job'а, хотя push уже прошёл: push с одними доками прогона не
  создаёт, а пропущенный job GitHub считает успешным — красный код проехал бы в `main`.
- PR в `dev` из своей ветки не гоняет ничего (это сделал push), из форка — `build` и `lint`.
- Долгие job'ы до PR: `gh workflow run ci.yml --ref <ветка>`.
- **Имена job'ов — контракт с защитой `main`.** Ruleset GUARD требует шесть чеков по имени: `build and test (…)`
  для трёх ОС, `tree rules and DCO`, `ASan, UBSan and fuzzing`, `reproducible build`. Переименованный job оставляет
  PR ждать чек, который никто не пришлёт: так PR #64 нельзя было смержить при зелёном CI. Меняется имя — ruleset
  правится вместе с ним, с разрешения владельца.

## Чего больше не проверяет никто

Ни CI, ни preflight; до 2026-11-16 это делал прежний `ci.yml`:

- TSan (аудио, ввод) и ASan на Windows (`clang-cl`);
- плагины с `-DPLUGIN_FORCE_DLCLOSE`;
- `clean_check_selftest.ps1` — нужен Windows, запускается руками;
- `audio_seam` — кормился командой `assetc --audio`, её больше нет; декодер и устройство судят
  `audio_music_*_test`;
- `ide_ipc_bench` — замер, вывод которого принят в ADR 0007;
- `asset_transcode_test` — нужен бандл с атласом KTX2, он ушёл вместе со старыми играми;
- песочница WASM на macOS и Windows: wasmtime качает только `sanitizers`.

## Раннер тестов — `scripts/ci_tests.py`

```
python3 scripts/ci_tests.py                    # build/, все тесты параллельно
python3 scripts/ci_tests.py --build build-san --timeout 300
python3 scripts/ci_tests.py --selftest         # сломанные фикстуры вердикта
```

Список берётся из графа ninja: каждая цель `*_test` запускается сама, новый тест в таблицу
дописывать не нужно. В `ci_tests_table.py` — только исключения: аргументы, эталонные хеши,
последовательный запуск (звук и замеры) и пропуски с причиной. Зелёный тест = код 0 **и** `PASS`
(или строки из таблицы) в выводе. Ноль тестов или запись таблицы, которой нет в сборке, — провал.
Перепин голдена — в этой таблице.

Собранные, но не запускаемые программы раннер перечисляет строкой; пропуски печатает с причиной.
`--require a,b` делает необязательную цель обязательной: `sanitizers` так требует тесты WASM.

## Санитайзеры

- `bash scripts/san_build.sh build-san`, затем раннер и `bash scripts/fuzz_san.sh build-san`.
- `fuzz_san.sh` сначала требует, чтобы дырявая цель упала с отчётом ASan, и только потом гоняет
  зёрна; список зёрен читает из `fuzz_readers.cpp`.
- Весь C в дереве чужой, поэтому C собирается с `-fno-sanitize=function`: flecs зовёт колбэки C++ через
  приведённый указатель (`serialize_value.c:176`), и clang на Linux ронял на этом пять тестов IDE. Наш
  C++ проверяется полностью. Apple clang эту проверку не включает — на macOS находка не видна.
- `abort_on_error=1` в `sanitizers`: на Linux ASan по умолчанию выходит с кодом 1, и
  `platform_process_test` не отличает аварию ребёнка от выхода. На macOS `abort` — умолчание.
- На macOS `audio_music_rt_test` под ASan падает до `main`: подмена `pthread_mutex_lock` через dyld
  срабатывает раньше инициализации ASan. На Linux подмена другая (`--wrap`), судит CI.

## Повторяемость

`bash scripts/repro_build.sh [-D…]` — цель `like_nes_sdk`, сравниваются все `.o`, `.a` и `assetc`.
Разный набор файлов или ноль сравнённых — провал (`--selftest`).
