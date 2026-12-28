#!/usr/bin/env bash
set -uo pipefail

owner_import_collect() {
    local report=$1 out=$2 name from p homes
    name=$(basename "$report" .txt)
    from=$(dirname "$report")
    case $name in
        clean-check-?*) ;;
        *) echo "owner-import: $report is not a clean-check-<os>-<time>.txt report" >&2; return 1 ;;
    esac
    [ -f "$report" ] || { echo "owner-import: no $report" >&2; return 1; }
    homes=$(grep -Eo '(/Users/|/home/|[A-Za-z]:[\\/][Uu]sers[\\/])[^/\\[:space:]]+' "$report" |
        grep -Evx '(/Users/|/home/)runner|[A-Za-z]:[\\/][Uu]sers[\\/]runneradmin')
    if [ -n "$homes" ]; then
        echo "owner-import: $report names a home folder ($(printf '%s\n' "$homes" | head -1)) - it was not masked, nothing is pushed" >&2
        return 1
    fi
    rm -rf "$out"
    mkdir -p "$out"
    cp "$report" "$out/report.txt"
    for p in "$from/$name"-*.png; do
        [ ! -f "$p" ] || cp "$p" "$out/${p#"$from/$name"-}"
    done
}

OWNER_RUN_REF=refs/owner-runs/main

owner_import_publish() (
    out=${1%/} run=$2
    [ -n "$out" ] && [ -d "$out" ] || { echo "owner-import: no report folder '$out'" >&2; exit 1; }
    ! command -v cygpath >/dev/null 2>&1 || out=$(cygpath -m "$out")
    idx=$out.index list=$out.files fetched=refs/owner-runs/fetched
    trap 'rm -f "$idx" "$list"' EXIT
    (cd "$out" && find . -type f | sed 's|^\./||' | sort) > "$list"
    for try in 1 2 3; do
        parent=""
        git fetch -q origin "+$OWNER_RUN_REF:$fetched" 2>/dev/null && parent=$(git rev-parse "$fetched")
        rm -f "$idx"
        [ -z "$parent" ] || GIT_INDEX_FILE=$idx git read-tree "$parent" || exit 1
        sed "s|^|$out/|" "$list" | git hash-object -w --stdin-paths \
            | paste - "$list" | awk -F'\t' -v r="$run" '{ print "100644 " $1 "\t" r "/" $2 }' \
            | GIT_INDEX_FILE=$idx git update-index --add --index-info || exit 1
        commit=$(git commit-tree "$(GIT_INDEX_FILE=$idx git write-tree)" ${parent:+-p "$parent"} \
            -m "owner run $run at $(git rev-parse --short HEAD)" \
            -m "Signed-off-by: $(git config user.name) <$(git config user.email)>") || exit 1
        git push -q origin "$commit:$OWNER_RUN_REF" 2>/dev/null && { printf '%s\n' "$commit"; exit 0; }
        echo "owner-import: push attempt $try rejected, refetching" >&2
    done
    exit 1
)

owner_import_main() {
    local caller=$PWD root a f name out commit rc=0
    root=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
    cd "$root" || return 1
    [ $# -gt 0 ] || { echo "usage: bash scripts/owner_import.sh <clean-check-...txt> ..." >&2; return 2; }
    for a in "$@"; do
        case $a in
            /* | [A-Za-z]:*) f=$a ;;
            *) f=$caller/$a ;;
        esac
        name=$(basename "$f" .txt)
        out=build-owner-run/import/$name
        if owner_import_collect "$f" "$out" && commit=$(owner_import_publish "$out" "$name"); then
            echo "owner-import: pushed $commit to $OWNER_RUN_REF, folder $name"
        else
            echo "owner-import: $a is not published" >&2
            rc=1
        fi
    done
    return $rc
}

if [ "${BASH_SOURCE[0]}" = "$0" ]; then
    owner_import_main "$@"
fi
