# B-Minor compiler (group 1)

Hriddhiman Sardar, Adriano Marcelo Vilarga Corbelino II, Jegannarayanan Sivakasiulaganathan, Conor Quinn, Lavish Kumar

## Building

```sh
make            # builds ./bminor
make clean      # removes everything make built
make zip        # Group1_CC_A6.zip: sources, tests and this README
```

On macOS, `commandlinetools` may put an old bison (2.x) on your path and at `/usr/bin/bison`. Pass bison 3.x to `make`:

```sh
make BISON=/opt/homebrew/opt/bison/bin/bison
make test_scan BISON=/opt/homebrew/opt/bison/bin/bison
```

## Tests

Each recipe builds `bminor` first.

```sh
make test_scan        # scanner
make test_parse       # parser
make test_print       # pretty-printer
make test_typecheck   # name resolution and type checking
make test_run         # a5: compile, link, run and check tests/codegen/good*.bminor
make test_opt         # a6: tests/codegen with -O, and tests/optimize without and with -O
make opt_report       # a6: instructions generated with and without -O
```

We renamed `tests/parser` to `tests/parse` to match the `--parse` flag.

## Code generation (a5)

```sh
./bminor --codegen program.bminor program.s     # x86-64 assembly (gnu syntax)
gcc -no-pie program.s library.c -o program      # link with the runtime library
```

Target: x86-64 Linux, System V ABI (e.g. the cs lab servers). Link with `-no-pie`: globals are written as absolute addresses.

- Values live in scratch registers `%rbx %r10-%r15` (variables, parameters and array elements are 8 bytes).
- Calls follow the System V ABI (6 integer registers, `%xmm0-7` for doubles, rest on the stack, 16-byte aligned), so B-Minor can call C functions (e.g. `printf`).
- Doubles: IEEE 754, computed with sse (`print` uses `%g`).
- Arrays: `[length][element 0][element 1]...` (value: pointer to element 0); `#a` reads the length; `array` indexes are bounds-checked at runtime (bad index: error, exit 1); `carray` is unchecked.
- `&&` and `||` short-circuit; `x++` returns the old value.
- Unsupported: arrays of arrays.

## Optimizations (a6)

```sh
./bminor --codegen program.bminor program.s -O   # optimized assembly
./bminor --print program.bminor -O               # the program after -O (shows every rewrite)
```

`-O`, anywhere on the command line, rewrites the ast before codegen; `main.c` repeats the passes until nothing changes:

- Constant folding (`cfold.c`): operators on literals, e.g. `2 * 3 + 14` -> `20`, `1 < 2` -> `true`.
- Algebraic identities (`cfold.c`): `x + 0`, `x * 1` -> `x`, `x * 0` -> `0`, `x ^ 2` -> `x * x`.
- Double negation (`cfold.c`): `-(-x)` -> `x`, `!(!b)` -> `b`.
- Dead branch elimination (`dead_branch_elim.c`): `if (true) A else B` -> `A`, `for (init; false; next) body` -> `init`.
