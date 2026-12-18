---
title: "a6: code improvement"
subtitle: "COMP.5340 compiler construction, fall 2026 (group 1)"
date: "december 18, 2026"
---

**group 1:** Hriddhiman Sardar, Adriano Marcelo Vilarga Corbelino II, Jegannarayanan Sivakasiulaganathan, Conor Quinn, Lavish Kumar

# summary

`-O` rewrites the ast after typechecking (before codegen or `--print`). constant folding and algebraic identities live in `cfold.c`, dead branch elimination in `dead_branch_elim.c`; codegen is unchanged, so every rewrite is visible with `--print -O`. `main.c` runs both passes in one loop until neither changes anything, because each can create work for the other: folding turns `if (1 < 2)` into `if (true)`, and removing a branch can leave more to fold. folding walks the tree bottom-up (children before their parent), so a chain like `-(3 + 4)` (`3 + 4` -> `7`, then `-7`) folds in a single pass; on all 33 test programs, the loop never needs more than one pass that changes something (the second, when there is one, only confirms that nothing is left).

on the test programs, `-O` removes 613 of 6755 instructions (9.1%) overall, 22% on the `-O` tests and 3.9% on the a5 programs, which were not written with `-O` in mind. every program prints the same output with and without `-O`, and under valgrind `-O` causes no invalid reads, writes or frees.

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
- doubles: `1.5 + 2.25` -> `3.75`, `5.0 - 0.5` -> `4.5`, `1.5 * 4.0` -> `6.0`, `7.0 / 2.0` -> `3.5`
- `^` on integers: `2 ^ 10` -> `1024`, `(-2) ^ 3` -> `-8`, `2 ^ (-1)` -> `1`, `3 ^ 41` -> `-420491770248316829` (wraps)
- comparisons (`<` `<=` `>` `>=` `==` `!=` on integers, chars, booleans and doubles): `1 < 2` -> `true`, `'a' == 'b'` -> `false`, `true != false` -> `true`
- `!` on a literal: `!true` -> `false`
- a literal left side decides `&&` and `||`: `true && b` -> `b`, `false && g()` -> `false`, `true || g()` -> `true` (`g` is not called, just as short-circuiting would skip it at run time)
- parentheses around a literal, a name or another parenthesis: `(5)` -> `5`, `("s")` -> `"s"`, `(x)` -> `x`, `((x))` -> `x`; other parentheses are kept so `--print -O` stays readable

the result must match what the program would compute at run time:

- integers wrap like the hardware: `9223372036854775807 + 1` -> `-9223372036854775808`. the folder does the arithmetic on unsigned 64-bit values because signed overflow is undefined behavior in c, so folding with `long long` could make the compiler itself misbehave
- `^` is folded the way the generated loop computes it: an exponent of 0 or less gives `1` (the loop runs 0 times), and the product wraps. it uses square-and-multiply on unsigned values (about 6 multiplications for `3 ^ 41`, same wrapped result), not `pow()`: a double holds only 53 bits exactly (`pow` gives `3 ^ 39` as `...256` instead of `...267`), and converting an out-of-range double to an integer is undefined behavior
- division and modulo are not folded when they would trap (`1 / 0`, `LLONG_MIN / -1`, both of which make `idivq` raise SIGFPE): folding them would turn a crash into a value (and would be undefined behavior in the compiler)
- `/` and `%` round toward zero like `idivq` (`7 % -3` -> `1`, `5 / 2` -> `2`)
- a folded double is written back with 17 significant digits, so it is exactly the double the program would compute: `0.1 + 0.2` -> `0.30000000000000004`. `1.0 / 0.0` is not folded (`inf` has no literal)
- comparisons with NaN are not folded (`0.0 / 0.0 < 1.0` is left to run time)

## algebraic identities

when one operand is a literal and the other a name or a literal, the operator is removed even though the value is not known at compile time:

- `x + 0`, `0 + x`, `x - 0`, `x * 1`, `1 * x`, `x / 1`, `x ^ 1` -> `x`
- `x * 0`, `0 * x`, `x % 1` -> `0`
- `x ^ 2` -> `x * x`: one `imulq` instead of the loop with its compare, jump and counter. the right side is a new copy of the name (with its own name string and type), so the two operands are separate nodes and codegen gives each its own register
- the same for doubles: `x + 0.0`, `x - 0.0`, `x * 1.0`, `x / 1.0` -> `x`, `x * 0.0` -> `0.0`

the operand must be a name or a literal, so nothing that runs code is dropped: `f() * 0` and `f() + 0` still call `f`. rules that would change a result are left out:

- `0 - x` is not `x`
- `0 / x` is not folded: if `x` is 0, the program has to stop with SIGFPE
- `0.0 / x` is not folded: if `x` is 0, the result is NaN
- `0 ^ n` is not folded: it is 0 when `n > 0` but 1 when `n <= 0`

## double negation

`-(-x)` -> `x` and `!(!b)` -> `b`, with or without the parentheses. the parser puts a parenthesis node between the two operators, so the rule looks through any number of them: `((-(-y)))` -> `y`. `!(!(!c))` -> `!c`. this works for any operand (`-(-f(x))` -> `f(x)`), because only the two negations are removed and the operand is still evaluated.

## dead branch elimination

