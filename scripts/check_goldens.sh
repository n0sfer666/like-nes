#!/usr/bin/env bash
# Продукты сборки против ЛИТЕРАЛОВ: две проверки, у каждой свой вопрос.
#
#   debug   — голден физики совпадает в Debug и в Release (инвариант 1 спеки #15);
#   bundle  — `library.bundle` (спека #18) сверен с независимым бейком.
# Голдены ядра (гейт 2 спеки #11) вместе со всеми тестами гоняет `scripts/ci_tests.py`: литералы
# живут в его таблице, второй копии здесь нет.
# Зовётся по ОДНОМУ имени (`check_goldens.sh debug|bundle`), как `tree_invariants.sh`: имя упавшей
# проверки обязано быть в логе. `all` гоняет обе и не даёт первой упавшей скрыть вторую.
#
# `build-ci` здесь не создаётся: его делает этап preflight, и промах каталога — ошибка, а не
# пропуск. `debug` конфигурирует и собирает `build-debug` сам (`check_debug_golden.sh`), потому что
# каталог под -O0 больше никому не нужен.
set -uo pipefail

ROOT=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
cd "$ROOT" || exit 1

verify_bundle() {
    cmake --build build-ci --config Release --target like_nes_sdk_library || return 1
    bash scripts/check_library_bundle.sh build-ci/assetc build-ci/sdk/Release/library.bundle
}

case ${1:-all} in
    debug)  bash scripts/check_debug_golden.sh ;;
    bundle) verify_bundle ;;
    all)
        rc=0
        bash scripts/check_debug_golden.sh || rc=1
        verify_bundle || rc=1
        exit $rc
        ;;
    *)
        echo "использование: $0 debug|bundle|all" >&2
        exit 2
        ;;
esac
