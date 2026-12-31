#!/usr/bin/env bash
set -uo pipefail

ROOT=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
export DOCS_FIXTURE_SELF="$ROOT"
. "$ROOT/scripts/release_lib.sh"
. "$ROOT/scripts/docs_pairs_lib.sh"
. "$ROOT/scripts/docs_content_lib.sh"
. "$ROOT/scripts/docs_fixture_lib.sh"

BAD=0
FIX=$(mktemp -d)
trap 'rm -rf "$FIX"' EXIT

expect() {
  local want="$1" name="$2" fn="$3" text="$4" tree="$FIX/$2" out rc=0
  docs_fixture_tree "$tree" >/dev/null || exit 1
  printf '\n```cpp\nrun([&](Encoder encoder) {});\nrun([&](Color #1) {});\n```\n%s\n' "$text" >> "$tree/docs/en/index.md"
  out=$("$fn" "$tree" 2>&1) || rc=$?
  if [ -z "$want" ] && [ "$rc" = 0 ]; then
    echo "docs-code-selftest: OK   $name"
  elif [ -n "$want" ] && [ "$rc" = 1 ] && grep -qF "$want" <<< "$out"; then
    echo "docs-code-selftest: OK   $name"
  else
    printf 'docs-code-selftest: FAIL %s, rc %s\n%s\n' "$name" "$rc" "$out" >&2
    BAD=1
  fi
}

expect "" code-is-not-a-link assert_docs_links_live ""
expect "" code-is-not-an-anchor assert_docs_anchors_live ""
expect "" live-anchor-of-this-page assert_docs_anchors_live "[x](#docs)"
expect "nowhere.md" dead-link-after-code assert_docs_links_live "[x](nowhere.md)"
expect "nowhere" dead-anchor-of-this-page assert_docs_anchors_live "[x](#nowhere)"
expect "nowhere" dead-anchor-of-a-named-page assert_docs_anchors_live "[x](index.md#nowhere)"

if [ "$BAD" != 0 ]; then echo "docs-code-selftest: FAIL" >&2; exit 1; fi
echo "docs-code-selftest: PASS"
