#!/usr/bin/env bash
set -uo pipefail

ROOT=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
cd "$ROOT" || exit 1

artifacts() {
    (cd "$1" && find . -type f \( -name '*.o' -o -name '*.a' -o -name assetc \) | LC_ALL=C sort)
}

compare() {
    local a=$1 b=$2 total=0 bad=0 file
    if ! diff <(artifacts "$a") <(artifacts "$b"); then
        echo "repro-build: FAIL — наборы файлов разные"
        return 1
    fi
    while IFS= read -r file; do
        [ -n "$file" ] || continue
        total=$((total + 1))
        cmp -s "$a/$file" "$b/$file" || { echo "  отличается $file"; bad=$((bad + 1)); }
    done < <(artifacts "$a")
    if [ "$total" -eq 0 ] || [ "$bad" -ne 0 ]; then
        echo "repro-build: FAIL — сравнено $total, отличается $bad"
        return 1
    fi
    echo "repro-build: PASS — сравнено $total, все совпали"
}

build() {
    local dir=$1 jobs=$2
    shift 2
    cmake -S . -B "$dir" -G Ninja -DCMAKE_BUILD_TYPE=Release -DAUDIO_MINIAUDIO=OFF \
        -DPLUGIN_UI=OFF -DPLUGIN_WASM=OFF -DINPUT_NATIVE=OFF "$@" &&
        cmake --build "$dir" -j "$jobs" --target like_nes_sdk
}

selftest() {
    local name rc=0
    for name in same changed missing extra empty; do mkdir -p "$WORK/$name/a" "$WORK/$name/b"; done
    for name in same changed missing extra; do
        echo one | tee "$WORK/$name/a/x.o" >"$WORK/$name/b/x.o"
    done
    echo two >"$WORK/changed/b/x.o"
    echo one >"$WORK/missing/a/y.o"
    echo one >"$WORK/extra/b/y.o"
    compare "$WORK/same/a" "$WORK/same/b" >/dev/null || { echo "  одинаковые отбиты"; rc=1; }
    for name in changed missing extra empty; do
        compare "$WORK/$name/a" "$WORK/$name/b" >/dev/null && { echo "  пропущено: $name"; rc=1; }
    done
    [ "$rc" -eq 0 ] && echo "repro-build selftest: PASS" || echo "repro-build selftest: FAIL"
    return "$rc"
}

WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT
if [ "${1:-}" = "--selftest" ]; then
    selftest
    exit
fi

export SOURCE_DATE_EPOCH=1700000000 ZERO_AR_DATE=1
A=$WORK/a
B=$WORK/bbbbbbbbbbbbbbbb
JOBS=$(($(getconf _NPROCESSORS_ONLN) / 2 + 1))
build "$A" "$JOBS" "$@" >"$WORK/a.log" 2>&1 &
first=$!
build "$B" "$JOBS" "$@" >"$WORK/b.log" 2>&1 || { tail -40 "$WORK/b.log"; bad=1; }
wait "$first" || { tail -40 "$WORK/a.log"; bad=1; }
[ "${bad:-0}" -eq 0 ] || { echo "repro-build: FAIL — сборка не прошла"; exit 1; }
compare "$A" "$B"