once folding has turned a condition into a literal, the code that can never run is removed:

| before | after |
|---|---|
| `if (true) A else B` | `A` |
| `if (false) A else B` | `B` |
| `if (false) A` | nothing (an empty block) |
| `for (init; false; next) body` | `init;` (it still runs once; `body` and `next` never run) |
| `for (init; true; next) body` | `for (init;; next) body` (no `cmpq`/`je` on every iteration) |

- because both passes run in the same loop, conditions that only become literals after folding are removed too: `if (1 < 2)`, `if (false && g())` (and `g` is not called)
- the pass visits the bodies of `if`, `else`, `for` and blocks, so nested and inner ifs are removed as well
- the `if` statement is replaced in place by the statement it keeps, so it keeps its position in the statement list
- the typechecker runs before `-O`, so a type error inside a removed branch is still reported

the a5 test `tests/codegen/good9` (written to test `if`, not `-O`) shows it: both ifs disappear, and the program drops from 34 to 21 instructions:

```c
if (false) x = 15; else x = 10;          ->   x = 10;
if (true) { return x; } else { return 1; }   ->   { return x; }
```

# codegen improvements (always on)

these are in the code generator, so they apply with and without `-O`:

- **two-operand `imulq`:** `a * b` is one `imulq %left, %right` instead of the usual `movq left, %rax` / `imulq right` / `movq %rax, result`. that is one instruction instead of three, and it leaves `%rax` and `%rdx` alone
- **constant global initializers:** folded at compile time with the same rules (`g: integer = -5;`, `g: integer = 2 * 3;`) and written as a single `.quad` (integers, booleans, chars, double bit patterns, or the address of a string in `.rodata`), so no code runs at startup to initialize globals

# testing

- `make test_opt` builds and runs every `tests/codegen` program with `-O` and checks its output and exit code against the same `.expected` file as without `-O`, so the whole a5 suite (26 programs) is a regression test for the optimizer
- each `tests/optimize` program must print its `.expected` output both without and with `-O`, and `--print -O` must print exactly its `.print` file, so each rewrite (and each case that must *not* change) is pinned down
  - `good1`: integer folding, wrapping, `/` and `%` with negative operands, parentheses, `&&`, `||`, comparisons, plus a function that must keep `1 / 0` and `LLONG_MIN / -1` unfolded and one comparison with NaN that must stay
  - `good2`: `-(-x)` and `!(!x)` on integers, doubles and booleans, with nested parentheses and an odd number of `!`
  - `good3`: `x % 1` -> `0` on names, literals and negative values, inside larger expressions; `f() % 1` must still call `f`
  - `good4`: integer identities; `0 - x`, `0 / x`, `f() * 0` and `f() + 0` must not change
  - `good5`: double folding and identities; `0.0 / x` and `1.0 / 0.0` must not change
  - `good6`: `^`: folding with a negative base and exponent, `3 ^ 39` (beyond what a double holds exactly), `3 ^ 41` (wraps), `x ^ 1`, `x ^ 2` -> `x * x` for integers and doubles, in the middle of a print list and in a `return`; `0 ^ n` must not change
  - `good7`: dead branches: `if` with and without `else`, conditions that become literals only after folding, nested ifs, `for` with a `false` condition (its init must still run) and with a `true` one; `if (x < 3)` must not change
- valgrind on the `-O` tests: no invalid reads, writes or frees, and with `--print` the program leaks exactly the same bytes with and without `-O`, so every node a rewrite removes is freed

# results

`make opt_report` counts the instructions in the generated assembly (lines that are not labels or directives), per program, without and with `-O`. it lists only the programs that changed; the total covers all 33.

```
program                                 plain       -O    saved
tests/optimize/good1.bminor               465      371       94
tests/optimize/good2.bminor               151      114       37
tests/optimize/good3.bminor               179      144       35
tests/optimize/good4.bminor               259      238       21
tests/optimize/good5.bminor               287      227       60
tests/optimize/good6.bminor               306      223       83
tests/optimize/good7.bminor               286      190       96
tests/codegen/good2.bminor                 21       19        2
tests/codegen/good20.bminor               707      617       90
tests/codegen/good21.bminor               452      447        5
tests/codegen/good22.bminor              1145     1141        4
tests/codegen/good24.bminor                75       74        1
tests/codegen/good25.bminor              1014      949       65
tests/codegen/good3.bminor                 21       19        2
tests/codegen/good4.bminor                 24       19        5
tests/codegen/good9.bminor                 34       21       13
total (all programs)                     6755     6142      613
```

the `tests/codegen` programs were written for a5 and not with `-O` in mind; even so, `-O` removes 187 of their 4822 instructions and finds something to remove in 9 of the 26 programs.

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

the last row removes a whole function call, along with saving and restoring the registers around it. a removed branch saves its whole body plus the condition's compare and jumps.

# not done yet

- identities when the operand is a larger expression without side effects (`(a + b) * 1`); now only names and literals qualify
- constant propagation: `x: integer = 4; print x;` -> `print 4;` (needs to know where `x` is assigned)
- in codegen: comparisons with `setCC` instead of branches, branching straight on a comparison in `if` and `for`, and literal operands as immediates (`addq $1, %rbx` instead of loading `1` into a register first)
