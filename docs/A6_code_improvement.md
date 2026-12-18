---
title: "a6: code improvement"
subtitle: "COMP.5340 compiler construction, fall 2026 (group 1)"
date: "december 18, 2026"
---

**group 1:** Hriddhiman Sardar, Adriano Marcelo Vilarga Corbelino II, Jegannarayanan Sivakasiulaganathan, Conor Quinn, Lavish Kumar

# summary

`-O` rewrites the ast after typechecking (before codegen or `--print`). all rewrites live in `cfold.c`; codegen is unchanged, so every rewrite is visible with `--print -O`. the walk is bottom-up (children before their parent), so a chain like `-(3 + 4)` (`3 + 4` -> `7`, then `-7`) folds in a single pass; `main.c` still repeats the walk until nothing changes, so a future rewrite that enables work elsewhere in the tree is picked up without extra code.

on the test programs, `-O` removes 248 of 5418 instructions (4.6%) overall and 21% on the `-O` tests, every program prints the same output with and without `-O`, and `-O` adds no memory errors under valgrind.

# usage

```sh
./bminor --codegen program.bminor program.s -O   # optimized assembly
./bminor --print program.bminor -O               # the program after -O (shows every rewrite)
make test_opt                                    # tests with -O (optimize tests: without and with)
make opt_report                                  # instructions generated with and without -O
```
# passes

## constant folding

operators whose operands are all literals become a literal:

- integers: `2 * 3 + 14` -> `20`, `(10 - 4) / 2` -> `3`, `-(3 + 4)` -> `-7`, `+5` -> `5`, `7 % 3` -> `1`, `7 % -3` -> `1`
- comparisons (`<` `<=` `>` `>=` `==` `!=` on integers, chars, booleans and doubles): `1 < 2` -> `true`, `'a' == 'b'` -> `false`, `true != false` -> `true`
- `!` on a literal: `!true` -> `false`
- a literal left side decides `&&` and `||`: `true && b` -> `b`, `false && g()` -> `false`, `true || g()` -> `true` (`g` is not called, just as short-circuiting would skip it at run time)
- parentheses around a literal, a name or another parenthesis: `(5)` -> `5`, `("s")` -> `"s"`, `(x)` -> `x`, `((x))` -> `x`; other parentheses are kept so `--print -O` stays readable

the result must match what the program would compute at run time:

- integers wrap like the hardware: `9223372036854775807 + 1` -> `-9223372036854775808`. the folder does the arithmetic on unsigned 64-bit values because signed overflow is undefined behavior in c, so folding with `long long` could make the compiler itself misbehave
- division and modulo are not folded when they would trap (`1 / 0`, `LLONG_MIN / -1`, both of which make `idivq` raise SIGFPE): folding them would turn a crash into a value (and would be undefined behavior in the compiler)
- `/` and `%` round toward zero like `idivq` (`7 % -3` -> `1`, `5 / 2` -> `2`)
- comparisons with NaN are not folded (`0.0 / 0.0 < 1.0` is left to run time)

## double negation

`-(-x)` -> `x` and `!(!b)` -> `b`, with or without the parentheses. the parser puts a parenthesis node between the two operators, so the rule looks through any number of them: `((-(-y)))` -> `y`. `!(!(!c))` -> `!c`. this works for any operand (`-(-f(x))` -> `f(x)`), because only the two negations are removed and the operand is still evaluated.

# codegen improvements (always on)

these are in the code generator, so they apply with and without `-O`:

- **two-operand `imulq`:** `a * b` is one `imulq %left, %right` instead of the usual `movq left, %rax` / `imulq right` / `movq %rax, result`. that is one instruction instead of three, and it leaves `%rax` and `%rdx` alone
- **constant global initializers:** folded at compile time with the same rules (`g: integer = -5;`, `g: integer = 2 * 3;`) and written as a single `.quad` (integers, booleans, chars, double bit patterns, or the address of a string in `.rodata`), so no code runs at startup to initialize globals

# testing

- `make test_opt` builds and runs every `tests/codegen` program with `-O` and checks its output and exit code against the same `.expected` file as without `-O`, so the whole a5 suite (26 programs) is a regression test for the optimizer
- each `tests/optimize` program must print its `.expected` output both without and with `-O`, and `--print -O` must print exactly its `.print` file, so each rewrite (and each case that must *not* fold) is pinned down
  - `good1`: integer folding, wrapping, `/` and `%` with negative operands, parentheses, `&&`, `||`, comparisons, plus a function that must keep `1 / 0` and `LLONG_MIN / -1` unfolded and one comparison with NaN that must stay
  - `good2`: `-(-x)` and `!(!x)` on integers, doubles and booleans, with nested parentheses and an odd number of `!`


# results

`make opt_report` counts the instructions in the generated assembly (lines that are not labels or directives), per program, without and with `-O`. it lists only the programs that changed; the total covers all 28.

```
program                                 plain       -O    saved
tests/optimize/good1.bminor               445      357       88
tests/optimize/good2.bminor               151      114       37
tests/codegen/good2.bminor                 21       19        2
tests/codegen/good20.bminor               707      641       66
tests/codegen/good21.bminor               452      447        5
tests/codegen/good22.bminor              1145     1141        4
tests/codegen/good24.bminor                75       74        1
tests/codegen/good25.bminor              1014      976       38
tests/codegen/good3.bminor                 21       19        2
tests/codegen/good4.bminor                 24       19        5
total (all programs)                     5418     5170      248
```

the `tests/codegen` programs were written for a5 and not with `-O` in mind; even so, `-O` finds something to remove in 8 of the 26 programs.

a fold saves more than the arithmetic. for example:

```c
print 2 * 3 + 14, " ", -(-x), " ", 1 < 2, " ", false && g(), "\n";
```

after `-O` this is `print 20, " ", x, " ", true, " ", false, "\n";`, and the assembly drops from 125 to 103 instructions:

| expression    | without `-O`                                                     | with `-O`        |
|---------------|------------------------------------------------------------------|------------------|
| `2 * 3 + 14`  | 3 loads, `imulq`, `addq`                                         | `movq $20, %rbx` |
| `-(-x)`       | load, `negq`, `negq`                                             | load             |
| `1 < 2`       | 2 loads, `cmpq`, `jge`, 2 `movq`, `jmp`, 2 labels                | `movq $1, ...`   |
| `false && g()`| load, `cmpq`/`je`, save `%r10`/`%r11`, `movl`, `call g`, restore, 2 `movq` | `movq $0, ...`   |

the last row removes a whole function call, along with saving and restoring the registers around it.

# not done yet

- arithmetic on double literals (`1.5 * 2.0`); only comparisons of doubles fold
- algebraic identities with a non-literal operand: `x + 0`, `x - 0`, `x * 1`, `x / 1`, `x % 1`, `x * 0` (only when `x` has no side effects)
- `^`: folding `2 ^ 3`, and `x ^ 1` -> `x`, `x ^ 2` -> `x * x` (the run-time `^` is a loop)
- constant conditions in `if` and `for` (`if (true)`), and removing the branch that can never run

