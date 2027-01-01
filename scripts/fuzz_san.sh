#!/usr/bin/env bash
set -uo pipefail

ROOT=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
cd "$ROOT" || exit 1
BIN=${1:-build-san}/fuzz_readers
JOBS=${2:-$(getconf _NPROCESSORS_ONLN)}
[ -x "$BIN" ] || { echo "fuzz-san: FAIL — нет $BIN"; exit 1; }
SEEDS=$(sed -n '/^constexpr uint64_t SEEDS\[\]/,/^};/p' tests/fuzz/fuzz_readers.cpp | grep -oE '0x[0-9a-f]+|[0-9]+ull' | sed 's/ull$//')
WANT=$(grep -c . <<<"$SEEDS")
[ "$WANT" -ge 8 ] || { echo "fuzz-san: FAIL — зёрен прочитано $WANT, нужно не меньше 8"; exit 1; }
LOGS=$(mktemp -d)
trap 'rm -rf "$LOGS"' EXIT

"$BIN" --selftest --cases 200 >"$LOGS/canary" 2>&1
if grep -q "the canary survived" "$LOGS/canary" ||
    ! grep -qE "AddressSanitizer: (heap-buffer-overflow|container-overflow)" "$LOGS/canary"; then
    tail -20 "$LOGS/canary"
    echo "fuzz-san: FAIL — канарейка не поймана, санитайзер в этой сборке не работает"
    exit 1
fi

xargs -P "$JOBS" -I{} sh -c '"$1" "$2" >"$3/seed-$2" 2>&1' _ "$BIN" {} "$LOGS" <<<"$SEEDS"
rc=$?
passed=0
for seed in $SEEDS; do
    if grep "\[fuzz\] PASS targets=27 seeds=1 " "$LOGS/seed-$seed"; then
        passed=$((passed + 1))
    else
        echo "fuzz-san: зерно $seed"
        tail -40 "$LOGS/seed-$seed"
    fi
done
if [ "$rc" -ne 0 ] || [ "$passed" -ne "$WANT" ]; then
    echo "fuzz-san: FAIL — прошло $passed из $WANT"
    exit 1
fi
echo "fuzz-san: PASS — зёрен $passed, канарейка поймана"
