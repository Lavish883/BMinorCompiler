#!/bin/sh
# usage: $0 BINARY DIR...
# for every good*.bminor in DIR: instructions in the generated assembly (lines that are
# not labels or directives) without and with -O
binary=$1; shift
tmp=$(mktemp -d) || exit 1
trap 'rm -rf "$tmp"' EXIT
count() { grep -v -E '^[[:space:]]*($|\.|[A-Za-z_.$][A-Za-z0-9_.$]*:)' "$1" | wc -l | tr -d ' '; }
printf '%-36s %8s %8s %8s\n' "program" "plain" "-O" "saved"
total_plain=0; total_opt=0
for dir in "$@"; do
    for f in "$dir"/good*.bminor; do
        [ -f "$f" ] || continue
        "$binary" --codegen "$f" "$tmp/plain.s" > /dev/null 2>&1 || continue
        "$binary" --codegen "$f" "$tmp/opt.s" -O > /dev/null 2>&1 || continue
        p=$(count "$tmp/plain.s"); o=$(count "$tmp/opt.s")
        total_plain=$((total_plain + p)); total_opt=$((total_opt + o))
        [ "$p" -ne "$o" ] && printf '%-36s %8d %8d %8d\n' "$f" "$p" "$o" $((p - o))
    done
done
printf '%-36s %8d %8d %8d\n' "total (all programs)" "$total_plain" "$total_opt" $((total_plain - total_opt))
