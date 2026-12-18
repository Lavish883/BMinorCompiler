#!/bin/sh
# Usage: $0 TEST_DIR ERRORS_ONLY BINARY LIBRARY_C
# environment: BMINOR_FLAGS=-O to compile with optimizations
# an optional goodN.print holds the expected --print -O output
#
# Compiles, links and runs each good*.bminor, comparing its output with goodN.expected:
# stdout, then a last line "[exit N]" (or "[exit *]" for any exit code).
# Without a .expected file, a test only has to run without crashing.

if [ "$#" -ne 4 ]; then
    printf 'Usage: %s TEST_DIR ERRORS_ONLY BINARY LIBRARY_C\n' "$0" >&2
    exit 1
fi

testdir=$1
errors_only=$2
binary=$3
library=$4
CC=${CC:-gcc}
TIMEOUT=${TIMEOUT:-5}

if [ ! -d "$testdir" ]; then
    printf 'Not a directory: %s\n' "$testdir" >&2
    exit 1
fi

workdir=$(mktemp -d) || exit 1
trap 'rm -rf "$workdir"' EXIT

if ! $CC -c "$library" -o "$workdir/library.o"; then
    printf '\033[31m[!!] %s\t does not compile\033[0m\n' "$library"
    exit 1
fi

failed=0

fail() {
    printf '\033[31m[!!] %s\t %s\033[0m\n' "$1" "$2"
    failed=1
}

ok() {
    if [ "$errors_only" != "true" ]; then
        printf '\033[32m[OK]\033[0m %s\t %s\n' "$1" "$2"
    fi
}

for testfile in "$testdir"/good*.bminor
do
    [ -f "$testfile" ] || continue

    asm="$testfile.s.out"
    exe="$testfile.exe.out"
    actual="$testfile.run.out"
    expected="${testfile%.bminor}.expected"

    # goodN.print (optional): the program as printed by --print -O (checks what -O does)
    print="${testfile%.bminor}.print"
    if [ -f "$print" ] && ! "$binary" --print "$testfile" -O 2>&1 | cmp -s - "$print"; then
        fail "$testfile" "--print -O differs from $(basename "$print")"
        continue
    fi

    # BMINOR_FLAGS (e.g. -O) is passed to the compiler
    if ! "$binary" --codegen "$testfile" "$asm" $BMINOR_FLAGS > "$workdir/log" 2>&1; then
        fail "$testfile" "codegen failed: $(head -n 1 "$workdir/log")"
        continue
    fi

    # -no-pie: the generated code uses absolute addresses for globals
    if ! $CC -no-pie -x assembler "$asm" -x none "$workdir/library.o" -o "$exe" > "$workdir/log" 2>&1; then
        fail "$testfile" "assemble/link failed: $(grep -m 1 -i 'error' "$workdir/log")"
        continue
    fi

    timeout "$TIMEOUT" "./$exe" > "$actual" 2> /dev/null < /dev/null
    status=$?

    case $status in
        124)
            fail "$testfile" "timed out after ${TIMEOUT}s"
            continue ;;
        132|134|135|136|139)
            fail "$testfile" "crashed (signal $((status - 128)))"
            continue ;;
    esac

    if [ ! -f "$expected" ]; then
        ok "$testfile" "ran, exit $status (no $(basename "$expected"), output not checked)"
        continue
    fi

    # put [exit ...] on its own line
    if [ -s "$actual" ] && [ -n "$(tail -c 1 "$actual")" ]; then
        echo >> "$actual"
    fi
    if [ "$(tail -n 1 "$expected")" = "[exit *]" ]; then
        printf '[exit *]\n' >> "$actual"
    else
        printf '[exit %d]\n' "$status" >> "$actual"
    fi

    if cmp -s "$expected" "$actual"; then
        ok "$testfile" "output and exit code match"
    else
        fail "$testfile" "differs from $(basename "$expected"); full diff: diff $expected $actual"
        awk 'NR == FNR { e[FNR] = $0; ne = FNR; next }
             { a[FNR] = $0; na = FNR }
             END {
                 n = ne > na ? ne : na
                 for (i = 1; i <= n; i++)
                     if ((i in e) != (i in a) || e[i] != a[i]) {
                         printf "        line %d expected: %s\n", i, (i in e) ? e[i] : "(end of output)"
                         printf "        line %d actual:   %s\n", i, (i in a) ? a[i] : "(end of output)"
                         exit
                     }
             }' "$expected" "$actual"
    fi
done

exit "$failed"
